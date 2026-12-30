---
name: plan-change
description: Use every time the plan changes or a new feature is planned - before a roadmap step is started, moved, added or dropped, before a decided rule, file layout, tool or workflow changes, and whenever the user complains about or suggests one ("I don't like how...", "shouldn't it be..."). Thinks it through on paper; nothing is built until the user agrees.
---

# Plan a change or a feature

The user's rule, Dec 12 2026, from their Witcher4Lore skill of the same name. A complaint or an idea is a planning question, never an instruction to edit.

Answer each step in writing before the next. **Nothing but research notes (`docs/research/`) is edited until step 7.**

1. **Restate the ask** in the user's words: what they want or what bothers them, and why. For a roadmap step: what it gives someone writing Caracal, with a short example. If it could mean two things, ask which; don't pick one.
2. **Look it up, don't remember it:** grep `docs/design/`, `docs/DESIGN.md` ("Still open"), `ROADMAP.md`, `docs/roadmap/`, `CLAUDE.md`, `.claude/rules/` and `docs/research/` for every term it touches (a keyword, a type, "copy", "freed"). Note each decision found, with its date and its "Why".
3. **Contradictions:** does it break a decision found, or take away the reason behind another rule? Say which, and what follows. A roadmap step also: does it need something a later step builds, or settle something an earlier one depends on?
4. **Everything it touches:** source folders, tests and message files, design and architecture docs, lessons, cheat sheets, examples, tools, hooks, skills. Grep for them; don't list from memory.
5. **What is missing:** research not yet done (CLAUDE.md rule 2) is done now, with sources. A decision still open is the user's (rule 1).
6. **Present it, then stop:**
   - the restated ask, the contradictions, the plan as bullets (never numbers), what its cost grows with (rule 8), what is left out and why, the smallest first step;
   - a real choice as lettered options with examples, pros, cons and a recommendation, one decision at a time, the first under "Decision needed:";
   - **each option's one pro the others lack is written down first;** an option with none is left out in a line, and with one option left it is no choice: show the design and ask for the go (the user's choice, Dec 17 2026, after three such options offered; a Stop hook makes this skill load before any "Decision needed:");
   - **an option that breaks a decided rule is left out,** or shown openly as a change to that rule (the user's go, Dec 29 2026, after a `const`'s `check` told "while running");
   - **each option's example is run through the compiler first,** the way round it offers too; what isn't built is marked "not built yet" and run with a stand-in (the user's choice, Dec 16 2026, after three claims never run);
   - **an example marked "not built yet" is worked through by hand,** by its own option's rule, one argument or line at a time, the result written beside it (the user's choice, Dec 27 2026, after `draw(size = 5, x = 1, 10)`, an error under its own rule);
   - **the reason an option is left out is checked like an example,** the program run or the source looked up, and so is what a term from maths or another language means (the user's choice, Dec 24 2026, after `t.copy()` and the product order);
   - **a claim about all the options, "in all three", is run for each of them** (the user's choice, Dec 27 2026, after "different lengths stop the program in all three", which one didn't);
   - the last line asks for the go.
7. **Once the user agrees:** record each decision in its topic file with the date, what they chose and nothing added; put the steps on `ROADMAP.md`; build only what they said go to, on its own branch, tests first (`add-test`).

**If the plan turns out wrong while building** (a step missing, an option worse than thought), stop and come back to step 3 with what was found.
