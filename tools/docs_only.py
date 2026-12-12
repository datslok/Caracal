"""Tells tools/visible_tests.ps1 whether a branch changed only docs, so the docs check is enough (the user's choice,
Dec 12 2026; docs/architecture/testing.md): python -I tools/docs_only.py, exit code 0 when it did.

Anything unclear counts as needing the whole suite.
"""

import subprocess
import sys
from pathlib import Path

# The docs the C++ tests read and the compiler holds: a change there needs the whole suite.
TESTED_DOCS = "docs/learn/"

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


def only_docs(paths):
    return bool(paths) and all(path.endswith(".md") and not path.startswith(TESTED_DOCS) for path in paths)


if __name__ == "__main__":
    sys.exit(0 if only_docs(changed_files(Path.cwd())) else 1)
