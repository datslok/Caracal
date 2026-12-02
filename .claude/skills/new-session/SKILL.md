---
name: new-session
description: Use when the user says "new session" (or "first a new session", "new session time"), or ends a session ("going to bed", "next time"). Makes it safe to clear the conversation.
---

# New session

The user is about to clear the conversation and start fresh. Make that safe, unasked:

1. **Git:** commit everything (branch, merge only what the user approved, as CLAUDE.md rule 6), push every branch (unmerged ones with `-u`), then check `git status` and that each branch matches GitHub (`git ls-remote origin`).
2. **Running copies:** nothing Claude started is left running (compilers, the REPL, test runs).
3. **Docs:** every decision made this session is in its `docs/design/` topic file; `ROADMAP.md` ticks what finished; anything marked *(from memory)* is listed in `docs/research/TO_CHECK.md`.
4. **START HERE memory:** update Claude's progress memory note: what's done, the current branch, what's next, any open question or offer the user hasn't answered. Only what the repo can't hold.
5. **Reply** as a short bulleted checklist: Git, running copies, docs, memory, and what the next session starts with ("say X and I'll pick up").

Commits are authored by the user only, never with AI attribution.
