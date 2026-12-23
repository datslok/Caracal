# Build log: phase 4, ownership and structs, part 13

Part of the [build log](../BUILDLOG.md): when each roadmap item was built, why, what was measured, and what was tried and dropped. Phase 4's entries from `numbers-given-back` to `names-keep-their-value`, Dec 21 2026.

### `numbers-given-back` (Dec 21 2026)

- `cell(u, 1) = 99`: a call the line changes calls a second copy of the function, giving back where the number lies; one that only reads is compiled as before.
- Left out: giving back the place always, as each read would then pay for it; and turning the call into the second copy at the change, as what stood between on the line, `cell(u, 1) = grow(u)`, could have moved the list by then.
- `checksLists` was only on where a struct with checks holds a list; a number may lie in one that holds none, so a second copy turns it on where any struct has checks.
- Found by trying lines by hand: a mistake in a function with every type written was told twice, by both copies; a body that failed now gets no second copy.
- Seen, not fixed, for structs too: two functions calling each other, `one` and `two`, are refused as "may give back a new one".
- Planted bugs caught: 6 of 6, one only after a test was added: a function giving its own number to itself, a `return` further down giving that back.

### `docs-only-with-timeout` (Dec 21 2026)

- Found by the user: a branch that changed one line of a skill was rebuilding everything. The docs-only shortcut stood aside for any `-Arguments`, and the laptop's runs always give `--timeout 30`.
- `docs_only.py` now reads the arguments, where it can be tested, rather than the script; anything but a well-formed `--timeout` still asks for tests.

### `rows-that-grow` (Dec 21 2026)

- `row(grid, 1).append(5)` and `row(grid, 1) = [7, 8]`: the second copy that gives back where a number lies does it for a whole list, called only where its size may change.
- Left out: the second copy for `row(grid, 1)[0] = 99` too, one way for both, as the three numbers are enough there and it would compile more.
- Found by trying lines by hand: `same(xs).append(1)` in a function grew `xs` without the function being noted as growing it, so a window given for `xs` would have been grown; and `either(u, u[0 .. 1], first).append(5)`, a whole list or a window by its argument alone, stopped the compiler.
- Seen, not fixed, older than this step: in a function with a `[T]`, what another `[T]` function gives back can't change, `at(g, 0)[0] = x`, "only a variable, or a part of one, can be changed"; with no types written it works.
- The random programs change rows through `rowIn`, a function calling itself: 1000 print what Python prints.

### `research-roadmap-shape` (Dec 21 2026)

- The user asked whether to refactor the roadmap, then for research first: 756 of its 860 steps are finished, and bury the open ones ([ROADMAP_SHAPE.md](../research/ROADMAP_SHAPE.md)). Nothing decided yet.

### `roadmap-script` (Dec 21 2026)

- The user chose a roadmap of open steps only, finished ones in a file per phase. `tools/roadmap.py` moves them word for word, each under the path of the steps it belonged to, and writes "Now" ([how](../architecture/roadmap.md)).
- Tried on a copy: 959 lines became 214, phase 4's finished steps three files. The real steps aren't moved yet.
- Planted bugs caught: 6 of 6.

### `move-finished-steps` (Dec 21 2026)

- The finished steps moved out of `ROADMAP.md` by the script, 98 KB to 15; phases 0 to 3 are one table there, their steps in `docs/roadmap/`.
- The docs check reads the moved files too: 30 KB at most, and each mistake fix named by its row; it had read ticked lines in `ROADMAP.md` alone, so moving them would have silenced it.
- "Questions on lists of lists" ticked: all its parts were done, and no doc names one left.
- Planted bugs caught: 3 of 3.

### `roadmap-merge-check` (Dec 21 2026)

- A merge into `main` is refused while the merged branch's roadmap holds finished steps or an old "Now" ([hooks.md](../architecture/hooks.md)). At the merge, not at each commit: a step being built keeps its ticks beside its open parts.
- Tried on this branch before its own steps were moved: refused, naming the first.
- Planted bugs caught: 5 of 5.

### `found-not-planned` (Dec 21 2026)

- Every bug and gap told but on no step, about twenty, run again as small programs and sorted with the user: seven onto steps, two waiting at the roadmap's end, the rest fixed since or as meant.
- `at(g, 0) = x` in a function with a `[T]` is refused only when `at` gives back a bare `T`: with `g: List[List[T]]`, from the top level, or with no types on the caller it works.
- Dropped, as meant: `sqrt(d)` asking for the `scale` its method takes; an empty window beside a change; an `if`-picked list read, then changed on its line; a window grown in a function nothing calls.

### `roadmap-part-1` (Dec 21 2026)

- `docs/roadmap/phase-4.md` is `phase-4-part-1.md`, as the build log's parts are named: the user couldn't tell the files' order, the first being listed last with no part in its name.

### `phases-from-part-1` (Dec 21 2026)

- The user chose that `tools/roadmap.py` starts every later phase at `phase-5-part-1.md`, over renaming a file once its phase splits ([why](../research/ROADMAP_SHAPE.md)).
- Planted bugs caught: 2 of 2.

### `reading-through-names` (Dec 21 2026)

- Outside testers found that a plain name for an element gives the old value when it is small and the new one when it holds a list. Every program of theirs run again on the real build: the same answers ([note](../research/READING_THROUGH_NAMES.md)). Nothing decided.
- The user put it first on the roadmap, before `down(fleet, n - 1).fuel = 1`, as it may change rules that more is being built on (`plan-names-first`).

### `names-keep-their-value` (Dec 21 2026)

- **Decided by the user:** a plain name for an element keeps its value, over leaving it as it was. Zig had the same trap and removed it in 0.16, which weighed most ([research](../research/READING_THROUGH_NAMES.md)).
- The user refined their rule of Dec 14 on what an error is for: "we shouldn't try to babysit programmers, but we should make it easy to not make mistakes" ([errors](../design/errors.md)). Two `mut` names for one ship stay allowed.
- `look ships[0]`, a word for a live name that only reads, was dropped the same day: the user reads `mut` as "I can change this", not "I will".
- **`.copy()` on every value.** The first try passed a small value's read on as the copy; the checker then took `ships[0].copy()` for the element itself, and `s := mut ships[0].copy()` changed `ships`. Found by trying odd programs, not by the first tests; it is now an instruction of its own, with tests for both.
- Planted bugs caught: 3 of 3.
