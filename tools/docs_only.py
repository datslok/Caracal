"""Tells from git whether a branch changed only docs, so the docs check is enough, or only examples and docs, so what
reads them is, and whether there is anything to test at all: for tools/suite.py (docs/architecture/testing.md; the
user's choices, Dec 12, 17 and 31 2026).

Anything unclear counts as needing the whole suite.
"""

import subprocess
from pathlib import Path

# The docs the C++ tests read and the compiler holds: a change there needs the whole suite.
TESTED_DOCS = "docs/learn/"

EXAMPLES = "examples/"

# What reads the examples: the C++ tests by name, and the Python scripts. A test finds any that is missing here.
EXAMPLE_TESTS = (
    "aBrokenLineOfAnExampleGivesOneMessage",
    "everyExampleRunsCleanly",
    "theDrumComesFourTimesCloserAndMovesAsItIsSolved",
    "theIdealGasStaysInItsBoxAndFollowsTheGasLaw",
    "thePlanetsKeepTheirBarycenterStillAndFollowKepler",
    "theTwoSlitsGiveStripesAndLoseNothing",
)
EXAMPLE_SCRIPTS = ("tools/docs_check.py", "tools/test_benchmark.py")

# The options of tests.exe (tests/test.cpp; a test compares them), alone or with a number after.
PLAIN_OPTIONS = {"--times", "--no-bar"}
NUMBER_OPTIONS = {"--timeout", "--at-once"}

MAIN_BRANCH = "main"
GIT_SECONDS = 30


# What git prints, or None when it fails.
def git_output(root, *arguments):
    try:
        done = subprocess.run(["git", *arguments], cwd=root, capture_output=True, encoding="utf-8", errors="replace",
                              timeout=GIT_SECONDS)
    except (OSError, subprocess.TimeoutExpired):
        return None
    return done.stdout if done.returncode == 0 else None


# Every file the branch changed since it left main, committed or not, sorted; empty when that can't be told. A renamed
# file counts under both names, as code renamed to a doc is code removed.
def changed_files(root):
    branch = git_output(root, "branch", "--show-current")
    start = git_output(root, "merge-base", "HEAD", MAIN_BRANCH)
    # On main there is nothing to compare with; on no branch at all, nothing is certain.
    if branch is None or start is None or branch.strip() in ("", MAIN_BRANCH):
        return []
    changed = git_output(root, "diff", "--name-only", "--no-renames", "-z", start.strip())
    new = git_output(root, "ls-files", "--others", "--exclude-standard", "-z")
    if changed is None or new is None:
        return []
    return sorted({path for path in (changed + new).split("\0") if path})


def is_doc(path):
    return path.endswith(".md") and not path.startswith(TESTED_DOCS)


def only_docs(paths):
    return bool(paths) and all(is_doc(path) for path in paths)


# At least one example, and nothing else but docs.
def only_examples(paths):
    others = [path for path in paths if not is_doc(path)]
    return bool(others) and all(path.startswith(EXAMPLES) for path in others)


# The words in the arguments for tests.exe that pick tests, whatever changed. Its options only say how to run them: the
# laptop's runs always give a --timeout (the user's choices, Dec 21 and 25 2026). What tests.exe would refuse, as a
# misspelt option, stays in, so that it is run and says so.
def named_tests(arguments):
    names = []
    words = arguments.split()
    while words:
        word = words.pop(0)
        if word in NUMBER_OPTIONS and words and words[0].isdecimal():
            words.pop(0)
        elif word not in PLAIN_OPTIONS:
            names.append(word)
    return names


# On main, nothing changed, nothing new to push: a run tests what GitHub already holds, mostly a run sent beside a
# commit that was refused (the user's choice, Dec 17 2026, a mistake at 6). False whenever it can't be told.
def nothing_new(root):
    branch = git_output(root, "branch", "--show-current")
    status = git_output(root, "status", "--porcelain")
    here = git_output(root, "rev-parse", "HEAD")
    pushed = git_output(root, "rev-parse", f"origin/{MAIN_BRANCH}")
    if None in (branch, status, here, pushed):
        return False
    return branch.strip() == MAIN_BRANCH and status == "" and here == pushed
