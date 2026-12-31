# A merge needs a recorded pass

Covers: `tools/recorded_pass.py`, `tools/test_recorded_pass.py`, `tools/githooks/`

Nothing reaches `main` unless the whole suite passed on exactly those files (the user's choice, Dec 25 2026; [how others do it](../research/RECORDED_PASS.md)). Before, a hook only waited for a run to end, so a merge went through after a run that failed, was stopped halfway, came before the last change, or never was; finished work merges without the user looking, so it rested on Claude remembering.

## How it works

- **The suite records** (`record_pass` in `tools/suite.py`): after a whole pass, the tree, git's name for all of a commit's files, goes in `build/passed-trees.txt`, the last 20 (`MOST_KEPT`). A tree, not a commit, as a merge is a new commit with its branch's files.
- **What counts as a whole pass:** every part passed, the random programs too unless nothing that frees memory changed; on a docs-only branch, the docs check alone; where only examples and docs changed, [what reads them](testing.md#everything-at-once-in-a-window). A run naming tests doesn't count.
- **Everything committed, nothing changed during the run,** or nothing is recorded, as it may have tested some old files and some new. The suite says which, just above its last line.
- **`commit-msg` asks at a merge into `main`:** git has the merged files staged by then, so it sees what `main` would hold, before it does.
- **`pre-push` asks for `main`'s newest commit,** as a fast-forward makes no commit for the first to see. Other branches, and deleting one, pass.
- **When `main` moved,** its files and the branch's were never tested together. `main` is brought into the branch, tested there, then merged, so `main` never holds untested files (the user's go, Dec 25 2026).

A refused merge is begun but not committed: `git merge --abort` puts everything back.

## Going without

Once the user has agreed to that very merge, a line of its own in the merge's message says why, so the history keeps it:

```
Merge one-run-at-a-time: a hook refuses a second build

No suite agreed: no C++ changed, and the build wasn't safe to run
```

`git commit --no-verify` and its like skip git's hooks; Claude's are blocked ([hooks](hooks.md), "Git's hooks skipped").

## Limits

- **The user's own merges are checked too,** as git's hooks don't know who types.
- **The record is this machine's,** and goes with `build/`; the suite then runs again.
- **A pass is of the files,** not of the tools around them: a new compiler or Python asks for no new run.

## Cost

A merge asks git a few questions of about 0.05 s each (laptop, Dec 25 2026), however big the repo's history; every commit starts Python once more. Nothing when idle.
