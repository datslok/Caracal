---
name: new-session
description: Use when the user says "new session" (or "first a new session", "new session time"), or ends a session ("going to bed", "next time"). Makes it safe to clear the conversation.
---

# New session

The user is about to clear the conversation and start fresh. Make that safe, unasked:

1. **Git:** commit everything on its feature branch, never on `main` (CLAUDE.md rule 6). Finished work is merged with the `merge-branch` skill, roadmap item or not. Push every branch (unmerged ones with `-u`), then check `git status` and that each branch matches GitHub (`git ls-remote origin`).
2. **Running copies:** nothing Claude started is left running (rule 11): no `caracal.exe` or a program it built, no `tests.exe`, background build, plant script or suite run (`Get-Process caracal,tests,ninja -ErrorAction SilentlyContinue`).
3. **Only the newest build stays** (the user's choice, Dec 29 2026: anything else can be made again from git). In `build/kept/`, delete every compiled program (`.exe`) and every copy of the project.
    - **Stays:** `build/release`, `build/third_party`, and the small scripts, sources and notes in `build/kept/`, which git doesn't have and some docs point to.
    - **Checked first:** a project copy has no file that git lacks, and a trial compiler has the script or edit that made it saved beside it.
4. **Docs:** every decision made this session is in its `docs/design/` topic file with its date; every finished branch has its `docs/BUILDLOG.md` entry; `ROADMAP.md` lists what was planned, what finished ticked and moved (`python -I tools/roadmap.py`); anything marked *(from memory)* is listed in `docs/research/TO_CHECK.md`; `python -I tools/docs_check.py` passes.
5. **START HERE memory:** rewrite Claude's progress memory note, not append to it: what's done, the current branch, what's next, any open question or offer the user hasn't answered. Only what the repo can't hold.
6. **Reply** as a short bulleted checklist: Git, running copies, what was deleted, docs, memory, and what the next session starts with ("say X and I'll pick up").
    - **The last line, always, says they can type "/clear" now** (the user's rule, Dec 16 2026): VS Code then offers it, and they just press Tab. Nothing comes after it.

Commits are authored by the user only, never with AI attribution.
