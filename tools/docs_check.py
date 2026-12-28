"""Checks that keep the docs true and small (docs/architecture/docs-check.md).

Run from the repo root: python -I tools/docs_check.py. Prints each problem and exits 1 if there are any.
The limits are the ones .claude/rules/docs.md states; each is named once, here.
"""

import re
import sys
from pathlib import Path

# Python's -I leaves the script's own folder off the path.
sys.path.insert(0, str(Path(__file__).resolve().parent))

import move_syntax  # noqa: E402
from roadmap import FINISHED_FOLDER, LOG_PART_KILOBYTES  # noqa: E402

KILOBYTE = 1024

# What loads into every session stays small; a reference file past its budget splits into narrower topics.
ROOT_CLAUDE_KILOBYTES = 8
RULE_FILE_KILOBYTES = 4
# The Python cheat sheet is an index, loaded when Caracal is written, of one sheet a topic, read when its topic comes up
# (the user's choice, Dec 12 2026); each is budgeted as a rule.
CHEAT_SHEET_INDEX = ".claude/rules/caracal.md"
CHEAT_SHEETS_FOLDER = ".claude/cheatsheets"
README_KILOBYTES = 20

# The sheet listing the names a program can't use (the user's choice, Dec 14 2026), each list the first code span of its
# line, and where the compiler keeps its own: a file, and what finds names in it.
TAKEN_NAMES_SHEET = f"{CHEAT_SHEETS_FOLDER}/syntax.md"
TAKEN_NAMES = {
    "**Keywords:**": [("src/lex/keywords.cpp", re.compile(r'Keyword\{\.text = "([^"]+)"'))],
    "**Built in:**": [
        ("src/check/context.cpp", re.compile(r'\{\.text = "([^"]+)",\s*\.kind = BindingKind::')),
        ("src/check/maths.cpp", re.compile(r'MathsName\{\.text = "([^"]+)"')),
        ("src/program/types.h", re.compile(r'numberNames\[\] = \{([^}]*)\}')),
        ("src/program/types.h", re.compile(r'Type::boolean\) \{\s*return "([^"]+)"')),
    ],
}
# A letter outside ASCII as C++ writes it, `\U000003C0`.
ESCAPED_LETTER = re.compile(r"\\U([0-9A-F]{8})")
REFERENCE_FILE_KILOBYTES = 20

# Where the build log's parts go once it passes its budget.
BUILD_LOG_PARTS_FOLDER = "docs/buildlog"

# Longer than about four sentences is a wall of prose in a file Claude reads as rules. Table rows are exempt.
LONGEST_RULE_LINE = 400

# A roadmap step is one short line; code and link targets do not count, so long branch names cost nothing.
LONGEST_ROADMAP_STEP = 120

# Folders that hold no docs of ours: build output, git's own and the hooks' counts.
SKIPPED_FOLDERS = {"build", ".git", "hook-log"}

# Files that are code or docs: a bare name with one of these is looked for in the repo.
CODE_EXTENSIONS = (".md", ".h", ".cpp", ".py", ".ps1")

# Build outputs and the hooks' counts, which a doc may name: they need not exist.
UNVERSIONED_PREFIXES = ("build/", "hook-log/")

# Characters no repo path holds: placeholders (<name>), wildcards, commands, Windows paths, links, assignments, home
# folders (~/).
NOT_IN_PATHS = set(' <>*{}\\:$="~')

# Twelve identical words in a row are almost never a coincidence, while shorter runs catch stock phrases.
REPEATED_RUN_WORDS = 12

# Where every code file needs an architecture file's Covers: line, and whose names docs may mention.
COVERED_FOLDERS = ("src", "tests", "tools")

# Build files at the root whose names docs may mention, besides the code in COVERED_FOLDERS.
ROOT_CODE_FILES = ("CMakeLists.txt", "CMakePresets.json", ".clang-format")

# A date as the docs write them ("2026-11-25", "Nov 25"): history, which belongs in the build log or roadmap.
DATE = re.compile(r"\b(19|20)\d\d-\d\d-\d\d\b|\b(Jan|Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec)[a-z]* \d{1,2}\b")

# A decision's attribution, which keeps its date by Caracal's docs rules: "the user's rule, Dec 1 2026", "(the user's
# choice, Nov 25, 2026)". Not history, so the report leaves its date alone.
USERS_DECISION = re.compile(r"[Tt]he user's [a-z ]+, (Jan|Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec)[a-z]* \d{1,2},? \d{4}")

# A timing ("16 ms", "60 fps"): measured, it belongs in the build log; a budget may stay.
MEASUREMENT = re.compile(r"\b\d+(\.\d+)? ?(ms|us|fps|FPS)\b")

# Where Claude's mistakes are counted; at this count Claude asks the user for a fix, and the line records the answer
# with the count it was given at, "at 4 the user approved" or "the user declined at 4". An answer holds for its count
# only: each case after it asks again (the user's rule, Dec 17 2026).
MISTAKES_FILE = "docs/MISTAKES.md"
MISTAKE_PROPOSAL_COUNT = 3
USERS_ANSWER = re.compile(r"\bat (\d+),? the user (?:approved|declined|chose)\b|\bthe user (?:approved|declined|chose) at (\d+)\b",
                          re.IGNORECASE)

# Each error value's kind, the file of its one maker, and the maker, which takes a receipt
# (docs/research/ERROR_RECEIPTS.md).
ERROR_VALUE_MAKERS = (
    ("OperandKind::error", "src/check/checker.h", "Operand::broken", "an error operand"),
    ("BindingKind::broken", "src/check/scopes.h", "Binding::broken", "a broken name"),
)


# Each type left unknown after a message, the file of its one maker, and the maker, which takes the message's cause.
ERROR_TYPE_MAKERS = (
    ("Type::error", "src/check/broken_types.cpp", "BrokenTypes::make", "an error type"),
    ("Type::unknown", "src/check/broken_types.cpp", "BrokenTypes::make", "an unknown type"),
)


# What making one looks like: the kind after an `=` that isn't `==` or `!=`, or after a choice's `?` or `:`.
def making(kind):
    return re.compile(r"((?<![=!<>])=|\?|(?<![:\w]):)\s*" + re.escape(kind) + r"\b")


# A type is a whole value, so any spelling of it makes one, but after `==`, `!=` or `case`, with or without
# `program::`.
def type_making(kind):
    return re.compile(r"(?<![=!]=)(?<![=!]= )(?<!case )(?<!::)(?:program::)?" + re.escape(kind) + r"\b")

# The files that hold the compiler's clock interface, the only ones that may read the OS's (rule 9).
CLOCK_FILES = ("src/base/clock.h", "src/base/clock.cpp")

# The one file naming the OS's clock for programs, not the compiler: a window's steady beat (the user's yes, Dec 28
# 2026).
PROGRAM_CLOCK_FILES = ("src/runtime/desktop_window.h",)

# Ways C++ reads the OS's time: the standard library's clocks, C's time() and clock(), Windows' and POSIX's own. A
# name that only contains such a word (timeout(, runtime(, x.clock()) is not one.
OS_CLOCK = re.compile(
    r"\b(steady_clock|system_clock|high_resolution_clock|GetTickCount(64)?|QueryPerformanceCounter|GetSystemTime\w*"
    r"|timeGetTime|clock_gettime|gettimeofday)\b"
    r"|(?<![\w.:>])(std::)?(time|clock)\s*\(\s*(nullptr|NULL|0)?\s*\)")


def relative(root, file):
    return file.relative_to(root).as_posix()


def is_skipped(root, file):
    return bool(SKIPPED_FOLDERS.intersection(file.relative_to(root).parts))


def markdown_files(root):
    return [file for file in sorted(root.rglob("*.md")) if not is_skipped(root, file)]


# The files Claude reads as instructions: CLAUDE.md files, rules, skills and cheat sheets.
def is_rule_file(path):
    return bool(path == "CLAUDE.md" or path.endswith("/CLAUDE.md") or re.fullmatch(r"\.claude/rules/[^/]+\.md", path)
                or re.fullmatch(r"\.claude/skills/[^/]+/SKILL\.md", path)
                or re.fullmatch(rf"{re.escape(CHEAT_SHEETS_FOLDER)}/[^/]+\.md", path))


# A file's budget in kilobytes, or None when it has none.
def budget_of(path):
    if path == "CLAUDE.md":
        return ROOT_CLAUDE_KILOBYTES
    if is_rule_file(path):
        return RULE_FILE_KILOBYTES
    if path == "README.md":
        return README_KILOBYTES
    if path == "docs/DESIGN.md" or re.fullmatch(r"docs/(architecture|research|design)/[^/]+\.md", path):
        return REFERENCE_FILE_KILOBYTES
    # The build log's index, each of its parts, and the roadmap's finished steps.
    if path == "docs/BUILDLOG.md" or re.fullmatch(rf"({BUILD_LOG_PARTS_FOLDER}|{FINISHED_FOLDER})/[^/]+\.md", path):
        return LOG_PART_KILOBYTES
    return None


# A doc's lines with their numbers, leaving out fenced code blocks: commands and examples there are not prose.
def prose_lines(text):
    lines = []
    in_code = False
    for number, line in enumerate(text.split("\n"), start=1):
        if line.lstrip().startswith("```"):
            in_code = not in_code
            continue
        if not in_code:
            lines.append((number, line))
    return lines


def backticked(line):
    return re.findall(r"`([^`]+)`", line)


# ---- Sizes ----


def check_budgets(root):
    problems = []
    for file in markdown_files(root):
        path = relative(root, file)
        budget = budget_of(path)
        size = file.stat().st_size
        if budget is not None and size > budget * KILOBYTE:
            problems.append(f"{path}: {size / KILOBYTE:.1f} KB, over its budget of {budget} KB")
    return problems


def check_rule_lines(root):
    problems = []
    for file in markdown_files(root):
        path = relative(root, file)
        if not is_rule_file(path):
            continue
        for number, line in prose_lines(file.read_text(encoding="utf-8")):
            if len(line) > LONGEST_RULE_LINE and not line.lstrip().startswith("|"):
                problems.append(f"{path}:{number}: a line of {len(line)} characters (at most {LONGEST_RULE_LINE})")
    return problems


# A step's prose: the text after its checkbox, without `code` spans and without link targets.
def step_prose(text):
    text = re.sub(r"`[^`]*`", "", text)
    return re.sub(r"\]\([^)]*\)", "]", text)


def check_roadmap_steps(root):
    roadmap = root / "ROADMAP.md"
    if not roadmap.exists():
        return []
    problems = []
    for number, line in prose_lines(roadmap.read_text(encoding="utf-8")):
        step = re.match(r"\s*- \[[ x]\] (.*)", line)
        if step is None:
            continue
        length = len(step_prose(step.group(1)))
        if length > LONGEST_ROADMAP_STEP:
            problems.append(f"ROADMAP.md:{number}: a step of {length} characters of prose "
                            f"(at most {LONGEST_ROADMAP_STEP})")
    return problems


# Each lesson but the last ends on a link to the next, so a reader goes on without the index
# (docs/design/lessons.md). Lessons are numbered, so their names sort in reading order.
def check_lesson_links(root):
    lessons = sorted((root / "docs" / "learn").glob("*.md"))
    problems = []
    for lesson, following in zip(lessons, lessons[1:]):
        lines = [line for line in lesson.read_text(encoding="utf-8").splitlines() if line.strip()]
        if not lines or f"]({following.name})" not in lines[-1]:
            problems.append(f"{relative(root, lesson)}: its last line should link to the next lesson, "
                            f"{following.name}")
    return problems


# The README lists every lesson, so a visitor finds them from the front page.
def check_readme_lessons(root):
    readme = root / "README.md"
    text = readme.read_text(encoding="utf-8") if readme.is_file() else ""
    lessons = [relative(root, lesson) for lesson in sorted((root / "docs" / "learn").glob("*.md"))]
    return [f"README.md: no link to the lesson {lesson}" for lesson in lessons if f"]({lesson})" not in text]


# A sheet the index doesn't link is never read: nothing loads it on its own.
def check_cheat_sheets(root):
    index = root / CHEAT_SHEET_INDEX
    text = index.read_text(encoding="utf-8") if index.is_file() else ""
    sheets = sorted((root / CHEAT_SHEETS_FOLDER).glob("*.md"))
    return [f"{CHEAT_SHEET_INDEX}: no link to the cheat sheet {relative(root, sheet)}" for sheet in sheets
            if f"](../cheatsheets/{sheet.name})" not in text]


# What one of the compiler's lists holds, in its order; a list inside one match is split at its commas.
def names_in_source(text, pattern):
    names = [name.strip().strip('"') for found in pattern.findall(text) for name in found.split(",")]
    return [ESCAPED_LETTER.sub(lambda letter: chr(int(letter.group(1), 16)), name) for name in names]


# The names already taken, as the syntax sheet lists them and as the compiler has them, read from its source, so the
# check needs no build. A source giving none is told, as its list is then written in a way the pattern misses.
def check_taken_names(root):
    sheet = root / TAKEN_NAMES_SHEET
    lines = sheet.read_text(encoding="utf-8").splitlines() if sheet.is_file() else []
    problems = []
    for start, sources in TAKEN_NAMES.items():
        if not all((root / path).is_file() for path, _ in sources):
            continue
        taken = []
        for path, pattern in sources:
            names = names_in_source((root / path).read_text(encoding="utf-8"), pattern)
            if not names:
                problems.append(f"{path}: no names found for the {start.strip('*:')} line of {TAKEN_NAMES_SHEET}; "
                                f"is the list written another way? (TAKEN_NAMES in tools/docs_check.py)")
            taken += names
        found = [(number, line) for number, line in enumerate(lines, start=1) if line.startswith(start)]
        if not found:
            problems.append(f"{TAKEN_NAMES_SHEET}: no line starting {start}")
            continue
        number, line = found[0]
        listed = next(iter(backticked(line)), "").split()
        where = f"{TAKEN_NAMES_SHEET}:{number}: {start.strip('*:')}"
        problems += [f"{where} leaves out `{name}`, which the compiler takes" for name in taken if name not in listed]
        problems += [f"{where} has `{name}`, which the compiler no longer takes" for name in listed
                     if name not in taken]
    return problems


# ---- Paths named in docs ----


# Docs saying how things are now. The roadmap, build log and research may name what is planned or gone.
def is_current_doc(path):
    return bool(is_rule_file(path) or path in ("README.md", "docs/INDEX.md", "docs/LAYOUT.md")
                or re.fullmatch(r"docs/architecture/[^/]+\.md", path))


# Whether a code span names a file or folder of the repo, rather than a command, a placeholder or another name.
def is_repo_path(span):
    if NOT_IN_PATHS.intersection(span) or span.startswith("-") or not re.search(r"[A-Za-z]", span):
        return False
    if "/" not in span and (span.startswith(".") or not span.endswith(CODE_EXTENSIONS)):
        return False
    return not span.startswith(UNVERSIONED_PREFIXES)


def repo_file_names(root):
    return {file.name for file in root.rglob("*") if file.is_file() and not is_skipped(root, file)}


# A path is looked for from the repo root, src/ and the doc's own folder, with or without .h or .cpp (docs name a
# module by its stem: base/utf8).
def path_exists(root, span, doc):
    for base in (root, root / "src", doc.parent):
        for suffix in ("", ".h", ".cpp"):
            if (base / (span + suffix)).exists():
                return True
    return False


def check_paths(root):
    names = repo_file_names(root)
    # The layout table is the plan for src/: its folders may be named before they exist. So may the folders this check
    # reads, as the docs describe them before the first code.
    planned_folders = {f"{folder}/" for folder in layout_layers(root)}
    planned_folders.update(f"{folder}/" for folder in COVERED_FOLDERS + (BUILD_LOG_PARTS_FOLDER,))
    problems = []
    for file in markdown_files(root):
        path = relative(root, file)
        if not is_current_doc(path):
            continue
        for number, line in prose_lines(file.read_text(encoding="utf-8")):
            for span in backticked(line):
                if not is_repo_path(span) or span in planned_folders:
                    continue
                found = path_exists(root, span, file) if "/" in span else span in names
                if not found:
                    problems.append(f"{path}:{number}: `{span}` does not exist")
    return problems


# ---- The index ----


# Every doc under docs/ is listed in docs/INDEX.md, as a link from there: [syntax](design/syntax.md).
def check_index(root):
    index_file = root / "docs" / "INDEX.md"
    index = index_file.read_text(encoding="utf-8") if index_file.exists() else ""
    problems = []
    for file in markdown_files(root):
        path = relative(root, file)
        if path.startswith("docs/") and path != "docs/INDEX.md" and f"]({path[len('docs/'):]})" not in index:
            problems.append(f"{path} is missing from docs/INDEX.md")
    return problems


# ---- Coverage ----


# The prefixes architecture files claim on their "Covers:" line, each with the doc claiming it.
def covering_docs(root):
    docs = {}
    for file in sorted((root / "docs" / "architecture").glob("*.md")):
        for line in file.read_text(encoding="utf-8").split("\n"):
            if line.startswith("Covers:"):
                docs.update((prefix, relative(root, file)) for prefix in backticked(line))
                break
    return docs


# The prefixes architecture files claim on their "Covers:" line.
def covered_prefixes(root):
    return tuple(covering_docs(root))


# Every code file in src/, tests/ and tools/ is claimed by an architecture file's Covers: line, so each has one
# place that says how it works.
def check_coverage(root):
    prefixes = covered_prefixes(root)
    problems = []
    for folder in COVERED_FOLDERS:
        for file in sorted((root / folder).rglob("*")):
            path = relative(root, file)
            if file.is_file() and path.endswith(CODE_EXTENSIONS) and not path.startswith(prefixes):
                problems.append(f"{path} is on no docs/architecture file's Covers: line")
    return problems


# ---- Layers ----


# Each src/ folder's layer, from the table in docs/LAYOUT.md: rows like "| 0 | `base/` | Strings |".
def layout_layers(root):
    layout = root / "docs" / "LAYOUT.md"
    if not layout.exists():
        return {}
    layers = {}
    for line in layout.read_text(encoding="utf-8").split("\n"):
        row = re.match(r"\|\s*(\d+)\s*\|\s*`([^`/]+)/`\s*\|", line)
        if row is not None:
            layers[row.group(2)] = int(row.group(1))
    return layers


# Why an include breaks the layers (CLAUDE.md rule 10), or None when it keeps them.
def include_problem(target, folder, layers):
    if "/" not in target or target.startswith("."):
        return "includes are written from the src root with their folder, never ../"
    target_folder = target.split("/")[0]
    if target_folder == folder:
        return None
    if target_folder not in layers:
        return f"its folder {target_folder}/ is not in docs/LAYOUT.md"
    if layers[target_folder] >= layers[folder]:
        return f"layer {layers[target_folder]} from layer {layers[folder]}: only lower layers may be included"
    return None


# Each C++ file in src/, sorted: (the file, its repo path, its src/ folder).
def src_code_files(root):
    for file in sorted((root / "src").rglob("*")):
        if file.is_file() and file.suffix in (".h", ".cpp"):
            yield file, relative(root, file), file.relative_to(root / "src").parts[0]


# Each #include of a file: (its line number, the opening quote or bracket, the included name).
def includes_of(file):
    for number, line in enumerate(file.read_text(encoding="utf-8").split("\n"), start=1):
        include = re.match(r'\s*#\s*include\s*([<"])([^>"]+)[>"]', line)
        if include is not None:
            yield number, include.group(1), include.group(2)


# Every quoted #include in src/ comes from the file's own folder or a folder of a lower layer.
def check_layers(root):
    layers = layout_layers(root)
    problems = []
    for file, path, folder in src_code_files(root):
        if folder not in layers:
            problems.append(f"{path}: its folder src/{folder}/ is not in docs/LAYOUT.md")
            continue
        for number, opening, target in includes_of(file):
            reason = include_problem(target, folder, layers) if opening == '"' else None
            if reason is not None:
                problems.append(f"{path}:{number}: includes `{target}`: {reason}")
    return problems


# The OS's clock read in src/ outside the clock's own files (CLAUDE.md rule 9): the compiler reads time only through
# its clock interface, so a test can hand it a fake one. A line's // comment is not code.
def check_os_clock(root):
    problems = []
    for file, path, folder in src_code_files(root):
        if path in CLOCK_FILES or path in PROGRAM_CLOCK_FILES:
            continue
        for number, line in enumerate(file.read_text(encoding="utf-8").split("\n"), start=1):
            found = OS_CLOCK.search(line.split("//")[0])
            if found is not None:
                problems.append(f"{path}:{number}: reads the OS clock (`{found.group(0).strip()}`): the compiler "
                                f"reads time only through its clock interface (rule 9)")
    return problems


# Lines in src/ that make an error value other than by its one maker (ERROR_VALUE_MAKERS): an assignment,
# initializer or choice giving its kind. Comparing with it, a `case` and passing it to a search pass. An error type
# (ERROR_TYPE_MAKERS) is refused wherever it is spelled, but compared or a `case`.
def check_error_values(root):
    problems = []
    kinds_seen = set()
    patterns = ([(kind, making(kind), maker_file, maker, what) for kind, maker_file, maker, what in ERROR_VALUE_MAKERS]
                + [(kind, type_making(kind), maker_file, maker, what)
                   for kind, maker_file, maker, what in ERROR_TYPE_MAKERS])
    for file, path, folder in src_code_files(root):
        for number, line in enumerate(file.read_text(encoding="utf-8").split("\n"), start=1):
            code = line.split("//")[0]
            for kind, pattern, maker_file, maker, what in patterns:
                if pattern.search(code) is None:
                    continue
                # Each kind once in its maker's file: the maker's own line.
                if path == maker_file and kind not in kinds_seen:
                    kinds_seen.add(kind)
                    continue
                problems.append(f"{path}:{number}: makes {what} without a receipt: use `{maker}` with the receipt "
                                f"of the message told")
    return problems


# ---- Repeated text ----


# A doc's prose as lowercase words: letters and digits, everything else a separator.
def doc_words(text):
    words = []
    for _, line in prose_lines(text):
        words.extend(re.findall(r"[a-z0-9]+", line.lower()))
    return words


# The same fact written in two places, found by shingling (Broder 1997, how search engines spot copied pages): every
# run of twelve words is looked up in a dictionary keyed by the run (Python hashes it), so the cost grows with the
# words read, not with pairs of docs. Reported once per pair of docs, with the first run they share.
def check_repeats(root):
    first_doc_of_run = {}
    pairs_reported = set()
    problems = []
    for file in markdown_files(root):
        path = relative(root, file)
        if not is_current_doc(path):
            continue
        words = doc_words(file.read_text(encoding="utf-8"))
        for first in range(len(words) - REPEATED_RUN_WORDS + 1):
            run = tuple(words[first:first + REPEATED_RUN_WORDS])
            seen = first_doc_of_run.setdefault(run, path)
            if seen == path or (seen, path) in pairs_reported:
                continue
            pairs_reported.add((seen, path))
            problems.append(f'{seen} and {path} repeat "{" ".join(run)}": keep it in one, link to it from the other')
    return problems


# Caracal as written before Dec 15 2026, `if x > 0:` and `x: mut f64`, in a doc's code block, a program or a test.
def check_old_forms(root):
    return move_syntax.old_forms_in_repo(root)


def all_problems(root):
    return (check_budgets(root) + check_rule_lines(root) + check_roadmap_steps(root) + check_lesson_links(root)
            + check_readme_lessons(root) + check_cheat_sheets(root) + check_taken_names(root)
            + check_paths(root)
            + check_index(root) + check_coverage(root) + check_layers(root) + check_os_clock(root)
            + check_error_values(root) + check_repeats(root) + check_old_forms(root)
            + check_mistake_fix_names(root))


# A ticked roadmap line fixing a mistake, and its branch: "- [x] A mistake at 9: ...: `branch`".
MISTAKE_FIX_LINE = re.compile(r"^\s*- \[x\] A mistake at [^:]*:.*`([a-z0-9-]+)`\s*$")
MISTAKES_FIXED_FILE = "docs/MISTAKES_FIXED.md"


# Each mistake fix built is named by a row of either mistake file, so the user's answer that chose it was written in;
# one answered on Dec 16 2026 never was (docs/MISTAKES.md's rules).
def check_mistake_fix_names(root):
    files = [root / "ROADMAP.md", *sorted((root / FINISHED_FOLDER).glob("*.md"))]
    rows = "".join((root / name).read_text(encoding="utf-8") for name in (MISTAKES_FILE, MISTAKES_FIXED_FILE)
                   if (root / name).exists())
    problems = []
    for file in files:
        if not file.exists():
            continue
        name = file.relative_to(root).as_posix()
        for number, line in enumerate(file.read_text(encoding="utf-8").splitlines(), start=1):
            fix = MISTAKE_FIX_LINE.match(line)
            if fix is not None and f"`{fix.group(1)}`" not in rows:
                problems.append(f"{name}:{number}: the mistake fix `{fix.group(1)}` is named by no row of "
                                f"{MISTAKES_FILE} or {MISTAKES_FIXED_FILE}: write the user's answer into its row")
    return problems


# ---- The docs report (warnings, never a failure) ----


# A line without its `code` spans: a path or command may hold digits that are not dates or timings.
def without_code(line):
    return re.sub(r"`[^`]*`", "", line)


# Every name in the code, its build files and its tools, in lowercase: the names a doc may put in backticks.
def code_identifiers(root):
    files = [root / name for name in ROOT_CODE_FILES if (root / name).exists()]
    for folder in COVERED_FOLDERS:
        files.extend(file for file in (root / folder).rglob("*") if file.is_file() and not is_skipped(root, file))
    # This check's own tests hold made-up names as data (`OldDecoder`): counted, every name would seem to exist.
    files = [file for file in files if relative(root, file) != "tools/test_docs_check.py"]
    names = set()
    for file in files:
        names.add(file.stem.lower())
        text = file.read_text(encoding="utf-8", errors="replace")
        names.update(name.lower() for name in re.findall(r"[A-Za-z0-9_]+", text))
    return names


# Whether the code has a name, in any case, whole or as underscore-separated parts of a longer one (`RUN_WORDS` in
# REPEATED_RUN_WORDS).
def code_has(identifiers, name):
    wanted = name.lower()
    if wanted in identifiers:
        return True
    pattern = re.compile(rf"(^|_){re.escape(wanted)}(_|$)")
    return any(pattern.search(identifier) for identifier in identifiers)


# The parts of a backticked span that name code: `Type`, `function()`, `Type::member`. Only spans that look like code
# (a capital past the first letter, an underscore, :: or a call) count, so plain words (`make`, `quit`) are not names.
def code_names(span):
    # Hex numbers in capitals (bytes like `BF` and `ED`) are values, not names; a span with spaces is Caracal code or a
    # command (`square(x: f64) := x^2`).
    if re.fullmatch(r"[0-9A-F]+", span) or re.search(r"\s", span):
        return []
    looks_like_code = "(" in span or "::" in span
    parts = span.split("(")[0].split("::")
    for part in parts:
        if not re.fullmatch(r"[A-Za-z][A-Za-z0-9_]*", part):
            return []
        if "_" in part or any(character.isupper() for character in part[1:]):
            looks_like_code = True
    return parts if looks_like_code else []


# What the docs-review skill reads at the end of a phase: dates and measurements that belong in the build log or the
# roadmap, and backticked names the code no longer has. Warnings, not failures: a budget ("16 ms a frame") is a
# measurement-shaped fact that belongs where it is, and a rule may name what a later branch builds.
def docs_warnings(root):
    identifiers = code_identifiers(root)
    warnings = []
    for file in markdown_files(root):
        path = relative(root, file)
        if not is_current_doc(path):
            continue
        spans_warned = set()
        for number, line in prose_lines(file.read_text(encoding="utf-8")):
            where = f"{path}:{number}"
            prose = USERS_DECISION.sub("", without_code(line))
            date = DATE.search(prose)
            if date is not None:
                warnings.append(f'{where} has a date ("{date.group()}"): history goes in the build log')
            measurement = MEASUREMENT.search(prose)
            if measurement is not None:
                warnings.append(f'{where} has a measurement ("{measurement.group()}"): if it was measured, '
                                f"not a budget, it goes in the build log")
            # Once per span in a doc, however many of its parts are missing (a type and its member both planned).
            for span in backticked(line):
                if span in spans_warned:
                    continue
                if any(not code_has(identifiers, name) for name in code_names(span)):
                    spans_warned.add(span)
                    warnings.append(f"{where} names `{span}`, which the code no longer has")
    return warnings


# Lines of MISTAKES.md's table at the proposal mark whose fix the user has not yet answered (the user's rule, Dec 3
# 2026; shown each session after four proposals went unseen). The table's columns: mistake, count, last, prevention.
def undecided_mistakes(root):
    file = root / MISTAKES_FILE
    if not file.exists():
        return []
    found = []
    for number, line in enumerate(file.read_text(encoding="utf-8").splitlines(), start=1):
        cells = [cell.strip() for cell in line.strip().strip("|").split("|")]
        if len(cells) < 4 or not cells[1].isdigit() or int(cells[1]) < MISTAKE_PROPOSAL_COUNT:
            continue
        answered = [int(at or later) for at, later in USERS_ANSWER.findall(cells[-1])]
        if not answered:
            found.append(f"{MISTAKES_FILE}:{number}, count {cells[1]}: {cells[0]}")
        elif int(cells[1]) > max(answered):
            found.append(f"{MISTAKES_FILE}:{number}, count {cells[1]}, last answered at {max(answered)}: {cells[0]}")
    return found


# tools/docs_check.py [--report]: the check fails on any problem; --report prints the warnings and never fails.
def main(arguments, root):
    if "--report" in arguments:
        warnings = docs_warnings(root) + [f"{line}: waits for the user's answer" for line in undecided_mistakes(root)]
        for warning in warnings:
            print(warning)
        print(f"{len(warnings)} docs warnings")
        return 0
    problems = all_problems(root)
    for problem in problems:
        print(f"docs: {problem}")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:], Path.cwd()))
