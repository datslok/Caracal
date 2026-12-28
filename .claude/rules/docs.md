---
paths:
  - "**/*.md"
  - "docs/**"
---

# Where new information goes

Pick the narrowest home. One home per fact; elsewhere, link to it.

| Kind | Home | Read by Claude |
|---|---|---|
| A language decision: what, an example, why, the date | its topic file `docs/design/<topic>.md`, listed in `docs/DESIGN.md` with what's still open | When looked up |
| A step ahead: one short line, its branch, the doc with its plan | `ROADMAP.md` | When looked up |
| A finished step | its phase's file in `docs/roadmap/`, moved there by `python -I tools/roadmap.py`, never by hand; a new file gets its row in `docs/INDEX.md` | When looked up |
| A bug or gap found and not fixed | told to the user, then a line in phase 6, "Bugs", of `ROADMAP.md` (what is fixed at once: `CLAUDE.md`, rule 6) | When looked up |
| Research and sources | `docs/research/<TOPIC>.md`, listed in `docs/INDEX.md` | When looked up |
| How the compiler and its tools work now | `docs/architecture/<system>.md`, its `Covers:` line naming its folders | When looked up |
| Why, what was tried and measured (at most 10 bullets a branch) | `docs/BUILDLOG.md` | When looked up |
| A lesson for people learning Caracal: one feature, small examples that are tests | `docs/learn/<lesson>.md`, written in the phase that builds the feature | When looked up |
| A mistake in Claude's work that got past the step, and how often | `docs/MISTAKES.md`, its count raised when it happens again; once something automatic stops it, `docs/MISTAKES_FIXED.md`, uncounted | When looked up |
| What Caracal is, how to build and run it | `README.md` (the only README, at the root) | When looked up |
| A rule for almost every task | root `CLAUDE.md` | Every session, in full |
| A rule across folders | `.claude/rules/<name>.md` with `paths:` | Only when matching files are touched |
| A procedure | `.claude/skills/<name>/SKILL.md` | Only when the skill is invoked |
| A local path or private fact | `CLAUDE.local.md` (git-ignored) | Every session |
| A check a tool can make | a test or a hook, not a rule | Never needs reading: it fails loudly |

- **Written for a reader,** in the user's voice (MathBook's style guide, "Voice"; path in `CLAUDE.local.md`): short paragraphs of one idea, headings, bullets with a bold lead-in, tables where data is tabular. In files Claude reads as rules, no paragraph past four sentences.
- **Decisions carry who and when:** "the user's choice, Dec 1 2026"; standing rules in bold ("**Rule (the user's): …**"). Facts from memory are marked *(from memory)* until the research checks them.
- **Rule (the user's, Dec 23 2026): a claim about what Caracal does is checked first,** the program run or the code deciding it read; "every" and "all" need every case looked at, not one. A number that explains a time is counted in the very program timed (the user's choice, Dec 28 2026).
- Dense: no history outside `BUILDLOG.md`, `docs/roadmap/` and the dates on decisions. When something changes, rewrite its section; do not append.
- **Budgets** (checked by `tools/docs_check.py`): root `CLAUDE.md` 8 KB; each rule, skill and cheat sheet 4 KB; `README.md` 20 KB; `DESIGN.md`, each design topic, research and architecture file 20 KB; a `ROADMAP.md` step 120 characters of prose. Long logs split into 30 KB parts listed by their index.
- **Compact, never lose meaning:** every fact, number, reason and source survives, moved to its home when over budget; if trimming would lose meaning, split the file instead (`compact-docs` skill). Tell the user what was dropped and why.
- **A decision that changes how Caracal differs from Python** also updates its row in its topic's sheet in `.claude/cheatsheets/`, the agents' cheat sheet; `.claude/rules/caracal.md` indexes them (the user's choice, Dec 12 2026, when one sheet filled its 8 KB).
- No personal information anywhere in the repo (CLAUDE.md, hard rule 7).
