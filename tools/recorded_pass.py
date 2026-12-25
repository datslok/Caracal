"""Keeps which files the whole suite passed on, and refuses a merge into main or a push of it without such a pass
(docs/architecture/recorded-pass.md; the user's choice, Dec 25 2026).

tools/suite.py records; git's hooks in tools/githooks/ ask, from the repo root:
    python -I tools/recorded_pass.py merge <message file>    commit-msg
    python -I tools/recorded_pass.py push                    pre-push, which gives what is pushed on stdin
"""

import re
import sys
from pathlib import Path

# python -I leaves the script's folder off the path.
sys.path.insert(0, str(Path(__file__).resolve().parent))
import docs_only  # noqa: E402

# A line per pass, the newest last: the tree, git's name for all of a commit's files. A merge has its branch's tree
# while main hasn't moved, so the branch's pass counts for it.
PASSES = Path("build", "passed-trees.txt")
MOST_KEPT = 20

# Starts a line of the merge's message, the reason after it, once the user has agreed to that very merge.
AGREED = "No suite agreed:"
AGREED_LINE = re.compile(rf"^{AGREED}[ \t]*\S", re.MULTILINE)

MAIN_REF = f"refs/heads/{docs_only.MAIN_BRANCH}"


def passed_trees(root):
    try:
        return (root / PASSES).read_text(encoding="utf-8").split()
    except OSError:
        return []


def record(root, tree):
    trees = [passed for passed in passed_trees(root) if passed != tree] + [tree]
    (root / PASSES).parent.mkdir(parents=True, exist_ok=True)
    (root / PASSES).write_text("\n".join(trees[-MOST_KEPT:]) + "\n", encoding="utf-8", newline="\n")


# The tree of the files as they are, or None when some aren't committed or git can't tell.
def clean_tree(root):
    if docs_only.git_output(root, "status", "--porcelain") != "":
        return None
    tree = docs_only.git_output(root, "rev-parse", "HEAD^{tree}")
    return tree.strip() if tree else None


# Whether files may reach main: they passed, or the user agreed in the message.
def may_reach_main(root, tree, message):
    return AGREED_LINE.search(message) is not None or (tree is not None and tree.strip() in passed_trees(root))


# Why a merge must not be committed, or None. Its files are staged already; other commits aren't asked about.
def merge_problem(root, message):
    branch = docs_only.git_output(root, "branch", "--show-current") or ""
    merging = docs_only.git_output(root, "rev-parse", "-q", "--verify", "MERGE_HEAD") is not None
    if branch.strip() != docs_only.MAIN_BRANCH or not merging:
        return None
    if may_reach_main(root, docs_only.git_output(root, "write-tree"), message):
        return None
    return ("the whole suite hasn't passed on these files. Undo with `git merge --abort`; on the branch, bring main "
            "in if it moved, commit, run the suite, merge again. If the user agreed to go without, a line in the "
            f"merge's message: `{AGREED} why`.")


# Why a push must not go, or None. `lines`, git's: local name, local commit, name on GitHub, commit there. A deletion's
# local commit is all zeros.
def push_problem(root, lines):
    for line in lines:
        _, commit, remote_name, _ = line.split()
        if remote_name != MAIN_REF or not commit.strip("0"):
            continue
        tree = docs_only.git_output(root, "rev-parse", commit + "^{tree}")
        message = docs_only.git_output(root, "log", "-1", "--format=%B", commit) or ""
        if not may_reach_main(root, tree, message):
            return "the whole suite hasn't passed on these files, so main isn't pushed. Run it on them first."
    return None


def main():
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    root = Path.cwd()
    if sys.argv[1] == "merge":
        problem = merge_problem(root, Path(sys.argv[2]).read_text(encoding="utf-8", errors="replace"))
    else:
        problem = push_problem(root, sys.stdin.read().splitlines())
    if problem is not None:
        print(f"Refused: {problem}")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
