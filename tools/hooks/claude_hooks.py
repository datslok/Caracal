"""Checks Claude Code runs around Claude's tool calls, so CLAUDE.md's hard rules a script can check are checked.

Registered in .claude/settings.json; how each works: docs/architecture/hooks.md; tested by
tools/hooks/test_claude_hooks.py. Ported from Ocelot's, with Caracal's rules.
Usage: python -I tools/hooks/claude_hooks.py <check>, with the hook event as JSON on stdin.
Exit code 2 blocks the call and shows stderr to Claude; asking the user or reminding Claude is JSON on stdout.
"""

import json
import msvcrt
import os
import re
import subprocess
import sys
import time
from dataclasses import dataclass
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]

# The docs check's Covers: lines and its notion of a current doc, and the format check's notion of our C++ files and
# where clang-format is: one home for each (CLAUDE.md rule 5).
sys.path.insert(0, str(REPO_ROOT / "tools"))
import docs_check  # noqa: E402
import hook_counts  # noqa: E402
import plant  # noqa: E402
from format_check import clang_format, split_words_in, wants_format  # noqa: E402
from roadmap import untidied  # noqa: E402
from run_names import BUILDERS, HEAVY_SCRIPTS, PYTHONS, program_name, python_script, row_name  # noqa: E402

# A doc's facts a script can see (.claude/rules/docs.md, "Compact, never lose meaning"): backticked names, links, and
# numbers that say something (a decimal, two digits or more, or a unit), each with its unit. Bare one-digit numbers
# are left out: they are in every doc, so one vanishing says nothing.
BACKTICKED = re.compile(r"`([^`\n]+)`")
LINK = re.compile(r"\]\(([^)\s]+)\)|https?://[^\s)>\]]+")
NUMBER = re.compile(r"(?<![\w.])(\d+(?:\.\d+)?)\s?(%|[kKMG]?B\b|ms\b|us\b|min\b|s\b|Hz\b|px\b|fps\b|pt\b|em\b)?")

# The most vanished facts or uncovered paths a reminder names, so a big rewrite stays readable.
MOST_NAMED = 30

# What a commit message says when its code changes nothing a test could see, so the tests-first check lets it pass.
NO_NEW_TESTS = "No new tests:"

# Flags that break the tests (CLAUDE.md rule 3): -DNDEBUG removes the asserts, -ffast-math changes floating-point
# results, and -Ofast turns -ffast-math on.
FORBIDDEN_FLAG = re.compile(r"-D\s*NDEBUG\b|-ffast-math\b|-Ofast\b")

# Only in a program that builds, or in a flags variable, is a forbidden flag a problem (a search is fine).
SETS_FLAGS = re.compile(r"FLAGS\w*\s*=")

# The compiler, its tests and speed tools.
TEST_PROGRAMS = {"tests", "caracal", "compile_speed", "front_speed", "every_f32"}
# The progress window's starter: the command it runs stands after its --, and it lowers the priority itself.
WINDOW_STARTER = "tools/run.py"
# Scripts that must never run in the background: the plant tool, and the random programs, which build the compiler.
FOREGROUND_SCRIPTS = {"plant.py", "random_programs.py"}

# What is tuned to use the machine alone, so never two at once (the user's rule, Dec 22 2026). A small Caracal program
# isn't.
HEAVY_PROGRAMS = BUILDERS | {"cc1plus"} | (TEST_PROGRAMS - {"caracal"})
# Written in a command, as a comment, once the user has agreed to that very case.
TWO_AGREED = "two at once agreed:"
# Written, under the project's root, as a heavy run is let through: one sent beside it in the same message is asked
# about before the first shows among the processes. Calls sent together ran 0.14 s apart, measured Dec 17 2026.
HEAVY_MARK = Path("build", "heavy-run.txt")
HEAVY_MARK_SECONDS = 5

# A command line's words and what stands between its commands; a loop's words, bash's and PowerShell's; and the words a
# command may follow, as it does a break.
SHELL_TOKEN = re.compile(r"[;&|\n(){}]|[^\s;&|(){}]+")
LOOP_WORDS = {"for", "while", "until", "foreach", "foreach-object", "%"}
COMMAND_FOLLOWS = set(";&|\n({") | {"do", "then", "else", "elif", "if", "while", "until", "!"}

# Build files whose text must not hold a forbidden flag, and the ones whose comments start with #.
BUILD_FILE = re.compile(r"(^CMakeLists\.txt|^CMakePresets\.json|\.cmake)$")
HASH_COMMENTS = re.compile(r"(^CMakeLists\.txt|\.cmake)$")

# Build targets that take long: run only when the user asks. None yet; each slow suite is added when it arrives.
SLOW_TARGETS = ()

# A heredoc's body (the text a script feeds a program), from its << line to its closing word.
HEREDOC = re.compile(r"<<-?\s*['\"]?(\w+)['\"]?[^\n]*\n.*?\n\1\s*(\n|$)", re.DOTALL)

# Quoted text: a message, a string or a quoted path.
QUOTED = re.compile(r"\"[^\"]*\"|'[^']*'")

# Where one command ends and the next starts; captured, since && (the next runs only if this one succeeded) matters.
COMMAND_BREAK = re.compile(r"(&&|\|\||[;|\n])")

# git's ways to make a branch and switch to it, by subcommand: the branch's name is the word after the option.
MAKES_BRANCH = {"checkout": {"-b", "-B"}, "switch": {"-c", "-C", "--create", "--force-create"}}

# Words before a command's program: PowerShell's call operator and bash's VAR=value.
BEFORE_PROGRAM = re.compile(r"^(&|\w+=\S*)$")

# Claude's runs of caracal carry --set runName=claude, so the Stop hook can tell them from the user's (CLAUDE.md
# rule 11, docs/design/building.md). The tag as typed (quotes and PowerShell's argument commas may sit between) and
# as a running process's command line shows it.
CLAUDE_TAG = "--set runName=claude"
TAGGED = re.compile(r"--set[\s'\",]+runName=claude\b")
CARACAL_PROGRAM = "caracal.exe"

# The program `caracal run` is given, quotes and PowerShell's commas between them as above; what in one opens a window
# (window.car and animate.car join a program naming these: src/program/joined_files.h); and what keeps it unseen.
RUN_PROGRAM = re.compile(r"\brun[\s'\",]+([^'\",]+?\.car)\b")
OPENS_WINDOW = re.compile(r"\b(Window|animate|animateAll)\b")
CAR_COMMENT = re.compile(r"#.*")
UNSEEN = "--set showWindows=false"
UNSEEN_RUN = re.compile(r"showWindows=false\b")
# Written in a command, as a comment, once the user has asked to see that very window.
WINDOW_ASKED = "window asked for:"
# A drive as bash writes it, /c/Code.
BASH_DRIVE = re.compile(r"^/([a-zA-Z])(?=/|$)")

# Runs every test and check: the script to type, and the one it calls.
SUITE_SCRIPT = "visible_tests.ps1"
SUITE_PYTHON_SCRIPT = "suite.py"

# A heavy script in a running process's command line, by its whole name: test_plant.py is a quick test.
RUNS_HEAVY_SCRIPT = re.compile(r"(^|[\s\"'/\\])(" +
                               "|".join(re.escape(name) for name in [*HEAVY_SCRIPTS, SUITE_PYTHON_SCRIPT]) +
                               r")(?=$|[\s\"'])")

# A call a PreToolUse hook refused leaves its reason here, under the project's root, for this long: a step sent beside
# it in the same message comes seconds later (the user's choice A, Dec 17 2026; docs/MISTAKES_FIXED.md). A step held
# back marks it again for a short while, so a step sent beside that one is held too, while a resend after a look runs
# (the user's choice D): calls sent together ran 0.14 s apart, measured Dec 17 2026.
REFUSED_MARK = "build/hook-refused.txt"
REFUSED_MARK_SECONDS = 600
HELD_MARK_SECONDS = 5

# Programs that start another program in the background, named as one of their words.
STARTERS = {"start-process", "saps", "start"}

# git options that take the next word as their value.
GIT_OPTIONS_WITH_VALUE = {"-C", "-c", "--git-dir", "--work-tree"}

# git merge's own, a message or a strategy; short ones may be joined, -qm.
MERGE_OPTION_WITH_VALUE = re.compile(r"-[a-zA-Z]*[mFsX]|--(message|file|strategy|strategy-option|into-name)")


# One program a command line runs. words: its words with quoted text emptied, so a quoted message says nothing about
# what runs; text: its original text, quotes included, where a flag may hide (CXXFLAGS="-O2 -DNDEBUG");
# after_success: joined to the command before by &&, so it runs only if that one succeeded.
@dataclass
class Command:
    program: str
    words: list
    text: str
    after_success: bool = False
    # Run through nice or the progress window's starter, below normal priority.
    low_priority: bool = False
    # Shown in the progress window: run through its starter, without --no-window.
    in_window: bool = False
    # The Python script it runs, by bare name, or "".
    script: str = ""
    # What the progress window calls it.
    row_name: str = ""
    # Its text without what stands before its program (timeout, nice, the starter).
    bare: str = ""
    # Its output goes into the next command.
    piped: bool = False


# The programs a command line runs, heredoc bodies left out. Quoted text is masked while splitting, so a ; inside a
# commit message does not start a command.
def commands_run(command_line):
    quoted = []

    def mask(match):
        quoted.append(match.group(0))
        return f"\x00{len(quoted) - 1}\x00"

    def unmask(text):
        return re.sub(r"\x00(\d+)\x00", lambda match: quoted[int(match.group(1))], text)

    masked_line = QUOTED.sub(mask, HEREDOC.sub("\n", command_line))
    commands = []
    # split with a captured break alternates parts and breaks: part, break, part, ...
    pieces = COMMAND_BREAK.split(masked_line)
    for index in range(0, len(pieces), 2):
        part = pieces[index]
        masked_words = part.split()
        while masked_words and BEFORE_PROGRAM.match(masked_words[0]):
            masked_words.pop(0)
        low_priority, in_window = strip_wrappers(masked_words, unmask)
        if not masked_words:
            continue
        # The program's name from its original word: a quoted path names a program, not a message.
        words = [re.sub(r"\x00\d+\x00", '""', word) for word in masked_words]
        after_success = index > 0 and pieces[index - 1] == "&&"
        whole_words = [unmask(word) for word in masked_words]
        commands.append(Command(program=program_name(whole_words[0]), words=words, text=unmask(part).strip(),
                                after_success=after_success, low_priority=low_priority, in_window=in_window,
                                script=python_script(whole_words), row_name=row_name(whole_words),
                                bare=unmask(" ".join(masked_words)),
                                piped=index + 1 < len(pieces) and pieces[index + 1] == "|"))
    return commands


# Where the progress window's starter's words end and the command it runs begins, or 0 when it isn't the starter.
def after_window_starter(words, unmask):
    if program_name(unmask(words[0])) not in PYTHONS or "--" not in words:
        return 0
    dashes = words.index("--")
    paths = [unmask(word).strip("\"'").replace("\\", "/") for word in words[1:dashes]]
    return dashes + 1 if any(path.endswith(WINDOW_STARTER) for path in paths) else 0


# Takes `timeout 600`, `nice -n 10` and the progress window's starter off the front of a command's words, so the program
# they run is its program; whether one of the last two, which lower the priority, was among them, and whether the
# window shows the command.
def strip_wrappers(words, unmask):
    low_priority = False
    in_window = False
    while words:
        wrapper = program_name(words[0])
        if wrapper == "timeout":
            words.pop(0)
            while words and words[0].startswith("-"):
                words.pop(0)
            if words:
                words.pop(0)
        elif wrapper == "nice":
            low_priority = True
            words.pop(0)
            if words and words[0] == "-n":
                del words[:2]
            elif words and re.fullmatch(r"-\d+", words[0]):
                words.pop(0)
        elif starter_words := after_window_starter(words, unmask):
            low_priority = True
            in_window = in_window or "--no-window" not in words[:starter_words]
            del words[:starter_words]
        else:
            break
    return low_priority, in_window


# Why a command line must not run, or None: caracal at normal priority, which takes cores from the user's calls and
# games (the user's rule, Dec 6 2026). Heavy runs go through the progress window's starter, which lowers theirs.
def normal_priority_run(command_line):
    for command in commands_run(command_line):
        if command.program == "caracal" and not command.low_priority:
            return f"caracal runs at low priority (the user's rule): in Bash, 'nice -n 10 {command.bare}'."
    return None


def windows_path(text):
    return Path(BASH_DRIVE.sub(lambda match: match.group(1) + ":/", text.strip("\"'")))


# The program's text, looked for from each folder the line may be in by then; None when no file is found.
def program_text(name, folders):
    for folder in folders:
        try:
            return (folder / windows_path(name)).read_text(encoding="utf-8", errors="replace")
        except OSError:
            continue
    return None


# Why a command line must not run, or None: a program whose window would pop up over what the user does (their ask, Jan 1
# 2027). folder: where the line starts. One that can't be read may open a window too.
def shown_window(command_line, folder):
    if WINDOW_ASKED in command_line:
        return None
    folders = [Path(folder)]
    for command in commands_run(command_line):
        if command.program in ("cd", "pushd", "set-location"):
            folders.insert(0, folders[0] / windows_path(command.bare.partition(" ")[2].strip()))
        run = RUN_PROGRAM.search(command.bare)
        if not runs_caracal(command) or run is None or UNSEEN_RUN.search(command.text):
            continue
        text = program_text(run.group(1), folders)
        if text is not None and not OPENS_WINDOW.search(CAR_COMMENT.sub("", text)):
            continue
        opens = "can't be read from here, so it may open a window" if text is None else "opens a window"
        return (f"{run.group(1)} {opens}, which would pop up over what the user does: add '{UNSEEN}', or for a picture "
                f"of it run 'python -I tools/photo.py <program.car> <seconds>'. Only if the user asked to see it: "
                f"'# {WINDOW_ASKED} why' at the line's end.")
    return None


# Why a command line must not run, or None: a heavy run the progress window doesn't show, so the user can't see how far
# it is (their wish, Dec 22 2026). The suite opens the window itself.
def outside_the_window(command_line):
    for command in commands_run(command_line):
        if starts_heavy(command) and not runs_suite(command) and not command.in_window:
            return (f"A heavy run shows in the progress window, so the user sees how far it is, and at low priority "
                    f"(their rules): 'python -I {WINDOW_STARTER} --name \"{command.row_name}\" -- {command.bare}'.")
    return None


# Why a command line must not run, or None: a test program run after a build it isn't joined to by && alone, so a
# failed build leaves the old program to run and pass; four times (docs/MISTAKES_FIXED.md). A pipe, ;, || or a line
# break anywhere between them breaks the join. PowerShell's `if ($LASTEXITCODE -eq 0) { ... }` is one command, `if`.
def tests_after_failed_build(command_line):
    built = False
    joined = False
    previous = None
    for command in commands_run(command_line):
        # A pipeline's status is its last command's: a pipe hides the build's failure, not a test's.
        after_pipe = previous is not None and previous.piped
        if built and not command.after_success and not (after_pipe and previous.program not in BUILDERS):
            joined = False
        previous = command
        if command.program in BUILDERS:
            built = True
            joined = True
        elif command.program in TEST_PROGRAMS and built and not joined:
            return ("A test program runs after a build without && between them, so a failed build would run the old "
                    "program: join them with && (in PowerShell, if ($LASTEXITCODE -eq 0) { ... }).")
    return None


# Why a command line must not run, or None: the whole suite's output piped on, which hides its exit code and may cut
# off the line that failed; done three times (docs/MISTAKES_FIXED.md).
def piped_suite(command_line):
    for command in commands_run(command_line):
        if command.piped and runs_suite(command):
            return (f"A pipe hides the suite's exit code and may cut off a failure: 'powershell -File "
                    f"tools/{SUITE_SCRIPT} > build/suite.txt; echo \"exit $?\"', then search that file for FAILED.")
    return None


# Whether a command starts the whole suite, not only names its script.
def runs_suite(command):
    program = command.program.lstrip("({")
    if command.script == SUITE_PYTHON_SCRIPT:
        return True
    return (program in ("powershell", "pwsh") or program == SUITE_SCRIPT) and SUITE_SCRIPT in command.text


# The command lines sent before this call in the same message of Claude's, or none when the session's file can't tell.
# Calls of one message run one after another, seconds apart, so no time tells them from a call sent later. Costs a read
# of the session's file.
def sent_before_in_message(event):
    calls = []
    for entry in transcript_entries(event.get("transcript_path") or ""):
        message = (entry.get("message") or {}).get("id")
        calls += [(message, block) for block in message_blocks(entry) if block.get("type") == "tool_use"]
    own = next((index for index, (_, block) in enumerate(calls) if block.get("id") == event.get("tool_use_id")), None)
    if own is None or calls[own][0] is None:
        return []
    return [(block.get("input") or {}).get("command") or "" for message, block in calls[:own]
            if message == calls[own][0]]


def commits(command_line):
    return any(name == "commit" for name, _ in git_subcommands(command_line))


# Why the suite must wait, or None: a commit goes with it, in its command or its message, and the commit's answer may
# ask for one more change, after which the suite must run again (docs/MISTAKES.md).
def suite_beside_commit(event, command_line):
    if not any(runs_suite(command) for command in commands_run(command_line)):
        return None
    if not commits(command_line) and not any(commits(line) for line in sent_before_in_message(event)):
        return None
    return ("The suite waits for the commit's answer (the user's choice): a reminder there may ask for one more change. "
            "Read it, then send the suite in a message of its own.")


# Whether a command line takes a step that needs every call before it to have worked: a commit, merge, push,
# `git stash pop` or the suite.
def holds_back(command_line):
    for name, words in git_subcommands(command_line):
        if name in ("commit", "merge", "push") or (name == "stash" and words[:1] == ["pop"]):
            return True
    return any(runs_suite(command) for command in commands_run(command_line))


def project_root():
    return Path(os.environ.get("CLAUDE_PROJECT_DIR") or REPO_ROOT)


# The mark's first line says what left it, "refused" or "held"; the rest is the refusal's reason.
def leave_mark(kind, reason):
    mark = project_root() / REFUSED_MARK
    try:
        mark.parent.mkdir(parents=True, exist_ok=True)
        mark.write_text(f"{kind}\n{reason}", encoding="utf-8")
    except OSError:
        pass


# Counts what a hook answers, before it does (docs/architecture/hook-counts.md): blocked, asked or reminded, and by
# which of hook_counts.RULES. A refused edit is known by its file.
def note(event, kind, rule, reason):
    tool_input = event.get("tool_input") or {}
    command = tool_input.get("command") or tool_input.get("file_path") or ""
    hook_counts.record(project_root(), kind, rule, reason, command, event.get("session_id") or "")


# The first of (rule, check) to give a reason, and that reason, or (None, None). The checks after it aren't run.
def first_problem(checks):
    for rule, check in checks:
        reason = check()
        if reason is not None:
            return rule, reason
    return None, None


# Blocks a call before it runs, and leaves the reason for the step that may have been sent beside it.
def refuse(reason):
    leave_mark("refused", reason)
    block(reason)


# Why a step must wait, or None: a call a hook refused shortly before, or a step held back just before, sent beside it.
def refused_before(command_line):
    if not holds_back(command_line):
        return None
    mark = project_root() / REFUSED_MARK
    try:
        age = time.time() - mark.stat().st_mtime
        kind, _, reason = mark.read_text(encoding="utf-8").partition("\n")
    except OSError:
        return None
    if age > (HELD_MARK_SECONDS if kind == "held" else REFUSED_MARK_SECONDS):
        mark.unlink(missing_ok=True)
        return None
    # A step held keeps the first hold's time: a new one each time held a step resent within the window for ever.
    if kind != "held":
        leave_mark("held", reason)
    first = reason.strip().splitlines()[0] if reason.strip() else "(no reason given)"
    return ("A call a hook refused shortly before this one may be one this step needs, so it is held back once. "
            f"The refusal was: {first} Look at what it changed, then send this again.")


# Whether a path is the repo's: relative, or absolute under the project folder (C:/x or Git Bash's /c/x).
def in_repo(path):
    path = path.strip("\"'").replace("\\", "/").lower()
    drive = re.match(r"/([a-z])/", path)
    if drive is not None:
        path = f"{drive.group(1)}:/{path[3:]}"
    if not re.match(r"[a-z]:/|/", path):
        return True
    root = str(project_root()).replace("\\", "/").lower().rstrip("/")
    return path == root or path.startswith(root + "/")


# Why a command line must not run, or None: sed changing a repo file in place. sed says nothing when its text isn't
# found, nine times a test ran unchanged or a file broke (docs/MISTAKES_FIXED.md); Edit refuses instead.
def sed_in_place(command_line):
    for command in commands_run(command_line):
        if command.program != "sed":
            continue
        words = command.words[1:]
        in_place = any(re.fullmatch(r"-[a-zA-Z]*i.*|--in-place(=.*)?", word) for word in words)
        files = [word for word in words if not word.startswith("-") and word != '""']
        if in_place and any(in_repo(word) for word in files):
            return ("sed -i changes nothing in silence when its text isn't found: change the repo's files with Edit, "
                    "which refuses text it doesn't find exactly once.")
    return None


# Why a command line must not run, or None: a heredoc whose body holds a backslash. The Bash tool turns \n in a
# heredoc's body into a real line break, which broke escapes three times (docs/MISTAKES_FIXED.md).
def heredoc_backslash(command_line):
    for match in HEREDOC.finditer(command_line):
        if "\\" in match.group(0).split("\n", 1)[1]:
            return ("This heredoc's body holds a backslash, which the Bash tool may turn into something else (\\n into "
                    "a line break): write the script to a file with Write, or change the file with Edit.")
    return None


# Why a command line must not run, or None: a sleep inside a loop, which asks again and again whether something is done.
# One asked for a line that never came, 9 minutes past the end of its build (docs/MISTAKES_FIXED.md).
def sleep_in_loop(command_line):
    # For each loop around the token, the braces open where it began: bash's ends at `done`, PowerShell's as its own
    # brace closes.
    loops = []
    braces = 0
    before = "\n"
    for token in SHELL_TOKEN.findall(QUOTED.sub('""', HEREDOC.sub("\n", command_line)).lower()):
        starts_command = before in COMMAND_FOLLOWS
        if token == "{":
            # PowerShell's `do {`, whose `while` comes after.
            if before == "do" and not loops:
                loops.append(braces)
            braces += 1
        elif token == "}":
            braces -= 1
            if loops and loops[-1] == braces:
                loops.pop()
        elif starts_command and token in LOOP_WORDS:
            loops.append(braces)
        elif starts_command and token == "done" and loops:
            loops.pop()
        elif starts_command and token in ("sleep", "start-sleep") and loops:
            return ("A sleep in a loop waits for what may never come: start the run in the background "
                    "(run_in_background) and carry on, as you are told when it ends. One short sleep alone is fine.")
        before = token
    return None


# Whether a command throws away work git hasn't kept: a checkout of paths, restore, stash, a hard reset, clean.
def discards_work(command):
    if command.program != "git" or len(command.words) < 2:
        return False
    action = command.words[1]
    # `git stash list` and `git stash show` only read.
    if action == "stash" and len(command.words) > 2 and command.words[2] in ("list", "show"):
        return False
    return (action in ("restore", "stash", "clean") or (action == "checkout" and "--" in command.words) or
            (action == "reset" and "--hard" in command.words))


# Why a command line must not run, or None: a command that throws work away, in a chain with others. Slipped into a
# chain three times, once where a path would have lost the work (docs/MISTAKES_FIXED.md); alone, it is seen.
def discarding_in_chain(command_line):
    commands = commands_run(command_line)
    if len(commands) < 2:
        return None
    for command in commands:
        if discards_work(command):
            return (f"'{command.text}' throws work away: run it alone, as its own call, never in a chain with "
                    f"other commands.")
    return None


# git commit's joined short options holding -n, which skips its hooks; a letter taking a value ends the options.
COMMIT_SKIPS_HOOKS = re.compile(r"-[^-mFCctuS]*n")
COMMIT_TAKES_VALUE = re.compile(r"-[^-mFCct]*[mFCct]|--(message|file|author|date)")


def commit_skips_hooks(words):
    rest = iter(words)
    for word in rest:
        if COMMIT_SKIPS_HOOKS.match(word):
            return True
        if COMMIT_TAKES_VALUE.fullmatch(word):
            next(rest, None)
    return False


# Why a command line must not run, or None: git told to skip its hooks, which keep personal details out of the repo and
# untested files out of main (docs/architecture/recorded-pass.md).
def skipped_git_hooks(command_line):
    for command in commands_run(command_line):
        name, words = git_subcommand(command) or (None, [])
        if name is None:
            continue
        options = command.words[1:len(command.words) - len(words)]
        if ("--no-verify" in words or any("core.hookspath=" in word.lower() for word in options) or
                (name == "commit" and commit_skips_hooks(words))):
            return (f"'{command.text}' skips git's hooks, which check for personal details and that the suite passed: "
                    f"send it without.")
    return None


# Whether a path is /tmp or above the repo, where nothing of a session's belongs.
def is_outside(path):
    path = path.strip("\"'").replace("\\", "/").lower()
    return re.match(r"(/tmp|[a-z]:/tmp)(/|$)", path) is not None or re.match(r"\.\.(/|$)", path) is not None


# The files a command writes: a copy's destination (its last word), a redirect's target (`> f`, `>>f`, `2> f`), tee's
# files, and PowerShell's Out-File, Set-Content and Add-Content's path.
def written_paths(command):
    words = command.words
    paths = []
    if command.program in ("cp", "copy", "copy-item") and len(words) >= 3:
        paths.append(words[-1])
    if command.program in ("tee", "out-file", "set-content", "add-content"):
        paths += [word for word in words[1:] if not word.startswith("-")]
    for index, word in enumerate(words):
        redirect = re.fullmatch(r"\d?>>?(.*)", word)
        if redirect is None:
            continue
        if redirect.group(1):
            paths.append(redirect.group(1))
        elif index + 1 < len(words):
            paths.append(words[index + 1])
    return paths


# Why a command line must not run, or None: a copy or write into /tmp or above the repo. Temporary files go in the
# session's scratchpad; four went elsewhere (docs/MISTAKES_FIXED.md).
def backup_outside(command_line):
    for command in commands_run(command_line):
        if any(is_outside(path) for path in written_paths(command)):
            return ("Temporary files and backups go in the scratchpad (the system prompt names it), never /tmp or "
                    "above the repo: write there, or plant and undo the bug with Edit.")
    return None


# Why a command line must not run, or None: a build with a flag that breaks the tests.
def forbidden_flags(command_line):
    for command in commands_run(command_line):
        flag = FORBIDDEN_FLAG.search(command.text)
        builds = command.program in BUILDERS or SETS_FLAGS.search(" ".join(command.words))
        if flag is not None and builds:
            return (f"{flag.group(0)} is never used here (CLAUDE.md rule 3): the tests rely on asserts and exact "
                    f"floating point.")
    return None


# Why text must not be written to a file, or None: a forbidden flag in a build file, outside a comment.
def forbidden_flags_in_build_file(path, text):
    name = Path(path).name
    if not BUILD_FILE.search(name):
        return None
    for line in text.splitlines():
        code = line.split("#", 1)[0] if HASH_COMMENTS.search(name) else line
        flag = FORBIDDEN_FLAG.search(code)
        if flag is not None:
            return f"{flag.group(0)} in {name} is never allowed (CLAUDE.md rule 3)."
    return None


# A quoted relative path with / to a program: Windows won't start one (docs/MISTAKES_FIXED.md).
RELATIVE_PROGRAM = re.compile(r"""["'](?:\./)?(?:build/[^"']*|[^"':]*/[^"'/:]*\.exe)["']""")


# Why text must not be written to a file, or None: a Python script that starts a program by a relative path with /,
# outside a line that makes it absolute.
def relative_program_in_script(path, text):
    if not path.endswith(".py") or "subprocess" not in text:
        return None
    for line in text.splitlines():
        found = RELATIVE_PROGRAM.search(line)
        if found is None or "abspath" in line or "resolve()" in line or line.lstrip().startswith("print("):
            continue
        return (f"{found.group(0)} is a relative path with /, which Windows won't start: give the full path "
                f"(os.path.abspath), or start it through tools/tests_program.py.")
    return None


# Whether a command runs caracal: as its program, or as the program a starter starts.
def runs_caracal(command):
    if command.program == "caracal":
        return True
    return command.program in STARTERS and any(program_name(word) == "caracal" for word in command.text.split()[1:])


# Why a command line must not run, or None: a run of caracal without Claude's tag, which the Stop hook could not see.
def untagged_run(command_line):
    for command in commands_run(command_line):
        if runs_caracal(command) and not TAGGED.search(command.text):
            return (f"Add '{CLAUDE_TAG}' to every caracal you run, so the Stop hook sees it until it is closed "
                    f"(CLAUDE.md rule 11): '{command.text}'.")
    return None


# The process ids among (pid, command line) pairs that are Claude's own runs.
def claudes_runs(processes):
    return [pid for pid, command_line in processes if TAGGED.search(command_line or "")]


# (pid, command line) of every running process with this executable name. tasklist first, since it is quick and
# almost always finds nothing; only then PowerShell, slower, for the command lines.
def processes_named(name):
    # errors="replace": a byte the decoding can't read would kill Python's reader thread and leave stdout None.
    listed = subprocess.run(["tasklist", "/FI", f"IMAGENAME eq {name}", "/NH", "/FO", "CSV"], capture_output=True,
                            encoding="utf-8", errors="replace").stdout
    if f'"{name.lower()}"' not in listed.lower():
        return []
    query = (f"Get-CimInstance Win32_Process -Filter \"name = '{name}'\" | "
             "ForEach-Object { \"$($_.ProcessId)`t$($_.CommandLine)\" }")
    output = subprocess.run(["powershell", "-NoProfile", "-Command", query], capture_output=True, encoding="utf-8",
                            errors="replace").stdout
    processes = []
    for line in output.splitlines():
        pid, _, command_line = line.partition("\t")
        if pid.strip().isdigit():
            processes.append((int(pid), command_line))
    return processes


# Why a command line must not run in the background, or None: the plant tool rebuilds the compiler another run may
# use, and a killed one leaves its bug in; three times (docs/MISTAKES_FIXED.md).
def background_run(command_line, in_background):
    if not in_background:
        return None
    for command in commands_run(command_line):
        if command.script in FOREGROUND_SCRIPTS:
            return (f"'{command.text}' runs in the foreground, with a timeout in the call; split plants over calls "
                    f"that each fit in 10 minutes (docs/MISTAKES_FIXED.md).")
    return None


# Every running process: its id, its program's name and its command line, empty where Windows won't show it. None at
# all if they couldn't be read.
def all_processes():
    query = "Get-CimInstance Win32_Process | ForEach-Object { \"$($_.ProcessId)`t$($_.Name)`t$($_.CommandLine)\" }"
    try:
        output = subprocess.run(["powershell", "-NoProfile", "-Command", query], capture_output=True,
                                encoding="utf-8", errors="replace", timeout=20).stdout
    except (OSError, subprocess.TimeoutExpired):
        return []
    processes = []
    for line in output.splitlines():
        pid, _, rest = line.partition("\t")
        name, _, command_line = rest.partition("\t")
        if pid.isdigit() and name:
            processes.append((int(pid), name, command_line))
    return processes


# Whether a command starts a run that is to have the machine alone.
def starts_heavy(command):
    return command.program in HEAVY_PROGRAMS or command.script in HEAVY_SCRIPTS or runs_suite(command)


# Whether a running process is such a run.
def is_heavy_process(name, command_line):
    program = program_name(name)
    if program in PYTHONS:
        return RUNS_HEAVY_SCRIPT.search(command_line) is not None
    if program in ("powershell", "pwsh"):
        return SUITE_SCRIPT in command_line
    return program in HEAVY_PROGRAMS


# Takes the mark for a heavy run about to start; False if another took it just before. The file's first byte is locked
# meanwhile, as the hooks of calls sent together ask at the same moment. What counts is when each asked: the lock is
# tried once a second, so one of many may wait longer than the mark holds.
def claim_heavy_run():
    asked = time.time()
    mark = project_root() / HEAVY_MARK
    mark.parent.mkdir(parents=True, exist_ok=True)
    with open(mark, "a+b") as file:
        file.seek(0)
        msvcrt.locking(file.fileno(), msvcrt.LK_LOCK, 1)
        try:
            claimed = file.read()
            if claimed and asked - float(claimed) < HEAVY_MARK_SECONDS:
                return False
            file.truncate(0)
            file.write(str(time.time()).encode("ascii"))
            file.flush()
            return True
        finally:
            file.seek(0)
            msvcrt.locking(file.fileno(), msvcrt.LK_UNLCK, 1)


# What says a heavy run goes, or may, or None when none does. Costs a list of the processes.
def heavy_run_going():
    processes = all_processes()
    if not processes:
        return "the running programs couldn't be read, so whether a build or test run goes isn't known"
    for pid, name, running in processes:
        if is_heavy_process(name, running):
            return f"{name} is running (process {pid})"
    return None


# Whether a heavy run was let through a moment ago, so may not show among the processes yet.
def heavy_run_just_started():
    try:
        started = (project_root() / HEAVY_MARK).read_text(encoding="ascii")
    except FileNotFoundError:
        return False
    except OSError:
        # Locked: one is being let through now.
        return True
    return started != "" and time.time() - float(started) < HEAVY_MARK_SECONDS


# Why a command line must not run, or None: a build, the tests or another heavy run while one goes, the user's own
# too. Two builds at once filled the laptop's memory until it couldn't be used (docs/MISTAKES_FIXED.md). Asked last, as
# it marks the run as started. Costs a list of the processes, for a heavy run only.
def second_heavy_run(command_line):
    heavy = next((command for command in commands_run(command_line) if starts_heavy(command)), None)
    if heavy is None or TWO_AGREED in command_line:
        return None
    going = heavy_run_going()
    if going is not None:
        return (f"One heavy run at a time (the user's rule): {going}, so '{heavy.text}' waits. Wait for its end, or "
                f"stop it by its task id if it is yours.")
    if not claim_heavy_run():
        return (f"One heavy run at a time (the user's rule): another was just started, so '{heavy.text}' waits. "
                f"Send it once that one has reported its end.")
    return None


# Why a command line needs the user's go first, or None for a routine one.
def slow_run(command_line):
    for command in commands_run(command_line):
        if command.program in BUILDERS and any(word in SLOW_TARGETS for word in command.words[1:]):
            return f"'{command.text}' is a slow suite: the user asks for these themselves."
    return None


# git's subcommand (commit, merge) and the words after it, or None when the command is not git.
def git_subcommand(command):
    if command.program != "git":
        return None
    words = command.words[1:]
    while words and words[0].startswith("-"):
        words = words[2:] if words[0] in GIT_OPTIONS_WITH_VALUE else words[1:]
    return (words[0], words[1:]) if words else None


# The git subcommands a command line runs, with their words.
def git_subcommands(command_line):
    found = [git_subcommand(command) for command in commands_run(command_line)]
    return [subcommand for subcommand in found if subcommand is not None]


# The branch a command makes and switches to (git switch -c x), or None.
def made_branch(command):
    subcommand = git_subcommand(command)
    if subcommand is None or subcommand[0] not in MAKES_BRANCH:
        return None
    name, words = subcommand
    for index, word in enumerate(words[:-1]):
        if word in MAKES_BRANCH[name]:
            return words[index + 1]
    return None


# Each git subcommand a line runs, with its words and the branch it runs on. The hook runs before the line, so it
# reads branch, the one checked out now; a branch made earlier in the line counts only through a chain of &&, which
# stops if making it failed.
def git_subcommands_on_branches(command_line, branch):
    found = []
    made = None
    for command in commands_run(command_line):
        if not command.after_success:
            made = None
        subcommand = git_subcommand(command)
        if subcommand is not None:
            found.append((*subcommand, made or branch))
        made = made_branch(command) or made
    return found


# The branch a line's first commit runs on; branch, the one checked out now, when it makes none.
def commit_branch(command_line, branch):
    for name, _, on_branch in git_subcommands_on_branches(command_line, branch):
        if name == "commit":
            return on_branch
    return branch


# Whether a merge's words stop or finish one already begun, rather than begin one.
def ends_a_merge(words):
    return any(word in ("--abort", "--continue", "--quit") for word in words)


# "merge" or "push" if a command brings work into a branch or onto GitHub, or None.
def brings_in(command):
    name, words = git_subcommand(command) or (None, [])
    merges = name == "merge" and not ends_a_merge(words)
    pushes = name == "push" and not any(word in ("--delete", "-d") for word in words)
    return name if merges or pushes else None


# Why a line must not merge or push, or None: a heavy run goes, which may be the suite the merge needs. One was merged
# and pushed when the C++ tests had passed, the random programs still running (docs/MISTAKES_FIXED.md).
def merge_beside_run(command_line):
    step = next((command for command in commands_run(command_line) if brings_in(command)), None)
    if step is None:
        return None
    going = "a heavy run was just started" if heavy_run_just_started() else heavy_run_going()
    if going is None:
        return None
    return (f"A merge or push waits for the suite's end (the user's choice): {going}, so '{step.text}' waits. The "
            f"suite has passed when its log's last line starts 'Passed: Build,'; 'Passed in part' is a run of named "
            f"tests only.")


# Why a line must not merge or push, or None: files are uncommitted, so a commit before it failed or was forgotten,
# and its work would be left out; main on GitHub once held tests without their code (docs/MISTAKES_FIXED.md). A commit
# earlier in the line counts only through a chain of &&, which stops if it fails.
def uncommitted_problem(command_line, changed):
    if not changed:
        return None
    committed = False
    for command in commands_run(command_line):
        if not command.after_success:
            committed = False
        name, _ = git_subcommand(command) or (None, [])
        if name == "commit":
            committed = True
        if brings_in(command) and not committed:
            return (f"'{command.text}' while files are uncommitted ({', '.join(changed[:MOST_NAMED])}): did a commit "
                    f"fail? Commit them first, see it succeed, then {name}.")
    return None


# Why git commands break the branch flow (CLAUDE.md rule 6), or None. On main, the only commit is the one finishing
# a merge (after resolving conflicts); merges keep the branch in the history with --no-ff.
def main_branch_problem(command_line, branch, merging):
    for name, words, on_branch in git_subcommands_on_branches(command_line, branch):
        if on_branch != "main":
            continue
        if name == "commit" and not merging:
            return ("Committing straight onto main: make a feature branch, commit there, merge with --no-ff (rule 6). "
                    "In one command, join them with && (git switch -c x && git commit), so the hook sees the branch.")
        if name == "merge" and "--no-ff" not in words and not ends_a_merge(words):
            return "Merges into main use --no-ff, so the branch stays visible in the history (CLAUDE.md rule 6)."
    return None


# The branches a merge's words name.
def merged_branches(words):
    branches = []
    value_next = False
    for word in words:
        if not value_next and word and not word.startswith("-"):
            branches.append(word)
        value_next = not value_next and MERGE_OPTION_WITH_VALUE.fullmatch(word) is not None
    return branches


# Why a merge into main would leave finished steps in the roadmap, or an old "Now", or None. roadmap_of gives a
# branch's ROADMAP.md, "" when it has none: the files checked out are main's.
def unmoved_steps_problem(command_line, branch, roadmap_of):
    for name, words, on_branch in git_subcommands_on_branches(command_line, branch):
        if name != "merge" or on_branch != "main" or ends_a_merge(words):
            continue
        for merged in merged_branches(words):
            text = roadmap_of(merged)
            reason = untidied(text) if text else None
            if reason is not None:
                return (f"On {merged}, {reason}. Check it out, run python -I tools/roadmap.py, commit, then merge "
                        "(docs/architecture/roadmap.md).")
    return None


# Why a commit on a feature branch skips the roadmap, or None. Each step's commit ticks or rewrites its line, and new
# work goes on the roadmap before its code (CLAUDE.md rule 2), so code changed without ROADMAP.md is blocked. Merges
# bring commits that passed already; main has its own check (main_branch_problem).
def roadmap_problem(changed, branch, merging):
    if branch == "main" or merging or "ROADMAP.md" in changed:
        return None
    code = [path for path in changed if is_described_code(path, ())]
    if not code:
        return None
    return (f"This commit changes code ({', '.join(code[:MOST_NAMED])}) but not ROADMAP.md: tick or rewrite the "
            "step's line, or list the piece it finishes under its step first (CLAUDE.md rule 2 and Docs).")


# A test: anything in tests/ but its build file, or a tool's test (tools/test_x.py, tools/hooks/test_x.py).
def is_test(path):
    if path.startswith("tests/"):
        return path != "tests/CMakeLists.txt"
    return path.startswith("tools/") and path.rsplit("/", 1)[-1].startswith("test_")


# Code a test should come before: the compiler's, or a tool's that isn't itself a test.
def is_tested_code(path):
    return path.startswith("src/") or (path.startswith("tools/") and path.endswith(".py") and not is_test(path))


# Why a commit on a feature branch brings code before the branch has committed tests, or None (rule 3; the user
# approved, Dec 9 2026, after code came first five times). `earlier` is what the branch's commits changed. A change no
# test can see says "No new tests:" and why in its message.
def tests_first_problem(changed, branch, merging, earlier, command_line):
    if branch == "main" or merging or NO_NEW_TESTS in command_line:
        return None
    code = [path for path in changed if is_tested_code(path)]
    if not code or any(is_test(path) for path in earlier):
        return None
    return (f"This commit changes code ({', '.join(code[:MOST_NAMED])}) but no earlier commit on this branch added "
            f"tests: commit the step's tests first, seen failing, in their own command (CLAUDE.md rule 3). A change no "
            f"test can see (a rename, a comment) puts '{NO_NEW_TESTS} <why>' in its message.")


# What the feature branch's own commits changed: since it left main.
def branch_changes():
    return git("diff", "--name-only", "main...HEAD").splitlines()


# Runs git in the repo and returns its output, or "" when git fails.
def git(*arguments):
    # UTF-8 as the docs are, not the Windows code page.
    result = subprocess.run(["git", "-C", str(REPO_ROOT), *arguments], capture_output=True, encoding="utf-8",
                            errors="replace")
    return result.stdout.strip() if result.returncode == 0 else ""


# Blocks the call: Claude Code shows stderr to Claude when the exit code is 2.
def block(reason):
    print(reason, file=sys.stderr)
    sys.exit(2)


# Asks the user before a PreToolUse call runs, with the reason shown in the permission question.
def ask(reason):
    print(json.dumps({"hookSpecificOutput": {"hookEventName": "PreToolUse", "permissionDecision": "ask",
                                             "permissionDecisionReason": reason}}))


# Tells Claude something before a PreToolUse call runs, and shows it to the user too; never blocks.
def remind(text):
    print(json.dumps({"systemMessage": text,
                      "hookSpecificOutput": {"hookEventName": "PreToolUse", "additionalContext": text}}))


# The facts in a doc's text (BACKTICKED, LINK, NUMBER), each once, in the order first met; code blocks count too.
def doc_facts(text):
    facts = {}
    for match in BACKTICKED.finditer(text):
        facts.setdefault("`" + match.group(1) + "`", None)
    for match in LINK.finditer(text):
        # A bare URL ends before its sentence's punctuation.
        facts.setdefault(match.group(1) or match.group(0).rstrip(".,;:"), None)
    for match in NUMBER.finditer(BACKTICKED.sub(" ", text)):
        number, unit = match.group(1), match.group(2) or ""
        if unit or "." in number or len(number) >= 2:
            facts.setdefault(number + (" " + unit if unit else ""), None)
    return list(facts)


# What vanished: (path, fact) for each fact a changed doc had (old_docs: path to its last committed text) that no doc
# has now (new_docs: every doc's text now, by path). A fact moved to another doc, or kept in the same one, is not
# named. A current doc's fact is kept only by a current doc: the build log naming it does not stand in for its
# description dropped from an architecture file (moving one there on purpose is named, a cheap false alarm).
def vanished_facts(old_docs, new_docs):
    in_current = set()
    in_records = set()
    for path, text in new_docs.items():
        (in_current if docs_check.is_current_doc(path) else in_records).update(doc_facts(text))
    vanished = []
    for path, text in old_docs.items():
        kept = in_current if docs_check.is_current_doc(path) else in_current | in_records
        vanished.extend((path, fact) for fact in doc_facts(text) if fact not in kept)
    return vanished


# The reminder for what vanished, or None when nothing did.
def vanished_reminder(vanished):
    if not vanished:
        return None
    named = "; ".join(f"{path}: {fact}" for path, fact in vanished[:MOST_NAMED])
    more = f" (and {len(vanished) - MOST_NAMED} more)" if len(vanished) > MOST_NAMED else ""
    return (f"Gone from every doc since HEAD: {named}{more}. Compact, never lose meaning: put back or move to its "
            f"home what still holds; tell the user what was dropped and why.")


# Whether a changed file is code an architecture file should describe: anything in a covered folder, the root build
# files, and anything a Covers: line claims (.claude/settings.json); never a doc.
def is_described_code(path, prefixes):
    if path.endswith(".md"):
        return False
    in_code_folder = path.split("/", 1)[0] in docs_check.COVERED_FOLDERS or path in docs_check.ROOT_CODE_FILES
    return in_code_folder or path.startswith(prefixes)


# The doc describing a path: the one with its longest covering prefix, or None.
def describing_doc(path, covering):
    prefixes = [prefix for prefix in covering if path.startswith(prefix)]
    return covering[max(prefixes, key=len)] if prefixes else None


# The reminder for changed code whose doc did not change (covering: prefix to doc), or None. A reminder, never a
# block: most commits (fixes, tuning) change nothing a doc describes.
def docs_reminder(changed, covering):
    stale = {}
    for path in changed:
        if not is_described_code(path, tuple(covering)):
            continue
        doc = describing_doc(path, covering)
        if doc not in changed:
            stale.setdefault(doc, []).append(path)
    if not stale:
        return None
    parts = []
    for doc, paths in stale.items():
        named = ", ".join(paths[:MOST_NAMED]) + (f" (and {len(paths) - MOST_NAMED} more)" if len(paths) > MOST_NAMED
                                                 else "")
        whose = f"{doc} did not" if doc else "no docs/architecture file's Covers: line claims it"
        parts.append(f"{named} changed; {whose}")
    return (f"Docs reminder: {'. '.join(parts)}. If behaviour changed, rewrite its section (do not append) and commit "
            f"that too.")


# The paths changed since HEAD, staged or not, and new files: `git add -A && git commit` stages in the same command.
def changed_paths():
    tracked = git("diff", "HEAD", "--name-only").splitlines()
    untracked = git("ls-files", "--others", "--exclude-standard").splitlines()
    return [line for line in tracked + untracked if line]


# Every doc's text now (tracked or new Markdown), by path from the repo's root; unreadable files left out.
def docs_now():
    docs = {}
    for path in git("ls-files", "--cached", "--others", "--exclude-standard", "*.md").splitlines():
        try:
            docs[path] = (REPO_ROOT / path).read_text(encoding="utf-8", errors="replace")
        except OSError:
            pass
    return docs


# The changed docs' last committed text, by path (none on a first commit).
def docs_at_head():
    docs = {}
    for path in git("diff", "HEAD", "--name-only", "--", "*.md").splitlines():
        text = git("show", f"HEAD:{path}")
        if text:
            docs[path] = text
    return docs


# The reminders before a commit, joined, or None when there are none.
def commit_reminders():
    reminders = [vanished_reminder(vanished_facts(docs_at_head(), docs_now())),
                 docs_reminder(changed_paths(), docs_check.covering_docs(REPO_ROOT))]
    reminders = [reminder for reminder in reminders if reminder is not None]
    return " ".join(reminders) if reminders else None


# The commands check (PreToolUse, Bash and PowerShell): blocks forbidden flags, breaks of the branch flow and
# a merge or push over uncommitted files or while a heavy run goes, and a second heavy run; asks before slow runs, reminds of the
# docs before a commit.
def check_commands(event):
    command_line = event.get("tool_input", {}).get("command", "")
    in_background = bool(event.get("tool_input", {}).get("run_in_background"))
    held = refused_before(command_line)
    if held is not None:
        note(event, "blocked", "held-back", held)
        block(held)
    waits = suite_beside_commit(event, command_line)
    if waits is not None:
        note(event, "blocked", "suite-beside-commit", waits)
        # No refusal's mark, which would hold back the suite sent again.
        block(waits)
    rule, problem = first_problem([
        ("background-run", lambda: background_run(command_line, in_background)),
        ("forbidden-flags", lambda: forbidden_flags(command_line)),
        ("untagged-run", lambda: untagged_run(command_line)),
        ("heredoc-backslash", lambda: heredoc_backslash(command_line)),
        ("sed-in-place", lambda: sed_in_place(command_line)),
        ("sleep-in-loop", lambda: sleep_in_loop(command_line)),
        ("write-outside", lambda: backup_outside(command_line)),
        ("discarding-in-chain", lambda: discarding_in_chain(command_line)),
        ("git-hooks-skipped", lambda: skipped_git_hooks(command_line)),
        ("normal-priority", lambda: normal_priority_run(command_line)),
        ("outside-window", lambda: outside_the_window(command_line)),
        ("shown-window", lambda: shown_window(command_line, event.get("cwd") or project_root())),
        ("piped-suite", lambda: piped_suite(command_line)),
        ("tests-after-build", lambda: tests_after_failed_build(command_line))])
    subcommands = [name for name, _ in git_subcommands(command_line)]
    if problem is None and ("commit" in subcommands or "merge" in subcommands):
        branch = git("rev-parse", "--abbrev-ref", "HEAD")
        merging = git("rev-parse", "-q", "--verify", "MERGE_HEAD") != ""
        rule, problem = first_problem([
            ("main-branch", lambda: main_branch_problem(command_line, branch, merging)),
            ("untidied-roadmap", lambda: unmoved_steps_problem(command_line, branch,
                                                               lambda name: git("show", f"{name}:ROADMAP.md")))])
        if problem is None and "commit" in subcommands:
            committing_on = commit_branch(command_line, branch)
            rule, problem = first_problem([
                ("roadmap-line", lambda: roadmap_problem(changed_paths(), committing_on, merging)),
                ("tests-first", lambda: tests_first_problem(changed_paths(), committing_on, merging, branch_changes(),
                                                            command_line))])
    if problem is None and ("merge" in subcommands or "push" in subcommands):
        rule, problem = first_problem([
            ("uncommitted-files", lambda: uncommitted_problem(command_line, changed_paths())),
            ("merge-beside-run", lambda: merge_beside_run(command_line))])
    if problem is None:
        rule, problem = first_problem([("second-heavy-run", lambda: second_heavy_run(command_line))])
    if problem is not None:
        note(event, "blocked", rule, problem)
        refuse(problem)
    question = slow_run(command_line)
    if question is not None:
        note(event, "asked", "slow-run", question)
        ask(question)
    elif "commit" in subcommands:
        reminder = commit_reminders()
        if reminder is not None:
            note(event, "reminded", "docs-reminder", reminder)
            remind(reminder)


# The build-files check (PreToolUse, Edit and Write): the text an edit would put in a build file or a Python script.
def check_build_files(event):
    tool_input = event.get("tool_input", {})
    text = tool_input.get("new_string") or tool_input.get("content") or ""
    path = tool_input.get("file_path", "")
    rule, problem = first_problem([
        ("forbidden-flags", lambda: forbidden_flags_in_build_file(path, text)),
        ("relative-program", lambda: relative_program_in_script(path, text))])
    if problem is not None:
        note(event, "blocked", rule, problem)
        refuse(problem)


# The format hook (PostToolUse, Edit and Write): formats a just-written C++ file in place with the repo's
# .clang-format. A failure is shown to Claude (exit 2 after the tool ran), so an unformatted file is never silent.
def check_format(event):
    path = Path(event.get("tool_input", {}).get("file_path", ""))
    # The project's root, not the event's cwd: that is the shell's folder after a cd.
    root = project_root()
    if not path.is_file() or not wants_format(path, root):
        return
    program = clang_format()
    if program is None:
        block_unformatted(event, f"clang-format was not found, so {path.name} is not formatted: install it with "
                                 "MSYS2 (pacman).")
    result = subprocess.run([program, "-i", f"--style=file:{root / '.clang-format'}", str(path)], capture_output=True,
                            text=True)
    if result.returncode != 0:
        block_unformatted(event, f"clang-format failed on {path.name}: {result.stderr.strip()}")
    block_split_words(event, [path], root)


# Shows Claude what formatting left to do. The edit is made by then, so it counts as a reminder.
def block_unformatted(event, reason):
    note(event, "reminded", "formatting", reason)
    block(reason)


# Words split across string literals, which clang-format leaves in a long one (MISTAKES_FIXED.md), shown once the files
# are formatted, as the format check would show them in the suite.
def block_split_words(event, paths, root):
    problems = []
    for path in paths:
        problems += split_words_in(path, path.relative_to(root).as_posix() if path.is_relative_to(root) else path.name)
    if problems:
        block_unformatted(event, "\n".join(problems) +
                          "\nBuild long text from named strings joined with +, never adjacent literals.")


# The changed-files format hook (PostToolUse, Bash and PowerShell): formats the C++ files git sees changed or new, as
# a script's edit skips the Edit hook (MISTAKES_FIXED.md). clang-format rewrites only files it changes, so its cost grows
# with what changed, not with the repo.
def check_changed_format(event):
    root = project_root()
    listed = []
    for arguments in [["diff", "HEAD", "--name-only"], ["ls-files", "--others", "--exclude-standard"]]:
        result = subprocess.run(["git", "-C", str(root), *arguments], capture_output=True, encoding="utf-8",
                                errors="replace")
        listed += result.stdout.splitlines() if result.returncode == 0 else []
    paths = [root / line for line in listed if line and (root / line).is_file() and wants_format(root / line, root)]
    if not paths:
        return
    program = clang_format()
    if program is None:
        block_unformatted(event, "clang-format was not found, so the C++ files this command changed are not "
                                 "formatted: install it with MSYS2 (pacman).")
    result = subprocess.run([program, "-i", f"--style=file:{root / '.clang-format'}", *map(str, paths)],
                            capture_output=True, text=True)
    if result.returncode != 0:
        block_unformatted(event, "clang-format failed on the C++ files this command changed: "
                                 f"{result.stderr.strip()}")
    block_split_words(event, paths, root)


# The runs check (Stop): keeps the turn going while one of Claude's runs of caracal goes (CLAUDE.md rule 11). Every
# time, whether or not a Stop hook already fired: a run Claude started, Claude can stop.
def check_runs(event):
    pids = claudes_runs(processes_named(CARACAL_PROGRAM))
    if pids:
        reason = (f"Your caracal runs are still going (process {', '.join(map(str, pids))}). Stop-Process -Id each, "
                  f"then check Get-Process caracal (CLAUDE.md rule 11).")
        note(event, "blocked", "runs-going", reason)
        block(reason)


# A question for the user's design decision opens a reply so (CLAUDE.md, "Docs"); a mistake at 3, or asked again at
# a later count, is asked alike, but is no design decision.
DECISION = "Decision needed:"
MISTAKE_DECISION = re.compile(r"Decision needed: mistake at \d+")


# The transcript's entries, one JSON object a line; a line that can't be read is skipped.
def transcript_entries(path):
    try:
        lines = Path(path).read_text(encoding="utf-8", errors="replace").splitlines()
    except OSError:
        return []
    entries = []
    for line in lines:
        try:
            entries.append(json.loads(line))
        except json.JSONDecodeError:
            continue
    return entries


def message_blocks(entry):
    content = (entry.get("message") or {}).get("content")
    return content if isinstance(content, list) else []


# The text of Claude's last reply that has any: the event's own copy when Claude Code gives one.
def last_reply(event, entries):
    if isinstance(event.get("last_assistant_message"), str):
        return event["last_assistant_message"]
    for entry in reversed(entries):
        if entry.get("type") != "assistant":
            continue
        texts = [block.get("text", "") for block in message_blocks(entry) if block.get("type") == "text"]
        if texts:
            return "\n".join(texts)
    return ""


# Whether plan-change was loaded this session: called by Claude, or typed by the user as /plan-change.
def plan_change_loaded(entries):
    for entry in entries:
        content = (entry.get("message") or {}).get("content")
        if entry.get("type") == "user" and isinstance(content, str) and "<command-name>/plan-change" in content:
            return True
        for block in message_blocks(entry):
            if block.get("type") == "tool_use" and block.get("name") == "Skill" and \
                    (block.get("input") or {}).get("skill") == "plan-change":
                return True
    return False


# The decisions check (Stop): a design question asked with plan-change never loaded this session keeps the turn going
# once, so its options are checked first (MISTAKES_FIXED.md: an option worse in every case, offered three times).
def check_decisions(event):
    if event.get("stop_hook_active"):
        return
    entries = transcript_entries(event.get("transcript_path", ""))
    reply = last_reply(event, entries)
    if DECISION not in MISTAKE_DECISION.sub("", reply):
        return
    if not plan_change_loaded(entries):
        reason = ("This reply asks a 'Decision needed:' question, but the plan-change skill wasn't loaded this "
                  "session. Load it, check each option has a pro the others lack (leave out any that has none), then "
                  "ask again.")
        note(event, "blocked", "decision-unplanned", reason)
        block(reason)


# The source files a killed plant run left planted: the plant tool's backups, there only while a plant is in.
def left_plants(root):
    backup = root / plant.BACKUP
    if not backup.is_dir():
        return []
    return sorted(path.relative_to(backup).as_posix() for path in backup.rglob("*") if path.is_file())


# The session-start check (SessionStart): a plant left in, and mistakes at 3 whose fix still waits for the user's
# answer, told to Claude and shown to the user, so a proposal can't sit unseen in a table (docs/MISTAKES_FIXED.md).
def check_session_start(event):
    root = project_root()
    told = []
    planted = left_plants(root)
    if planted:
        told.append("A plant run was killed with a bug still in: first run 'python -I tools/run.py --name \"Planted "
                    "bugs\" -- python -I tools/plant.py --restore', which puts back " + ", ".join(planted) + ".")
        note(event, "reminded", "left-plants", told[-1])
    undecided = docs_check.undecided_mistakes(root)
    if undecided:
        told.append("Decision needed: mistakes at 3 or more with cases since the user's last answer. Ask the user "
                    "about each, one at a time, as its own question headed 'Decision needed: mistake at N', N its "
                    "count:\n" +
                    "\n".join(f"- {line}" for line in undecided))
        note(event, "reminded", "undecided-mistakes", told[-1])
    if not told:
        return
    text = "\n\n".join(told)
    print(json.dumps({"systemMessage": text,
                      "hookSpecificOutput": {"hookEventName": "SessionStart", "additionalContext": text}}))


CHECKS = {"commands": check_commands, "build-files": check_build_files, "format": check_format,
          "changed-format": check_changed_format, "runs": check_runs, "decisions": check_decisions,
          "session-start": check_session_start}


# The hook event Claude Code writes on stdin. utf-8-sig: a PowerShell pipe puts a byte-order mark first.
def read_event(stream):
    return json.loads(stream.read().decode("utf-8-sig") or "{}")


if __name__ == "__main__":
    CHECKS[sys.argv[1]](read_event(sys.stdin.buffer))
