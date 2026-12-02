---
name: docs-review
description: Use at the end of a roadmap phase, after a large feature, or when the user asks to review the docs.
---

# Docs review

Homes and budgets: `.claude/rules/docs.md`. Shrinking: `compact-docs` skill.

1. **Placement:** read every `CLAUDE.md`, `.claude/rules/*`, skill and `docs/INDEX.md`. Move each item to its narrowest home; merge duplicates into one with links to it.
2. **Truth:** check each rule and named file or function against the repo; fix or delete what is stale (deletions listed for the user first). Every decision in `docs/design/` still matches what the user last chose; anything marked *(from memory)* is either checked in the research or listed in `docs/research/TO_CHECK.md`.
3. **Roadmap:** in the finished phase, keep every step's line with its checkbox and branch names, and cut the detail under it (its substeps); add "(done, dates)" to the phase's heading and a ✔ to its milestone; mark the current phase in the status line and its heading (`← current`).
4. **Architecture:** each file describes the code as it is now; history and measurements belong in `docs/BUILDLOG.md`.
   - **Compile time:** run `build/release/compile_speed.exe` on a fresh release build; its table goes in the build log under this review's branch, compared with the last phase's.
5. **Lessons:** each sentence in `docs/learn/` still holds for the language as it now is; the tests check the examples, not the prose (a lesson saying something "can't" be done goes stale silently).
6. **`README.md`:** what Caracal is, its status and how to build and run it, current and within budget.
7. **Memory:** project rules out of Claude's memory (they live in `CLAUDE.md`, rules or skills); duplicates merged; stale entries deleted.
8. `python -I tools/docs_check.py` passes and `--report`'s warnings are read; everything moved or cut is explained to the user.
