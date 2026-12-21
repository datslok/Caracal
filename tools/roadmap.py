"""Moves finished steps out of ROADMAP.md and writes its "Now" section (docs/architecture/roadmap.md).

Run from the repo root: python -I tools/roadmap.py. Exits 1, writing nothing, if the roadmap can't be read or a line
would be lost.
"""

import re
import sys
from collections import Counter
from dataclasses import dataclass, field
from pathlib import Path

# A phase's file past this goes on in a new part (.claude/rules/docs.md, long logs).
LOG_PART_KILOBYTES = 30

FINISHED_FOLDER = "docs/roadmap"

PHASE = re.compile(r"## Phase ((\d+): .*)")
STEP = re.compile(r"( *)- \[([ x])\] (.*)")
MILESTONE = re.compile(r"Milestone[^:]*: (.*)")
NOW_HEADING = "## Now"

# A code span, which may look like a link, `sum[T](a: T)`; or a link's target.
CODE_OR_TARGET = re.compile(r"(`[^`]*`)|(?<=\]\()([^)]+)(?=\))")


class RoadmapProblem(Exception):
    pass


@dataclass
class Phase:
    number: str
    title: str
    milestone: str = ""


@dataclass
class Step:
    line_number: int
    indent: int
    finished: bool
    text: str
    phase: Phase
    parent: "Step | None"
    # Its own line, and any going on below it.
    lines: list = field(default_factory=list)
    parts: list = field(default_factory=list)


# Every step in order.
def read_steps(lines):
    steps = []
    phase = None
    step = None
    for number, line in enumerate(lines, start=1):
        found = STEP.fullmatch(line)
        if found is not None:
            indent = len(found.group(1))
            parent = step
            while parent is not None and parent.indent >= indent:
                parent = parent.parent
            step = Step(line_number=number, indent=indent, finished=found.group(2) == "x", text=found.group(3),
                        phase=phase, parent=parent, lines=[line])
            steps.append(step)
            if parent is not None:
                parent.parts.append(step)
        elif line.startswith("#"):
            step = None
            if line.startswith("## "):
                heading = PHASE.fullmatch(line)
                phase = None if heading is None else Phase(number=heading.group(2), title=heading.group(1))
        elif step is not None and line.startswith(" "):
            step.lines.append(line)
        elif phase is not None and MILESTONE.fullmatch(line):
            phase.milestone = MILESTONE.fullmatch(line).group(1)
    return steps


def check_steps(steps):
    for step in steps:
        if step.finished and step.phase is None:
            raise RoadmapProblem(f"ROADMAP.md:{step.line_number}: a finished step outside every phase: {step.text}")
        for part in step.parts:
            if step.finished and not part.finished:
                raise RoadmapProblem(f"ROADMAP.md:{step.line_number}: ticked, but a part of it is open: {part.text}")


def whole_lines(step):
    return step.lines + [line for part in step.parts for line in whole_lines(part)]


# The steps a step belongs to, outermost first.
def path_of(step):
    names = []
    while step.parent is not None:
        step = step.parent
        names.insert(0, step.text)
    return " > ".join(names)


def change_links(line, change):
    return CODE_OR_TARGET.sub(lambda found: found.group(1) or change(found.group(2)), line)


# A link's target as written in docs/roadmap/ instead of the repo root.
def target_from_folder(target):
    if "://" in target or target.startswith("#"):
        return target
    return "../" + target[len("docs/"):] if target.startswith("docs/") else "../../" + target


def target_from_root(target):
    if target.startswith("../../"):
        return target[len("../../"):]
    return "docs/" + target[len("../"):] if target.startswith("../") else target


# Every line is where it was or among the moved, once, its words unchanged. Worked out from the lines alone, so a
# mistake in the moving can't hide here.
def check_nothing_lost(before, kept, moved):
    def counted(lines):
        return Counter(line.strip() for line in lines if line.strip())

    after = counted(kept) + counted(change_links(line, target_from_root) for line in moved)
    if counted(before) != after:
        lost = counted(before) - after
        extra = after - counted(before)
        raise RoadmapProblem(f"nothing written, as lines would be lost {list(lost)} or changed {list(extra)}")


# What is left in the roadmap, with no two blank lines in a row where steps went.
def without_lines(lines, removed):
    kept = []
    for number, line in enumerate(lines, start=1):
        if number not in removed and (line or not kept or kept[-1]):
            kept.append(line)
    return kept


# Part 1 says so from the start, so no file is renamed, nor a link to it broken, when a phase needs a second.
def part_file(folder, phase, part):
    return folder / f"phase-{phase.number}-part-{part}.md"


def new_part_text(phase, part):
    title = f"# Phase {phase.number}: finished steps, part {part}"
    return (f"{title}\n\nMoved here from `ROADMAP.md` by `tools/roadmap.py`, each under the steps it belongs to.\n")


# A phase's file with steps added at its end, never changing what it holds: {file: its new text}.
class FinishedFile:
    def __init__(self, folder, phase):
        self.folder = folder
        self.phase = phase
        parts = [int(number.group(1)) for file in folder.glob(f"phase-{phase.number}-part-*.md")
                 if (number := re.search(r"-part-(\d+)$", file.stem))]
        self.part = max(parts, default=1)
        file = part_file(folder, phase, self.part)
        self.text = file.read_bytes().decode("utf-8") if file.exists() else new_part_text(phase, self.part)
        self.written = {}

    def add(self, path, lines):
        heading = f"**{path or f'Phase {self.phase.number}'}**"
        block = "\n".join(lines) + "\n"
        under_heading = f"\n{heading}\n\n{block}"
        headings = [line for line in self.text.split("\n") if line.startswith("**")]
        text = self.text + (block if headings and headings[-1] == heading else under_heading)
        if len(text.encode("utf-8")) > LOG_PART_KILOBYTES * 1024:
            self.part += 1
            text = new_part_text(self.phase, self.part) + under_heading
        self.text = text
        self.written[part_file(self.folder, self.phase, self.part)] = text


# The current phase and the first open steps, copied word for word: it never sums up or chooses.
def now_lines(lines):
    ahead = [step for step in read_steps(lines) if not step.finished and not step.parts]
    if not ahead:
        return ["Every step is finished."]
    following = ahead[0]
    entries = [("Phase", following.phase.title if following.phase else ""),
               ("Milestone", following.phase.milestone if following.phase else ""),
               ("In", path_of(following)), ("Next", following.text), ("Then", ahead[1].text if len(ahead) > 1 else "")]
    return [f"- **{name}:** {words}" for name, words in entries if words]


def with_now(lines):
    if NOW_HEADING not in lines:
        raise RoadmapProblem(f"ROADMAP.md has no `{NOW_HEADING}` heading to write under")
    start = lines.index(NOW_HEADING) + 1
    end = next((number for number in range(start, len(lines)) if lines[number] == "---" or lines[number].startswith("#")),
               len(lines))
    return lines[:start] + ["", *now_lines(lines), ""] + lines[end:]


# Why a roadmap isn't as this script leaves it, or None. Read from its text alone, so a branch's can be asked too.
def untidied(text):
    lines = text.split("\n")
    finished = [step for step in read_steps(lines) if step.finished]
    if finished:
        return (f"{len(finished)} finished steps are left in ROADMAP.md, the first on line {finished[0].line_number}: "
                f"{finished[0].text}")
    try:
        return None if with_now(lines) == lines else 'the "Now" section of ROADMAP.md is out of date'
    except RoadmapProblem as problem:
        return str(problem)


# The roadmap's new text, and each finished file's: {file: text}.
def tidied(root, text):
    lines = text.split("\n")
    steps = read_steps(lines)
    check_steps(steps)
    files = {}
    removed = set()
    moved = []
    for step in steps:
        if not step.finished or (step.parent is not None and step.parent.finished):
            continue
        # Each line is its step's, less the indentation of the steps left behind.
        own = [change_links(line[step.indent:], target_from_folder) for line in whole_lines(step)]
        if step.phase.number not in files:
            files[step.phase.number] = FinishedFile(root / FINISHED_FOLDER, step.phase)
        files[step.phase.number].add(path_of_links(step), own)
        moved += own
        removed.update(line_numbers(step))
    kept = without_lines(lines, removed)
    check_nothing_lost(lines, kept, moved)
    written = {file: words for finished in files.values() for file, words in finished.written.items()}
    return "\n".join(with_now(kept)), written


def path_of_links(step):
    return change_links(path_of(step), target_from_folder)


def line_numbers(step):
    own = set(range(step.line_number, step.line_number + len(step.lines)))
    return own.union(*(line_numbers(part) for part in step.parts))


def main(root):
    roadmap = root / "ROADMAP.md"
    try:
        text, finished = tidied(root, roadmap.read_bytes().decode("utf-8"))
    except RoadmapProblem as problem:
        print(f"roadmap: {problem}")
        return 1
    # The finished files first: a run cut short leaves a step in both places, never in neither.
    for file, words in finished.items():
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_bytes(words.encode("utf-8"))
        print(f"roadmap: finished steps moved to {file.relative_to(root).as_posix()}")
    roadmap.write_bytes(text.encode("utf-8"))
    return 0


if __name__ == "__main__":
    # A console of Windows' may not take a step's own characters, such as an arrow.
    sys.stdout.reconfigure(encoding="utf-8")
    sys.exit(main(Path.cwd()))
