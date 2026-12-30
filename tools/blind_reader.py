"""Prepares and judges a blind reader's predictions from a design rule (docs/architecture/blind-reader.md; the
`blind-reader` skill says when and how).

Run from the repo root, each after python -I tools/run.py --name "Blind reader" --:
python -I tools/blind_reader.py packet <topic> [<topic> ...] --rule "words of the rule"
python -I tools/blind_reader.py run <topic> <the reader's agent id> [--build debug|release]
"""

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import textwrap
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
from pathlib import Path

# python -I leaves the script's folder off the path.
sys.path.insert(0, str(Path(__file__).resolve().parent))
import progress_lines  # noqa: E402
import tests_program  # noqa: E402
from random_programs import AT_ONCE, COMPILER_SECONDS, PROGRAM_SECONDS, is_built  # noqa: E402

DESIGN = Path("docs", "design")
LESSONS = Path("docs", "learn")
BRIEF = Path(".claude", "skills", "blind-reader", "brief.md")
READINGS = Path("build", "blind-reader")

# What says a line tells what was built, not what the user decided, and what says the user decided it.
BUILT = re.compile(r"\bas built\b|told to the user|not reviewed", re.I)
DECIDED = re.compile(r"\bthe user's\b", re.I)

# "As built" in the middle of a decided line: from there on it tells what was built.
BUILT_TAIL = re.compile(r"(?<=[.:;]) As built\b.*")

# Claude Code's own session logs, a subagent's in <project>/<session>/subagents/.
SESSION_LOGS = Path.home() / ".claude" / "projects"

CASE = re.compile(r"^=== (\d+) ([^\n]*)\n((?:(?!---\n|=== ).*\n)*?)expect: *(prints|error|unsure) *\n"
                  r"((?:(?!---\n|=== ).*\n)*)---\n((?:(?!\+\+\+\n|=== ).*\n)*)\+\+\+\n((?:(?!=== ).*\n)*)(?==== )", re.M)

# What caracal exits with for a mistake it tells of, while compiling and while running.
TOLD_ERRORS = {1, 101}


@dataclass
class Cut:
    text: str
    # The lines that began something cut, and the ones a person should judge.
    gone: list
    look: list


@dataclass
class Case:
    number: str
    title: str
    why: str
    expects: str
    program: str
    expected: str


# The code is None when it was stopped at its timeout.
@dataclass
class Ran:
    code: int | None
    output: str
    errors: str


# What a line says about itself: its bold start and the brackets after it, all of one ending in a colon, or all up to the
# colon in "As built ...: ...".
def lead(line):
    body = line.strip().removeprefix("- ")
    if body.rstrip("*").endswith(":"):
        return body
    if body.lower().startswith("as built"):
        return body.split(":")[0]
    bold = re.match(r"\*\*.*?\*\*\s*(\([^)]*\))?", body)
    return bold[0] if bold else ""


# Cuts one text line by line, each line sharing the fate of the bullet or heading it stands under, unless its own lead
# says otherwise.
class Cutter:
    def __init__(self):
        self.kept, self.gone, self.look = [], [], []
        self.section_cut, self.section_level = False, 0
        # The bullets the line stands under, outermost first: how far each is indented, and whether it is cut.
        self.above = []
        # Whether the code block the line is in is cut; None outside one.
        self.code_cut = None

    def inherited(self, indent):
        while self.above and self.above[-1][0] >= indent:
            self.above.pop()
        return self.above[-1][1] if self.above else self.section_cut

    def keep(self, line, is_cut=False):
        if not is_cut:
            self.kept.append(line)

    def read(self, line):
        indent = len(line) - len(line.lstrip())
        heading = re.match(r"#+(?= )", line)
        if line.lstrip().startswith("```"):
            is_cut = self.inherited(indent) if self.code_cut is None else self.code_cut
            self.code_cut = is_cut if self.code_cut is None else None
            self.keep(line, is_cut)
        elif self.code_cut is not None:
            self.keep(line, self.code_cut)
        elif not line.strip():
            # One blank line, however many went with what was cut.
            self.keep("", is_cut=not self.kept or not self.kept[-1])
        elif heading:
            self.read_heading(line, len(heading[0]))
        else:
            self.read_text(line, indent)

    def read_heading(self, line, level):
        self.above.clear()
        if self.section_cut and level > self.section_level:
            return
        self.section_cut, self.section_level = bool(BUILT.search(line)), level
        self.keep(line, self.section_cut)
        if self.section_cut:
            self.gone.append(line)

    def read_text(self, line, indent):
        is_bullet = line.lstrip().startswith("- ")
        # A paragraph's own bullets stand no deeper than itself, so it counts as half a step further out.
        place = indent if is_bullet else indent - 0.5
        inherited = self.inherited(place)
        built, decided = BUILT.search(lead(line)), DECIDED.search(lead(line))
        is_cut = bool(built) or (inherited and not decided)
        if is_bullet or (built and line.rstrip("* ").endswith(":")):
            self.above.append((place, is_cut))
        if built:
            (self.look if decided else self.gone).append("cut: " * bool(decided) + line.strip())
        if not is_cut:
            self.keep_decided(line)

    def keep_decided(self, line):
        shorter = BUILT_TAIL.sub("", line)
        if shorter != line:
            self.gone.append(line[len(shorter):].strip())
        if BUILT.search(shorter):
            self.look.append("kept: " + shorter.strip())
        self.keep(shorter)


def cut(text):
    cutter = Cutter()
    for line in text.split("\n"):
        cutter.read(line)
    return Cut("\n".join(cutter.kept).rstrip("\n"), cutter.gone, cutter.look)


def reading_folder(root, topic):
    return Path(root) / READINGS / topic


def write(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8", newline="\n")


# The topics as cut, and those they still link to.
def cut_topics(design, topics):
    cuts = {topic: cut((design / f"{topic}.md").read_text(encoding="utf-8")) for topic in topics}
    linked = {name for done in cuts.values() for name in re.findall(r"\]\(([\w-]+)\.md", done.text)}
    for topic in sorted(linked - cuts.keys()):
        if (design / f"{topic}.md").is_file():
            cuts[topic] = cut((design / f"{topic}.md").read_text(encoding="utf-8"))
    return cuts


# A fresh folder with the rules, the lessons and the brief. Its cost grows with the rule's links and the lessons.
def make_packet(root, topics, rule):
    root = Path(root)
    cuts = cut_topics(root / DESIGN, topics)
    if not any(rule in cuts[topic].text for topic in topics):
        raise SystemExit(f'no rule left after the cut says "{rule}"; copy its words from the design file')
    folder = reading_folder(root, topics[0])
    shutil.rmtree(folder, ignore_errors=True)
    packet = folder / "packet"
    for topic, done in cuts.items():
        write(packet / "rules" / f"{topic}.md", done.text + "\n")
        for line in done.gone:
            print(f"{topic}: cut: {line[:110]}")
        for line in done.look:
            print(f"{topic}: LOOK, {line[:160]}")
    for lesson in sorted((root / LESSONS).glob("*.md")):
        write(packet / "lessons" / lesson.name, lesson.read_text(encoding="utf-8"))
    brief = (root / BRIEF).read_text(encoding="utf-8")
    for word, value in [("RULE_FILE", f"rules/{topics[0]}.md"), ("FOLDER", packet.as_posix()),
                        ("RULE_WORDS", f'"{rule}"')]:
        brief = brief.replace(word, value)
    write(packet / "brief.md", brief)
    return packet


# The reader's last message holding cases, straight from its log, so no prediction changes on the way.
def report_of(agent, logs=SESSION_LOGS):
    report = ""
    for path in sorted(Path(logs).glob(f"*/*/subagents/agent-{agent}.jsonl")):
        for line in path.read_text(encoding="utf-8").splitlines():
            message = json.loads(line).get("message") or {}
            if message.get("role") != "assistant" or isinstance(message.get("content"), str):
                continue
            for part in message["content"]:
                texts = [part.get("text"), *(part.get("input") or {}).values()]
                report = next((text for text in texts if isinstance(text, str) and "=== 01" in text), report)
    if not report:
        raise SystemExit(f"no report of cases in the log of the agent {agent}")
    return report


def cases_in(report):
    cases = [Case(number, title, (before + after).strip(), expects, textwrap.dedent(program), expected.strip())
             for number, title, before, expects, after, program, expected in CASE.findall(report)]
    read = {case.number for case in cases}
    lost = [number for number in re.findall(r"^=== (\d+)", report, re.M) if number not in read]
    if lost or not cases:
        raise SystemExit(f"cases not in the brief's form: {', '.join(lost) or 'all'}; ask the reader for them again")
    return cases


def keep(path, report):
    if path.exists() and path.read_text(encoding="utf-8") != report:
        raise SystemExit(f"{path.as_posix()} holds other predictions, made before; a new reading starts with `packet`")
    write(path, report)


def run_cases(caracal, cases, folder):
    # No window shows on the user's screen, and one never closed by its program closes itself.
    settings = ["runName=claude", f"timeout={PROGRAM_SECONDS}", f"cache.folder={folder / 'cache'}",
                "showWindows=false", "windowFrames=30"]
    options = [word for setting in settings for word in ["--set", setting]]

    def run(case):
        path = folder / f"case{case.number}.car"
        write(path, case.program)
        try:
            done = subprocess.run([*caracal, "run", str(path), *options], capture_output=True, encoding="utf-8",
                                  errors="replace", timeout=COMPILER_SECONDS)
        except subprocess.TimeoutExpired:
            return Ran(None, "", f"caracal itself was stopped after {COMPILER_SECONDS} s")
        return Ran(done.returncode, done.stdout, done.stderr)

    ran = []
    with ThreadPoolExecutor(AT_ONCE) as pool:
        for one in pool.map(run, cases):
            ran.append(one)
            progress_lines.tell(done=len(ran), total=len(cases))
    return ran


# "read" is an error where one was predicted: whether it is the one meant takes a reader.
def verdict(case, ran):
    if case.expects == "unsure":
        return "unsure"
    if case.expects == "prints":
        agrees = ran.code == 0 and ran.output.strip() == case.expected and not ran.errors.strip()
        return "agrees" if agrees else "disagrees"
    return "read" if ran.code in TOLD_ERRORS else "disagrees"


def summary(cases, ran):
    found = {"agrees": [], "disagrees": [], "read": [], "unsure": []}
    for case, one in zip(cases, ran):
        found[verdict(case, one)].append((case, one))
    lines = [f"{len(cases)} cases: {len(found['agrees'])} printed as predicted, {len(found['disagrees'])} disagree, "
             f"{len(found['read'])} errors to read, {len(found['unsure'])} the rule doesn't say"]
    for name, heading in [("disagrees", "DISAGREES"), ("unsure", "THE RULE DOESN'T SAY")]:
        for case, one in found[name]:
            lines += ["", f"== {heading}: {case.number} {case.title}", case.why, case.program.rstrip(),
                      f"-- predicted: {case.expects}", case.expected, f"-- got, exit code {one.code}",
                      (one.output + one.errors).strip()]
    if found["read"]:
        lines += ["", "== ERRORS, each the one meant?"]
    for case, one in found["read"]:
        lines += [f"{case.number} {case.title}", f"    predicted: {case.expected}",
                  f"    got: {(one.errors.strip().splitlines() or [''])[0]}"]
    return "\n".join(lines)


def judge(root, options):
    folder = reading_folder(root, options.topic)
    report = report_of(options.agent)
    cases = cases_in(report)
    keep(folder / "predictions.txt", report)
    if not is_built(root, options.build):
        return 1
    # Windows looks for the DLLs caracal needs on this process's PATH.
    os.environ.update(tests_program.environment())
    caracal = os.path.abspath(root / "build" / options.build / "caracal.exe")
    told = summary(cases, run_cases([caracal], cases, folder / "runs"))
    write(folder / "result.txt", told + "\n")
    print(told)
    print(report[report.index("=== END"):])
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    commands = parser.add_subparsers(dest="command", required=True)
    packet = commands.add_parser("packet")
    packet.add_argument("topics", nargs="+")
    packet.add_argument("--rule", required=True)
    run = commands.add_parser("run")
    run.add_argument("topic")
    run.add_argument("agent")
    run.add_argument("--build", default="release", choices=["debug", "release"])
    options = parser.parse_args()
    if options.command == "run":
        return judge(Path.cwd(), options)
    print(f"the reader's brief: {(make_packet(Path.cwd(), options.topics, options.rule) / 'brief.md').as_posix()}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
