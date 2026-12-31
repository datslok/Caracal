---
name: merge-branch
description: Use when a feature branch is finished and is to be merged into main (any finished work), to merge, test, push and delete it the same way each time.
---

# Merge a branch

CLAUDE.md rule 6 in short: one branch a feature, merged into `main` with `--no-ff`, pushed, then deleted. Commits are the user's only.

1. **No need to ask** (the user's rule, Dec 4 2026; widened Dec 6 to all work): finished work, a roadmap item or not (docs, a session's end), is merged as soon as it is finished, every step below without asking.
2. **Finished means:** the whole suite (`powershell -File tools/visible_tests.ps1`, which runs the docs check alone when only docs changed, and only what reads the examples when only they did) passed after its last change, every file committed, its `ROADMAP.md` line ticked and moved (`python -I tools/roadmap.py`), and its `docs/BUILDLOG.md` entry in.
    - **A language rule built or changed has had its blind reader** (`blind-reader` skill; the user's go, Dec 27 2026).
    - **`README.md` still true:** a branch that changes what works today updates its "Where things stand" (and "What makes it different") in the same branch (the user's choice, Dec 13 2026, after it called built lists "next").
    - **No older doc says the old thing** (the user's choice, Dec 22 2026, at the third): a branch that changes what a program does greps `docs/design/`, `docs/learn/`, `.claude/cheatsheets/` and `README.md` for the old behaviour, in the words a doc would use ("shows in", "may still", "can't") and by the forms it touches; each example or claim found is run, then rewritten if wrong.
    - **The suite is the last thing run** (the user's choice, Dec 21 2026): planted bugs caught, docs written and everything committed first, as a missed bug means a new test, and so another run.
3. **If `main` moved** since the branch left it (`git merge-base --is-ancestor main <branch>` fails): on the branch, `git merge main`, then the whole suite; a failure is fixed there.
4. **Merge:** `git checkout main` as its own call (the Bash hook reads the branch before the line runs, so it would judge the merge as on the feature branch), then `git merge --no-ff <branch> -m "Merge <branch>: <what it brings, one line>"`.
    - **Git's hooks refuse files the suite hasn't passed on** (the user's choice, Dec 25 2026; `docs/architecture/recorded-pass.md`): `git merge --abort`, then see why. Without a pass only once the user has agreed to that very merge.
5. **Push:** `git push origin main`.
6. **Delete locally:** `git branch -d <branch>`. It refuses when GitHub's copy of the branch is behind the local one; check `git branch --contains <branch>` lists `main`, then `git branch -D <branch>`.
7. **Delete on GitHub** only if it was pushed there (`git ls-remote --heads origin <branch>` prints it): `git push origin --delete <branch>`.
8. **Check:** `git status -sb` shows `main` level with GitHub's, nothing ahead, and `git ls-remote --heads origin` lists no merged branch.
9. **Reply** as a full report the user can scan, bold-led sections of short bullets:
   - first, before anything else, each question for the user (a mistake's count at 3 or more, an offer needing a yes), headed "Decision needed:", with options and a recommendation; never under **Left for later**;
   - one opening line: merged, pushed, deleted; whether `main` had moved;
   - **What it does** (plain words), **Surprises** (findings that changed the plan), **Tests** (counts, planted bugs caught);
   - **Left for later** (gaps noted, nothing to answer), **Next** on `ROADMAP.md`, and what happens before building it (research, a decision of the user's).
