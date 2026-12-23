# Build log

When each roadmap item was built, why, what was measured, and what was tried and dropped, grouped by phase. At most 10 bullets a branch; when this file passes 30 KB, a finished phase, or a phase's oldest entries, move to a part of their own, listed here.

| Part | Phase |
|---|---|
| [buildlog/phase-1.md](buildlog/phase-1.md) | 1, tooling |
| [buildlog/phase-2.md](buildlog/phase-2.md) | 2, the first program |
| [buildlog/phase-3-part-1.md](buildlog/phase-3-part-1.md) | 3, numbers and functions: its Dec 3 entries |
| [buildlog/phase-3-part-2.md](buildlog/phase-3-part-2.md) | 3, numbers and functions: its Dec 4 entries |
| [buildlog/phase-3-part-3.md](buildlog/phase-3-part-3.md) | 3, numbers and functions: its Dec 5 entries |
| [buildlog/phase-3-part-4.md](buildlog/phase-3-part-4.md) | 3, numbers and functions: its Dec 6 to 8 entries |
| [buildlog/phase-4-part-1.md](buildlog/phase-4-part-1.md) | 4, ownership and structs: `readme-rewrite` to `large-structs`, Dec 8 |
| [buildlog/phase-4-part-2.md](buildlog/phase-4-part-2.md) | 4, ownership and structs: `decide-interfaces` to `asked-in-unnamed`, Dec 8 |
| [buildlog/phase-4-part-3.md](buildlog/phase-4-part-3.md) | 4, ownership and structs: `decide-struct-blank` to `tests-after-failed-build`, Dec 9 |
| [buildlog/phase-4-part-4.md](buildlog/phase-4-part-4.md) | 4, ownership and structs: `error-receipts` to `close-structs`, Dec 9 to 11 |
| [buildlog/phase-4-part-5.md](buildlog/phase-4-part-5.md) | 4, ownership and structs: `research-lists` to `plant-words`, Dec 11 to 12 |
| [buildlog/phase-4-part-6.md](buildlog/phase-4-part-6.md) | 4, ownership and structs: `print-list` to `list-moves`, Dec 12 |
| [buildlog/phase-4-part-7.md](buildlog/phase-4-part-7.md) | 4, ownership and structs: `list-replace` to `looks-on-one-line`, Dec 13 |
| [buildlog/phase-4-part-8.md](buildlog/phase-4-part-8.md) | 4, ownership and structs: `plan-plotting` to `random-returned-looks`, Dec 14 |
| [buildlog/phase-4-part-9.md](buildlog/phase-4-part-9.md) | 4, ownership and structs: `written-looks` to `interface-answers-exact`, Dec 15 |
| [buildlog/phase-4-part-10.md](buildlog/phase-4-part-10.md) | 4, ownership and structs: `nothing-on-first-lines` to `mistake-fix-names`, Dec 16 to 17 |
| [buildlog/phase-4-part-11.md](buildlog/phase-4-part-11.md) | 4, ownership and structs: `windows-to-functions` to `function-value-overlap`, Dec 17 to 18 |
| [buildlog/phase-4-part-12.md](buildlog/phase-4-part-12.md) | 4, ownership and structs: `build-speed` to `readme-lld`, Dec 19 to 20 |

---

## Phase 4: Ownership and structs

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

- The user asked whether to refactor the roadmap, then for research first: 756 of its 860 steps are finished, and bury the open ones ([ROADMAP_SHAPE.md](research/ROADMAP_SHAPE.md)). Nothing decided yet.

### `roadmap-script` (Dec 21 2026)

- The user chose a roadmap of open steps only, finished ones in a file per phase. `tools/roadmap.py` moves them word for word, each under the path of the steps it belonged to, and writes "Now" ([how](architecture/roadmap.md)).
- Tried on a copy: 959 lines became 214, phase 4's finished steps three files. The real steps aren't moved yet.
- Planted bugs caught: 6 of 6.

### `move-finished-steps` (Dec 21 2026)

- The finished steps moved out of `ROADMAP.md` by the script, 98 KB to 15; phases 0 to 3 are one table there, their steps in `docs/roadmap/`.
- The docs check reads the moved files too: 30 KB at most, and each mistake fix named by its row; it had read ticked lines in `ROADMAP.md` alone, so moving them would have silenced it.
- "Questions on lists of lists" ticked: all its parts were done, and no doc names one left.
- Planted bugs caught: 3 of 3.

### `roadmap-merge-check` (Dec 21 2026)

- A merge into `main` is refused while the merged branch's roadmap holds finished steps or an old "Now" ([hooks.md](architecture/hooks.md)). At the merge, not at each commit: a step being built keeps its ticks beside its open parts.
- Tried on this branch before its own steps were moved: refused, naming the first.
- Planted bugs caught: 5 of 5.

### `found-not-planned` (Dec 21 2026)

- Every bug and gap told but on no step, about twenty, run again as small programs and sorted with the user: seven onto steps, two waiting at the roadmap's end, the rest fixed since or as meant.
- `at(g, 0) = x` in a function with a `[T]` is refused only when `at` gives back a bare `T`: with `g: List[List[T]]`, from the top level, or with no types on the caller it works.
- Dropped, as meant: `sqrt(d)` asking for the `scale` its method takes; an empty window beside a change; an `if`-picked list read, then changed on its line; a window grown in a function nothing calls.

### `roadmap-part-1` (Dec 21 2026)

- `docs/roadmap/phase-4.md` is `phase-4-part-1.md`, as the build log's parts are named: the user couldn't tell the files' order, the first being listed last with no part in its name.

### `phases-from-part-1` (Dec 21 2026)

- The user chose that `tools/roadmap.py` starts every later phase at `phase-5-part-1.md`, over renaming a file once its phase splits ([why](research/ROADMAP_SHAPE.md)).
- Planted bugs caught: 2 of 2.

### `reading-through-names` (Dec 21 2026)

- Outside testers found that a plain name for an element gives the old value when it is small and the new one when it holds a list. Every program of theirs run again on the real build: the same answers ([note](research/READING_THROUGH_NAMES.md)). Nothing decided.
- The user put it first on the roadmap, before `down(fleet, n - 1).fuel = 1`, as it may change rules that more is being built on (`plan-names-first`).

### `names-keep-their-value` (Dec 21 2026)

- **Decided by the user:** a plain name for an element keeps its value, over leaving it as it was. Zig had the same trap and removed it in 0.16, which weighed most ([research](research/READING_THROUGH_NAMES.md)).
- The user refined their rule of Dec 14 on what an error is for: "we shouldn't try to babysit programmers, but we should make it easy to not make mistakes" ([errors](design/errors.md)). Two `mut` names for one ship stay allowed.
- `look ships[0]`, a word for a live name that only reads, was dropped the same day: the user reads `mut` as "I can change this", not "I will".
- **`.copy()` on every value.** The first try passed a small value's read on as the copy; the checker then took `ships[0].copy()` for the element itself, and `s := mut ships[0].copy()` changed `ships`. Found by trying odd programs, not by the first tests; it is now an instruction of its own, with tests for both.
- Planted bugs caught: 3 of 3.

### `measure-same-element` (Dec 22 2026)

- `ships[i]` beside `ships[j]`: a check written by hand cost nothing measurable in a particle box ([numbers](research/READING_THROUGH_NAMES.md)), so the user chose the check while running over refusing the line ([plain names](design/plain-names.md)).
- The first single run gave differences up to 12%, mostly the checked one faster: noise. 21 runs taking turns brought them to 4% at most.
- The user asked about loops that mean to include `i == j`: each way of saying which value is meant was run, and none needs the check.

### `how-deep-a-change` (Dec 22 2026)

- The user chose that a change counts by part, over any change to the element while it is named ([plain names](design/plain-names.md)). What weighed most: a force loop reads positions and changes velocities, which then needs neither an error nor a check.
- Rust counts the whole: the same program run there is refused ([research](research/READING_THROUGH_NAMES.md)).

### `names-in-loops` (Dec 22 2026)

- A loop's name needs no rule of its own ([plain names](design/plain-names.md)): run for small and big ships, only a change to the round's own ship gave two answers ([research](research/READING_THROUGH_NAMES.md)). Shown to the user as a design, not a choice, and agreed.

### `names-for-windows` (Dec 22 2026)

- The user, who likes numpy's live windows, chose the same rule as for other names once it was clear that only reading needs no extra word: my first wording, "even if you only read it", had said otherwise.
- What showed the difference best was a swap through a saved half, silently wrong in numpy and in Caracal today ([research](research/READING_THROUGH_NAMES.md)). With it every question on plain names is decided; the error and its check are next to build.

### `plan-plain-name-error` (Dec 22 2026)

- The error's plan, from reading the checker ([PLAIN_NAMES_PLAN.md](research/PLAIN_NAMES_PLAN.md)): the walk behind "`row` still looks into `grid`" carries it, fed where a struct's `check` runs after every change. So the every-change test can prove that no way to change is missed.

### `one-run-at-a-time` (Dec 22 2026)

- Two builds at once made the user's laptop unusable, so a hook blocks a second heavy run while one goes ([how](architecture/hooks.md)). Tried live with `cmake -E sleep`, which counts as a build and only waits: the second was refused.
- The file two runs sent together share first let two of eight through: Windows tries a taken lock once a second, so the last one waited longer than the 5 seconds the file holds. The time each asked counts now, not when it got the lock.
- Merged without the whole suite, only the Python tests and the checks: the user's choice for this once, as no C++ had changed and the build wasn't safe to run yet.

### `progress-window` (Dec 22 2026)

- Builds of six and of eight compilers were stopped within 6 seconds by a watcher holding 3 GB free. The user chose four and a line at 1 GB, and that one finished ([build](architecture/build.md)).
- While it ran unseen, the user asked for a window as GameEngine's ([the plan](research/PROGRESS_WINDOW.md)).
- The starter is GameEngine's, less what nothing here uses yet (the times and test lines told to test programs, normal priority). Added: a killed starter takes its command with it, as orphaned compilers would hold the memory the limit is there to save.
- I offered a limit worked out from the memory, one compiler per 3.5 GB; the user saw that most of what is in use is constant, whatever the compilers do, and chose a number set by hand.
- `tests.exe` tells its own share, as Ninja does, rather than its steps by name as GameEngine's: it already keeps each test's time, so the window's starter needn't keep them again.
- The suite is its own starter, not four of them: were they started inside its job, so it can end them, Windows would close the window with it too.
- On the laptop the suite had left the random programs out: any `-Arguments`, its `--timeout 30` too, counted as naming tests. It asks `docs_only.asks_for_tests` now.
- The suite's Python filter knew only `\`, and would have picked MSYS2's Python with a `/` on `PATH`; found because planted bugs run its tests with such a `PATH`.
- The hook refusing runs outside the window also ended a slip: scripts were known by their name's end, so `test_plant.py` counted as `plant.py`. Planted: `--no-window` counted as shown, `nice` taken as enough, a running `test_plant.py` counted as heavy.

### `plain-name-error` (Dec 22 2026)

- Changing what a plain name still looks at is an error ([how](architecture/looks.md)). The test making every change under a plain name found none missed; the draft written before had been right but for `shrinkToFit`, counted as a change.
- I had put changes through what a function gave back in the next step, as which place that is isn't known. They were told at once: the call itself takes the ship as `mut`. Only a window an `if` picked is left.
- Four older tests showed changes through a plain name, `points := ship.points` then `ship.points[0] = 4`, and now say `mut`. The table of every two uses held the old rule too, `change(ship) * 1000 + look(seen)`; only the whole suite found that, as I hadn't run it among the neighbours.

### `same-element-check` (Dec 22 2026)

- `ships[j].fuel = 99` while `a := ships[i]` is read later stops the program if the two are one ship ([how](architecture/looks.md)). It compares positions where calls compare addresses, as a ship in a list of its own lies in another block than the fleet the name looks at.
- Changes were noted after they were made, which was fine for an error; the check has to come first, so every place noting one moved to before it.
- The new tests found a wrong wording, in the error of the step before too: in `ships[i].fuel += lead.fuel` the message said `lead` "is used on line 7", though it is the loop's next round that reads it.
- Timed again ([numbers](research/READING_THROUGH_NAMES.md)): nothing in the plain pair loop, 2 to 4% with a force between pairs read from a list. The first short runs said up to 7% there; longer ones settled it.
- The random programs write positions as variables too now, and 1000 of them print what Python prints.
- Planted bugs caught: 4 of 4.

### `loop-name-check` (Dec 22 2026)

- `ships[0].fuel = 99` inside `for ship in ships do` stops the program in the round `ship` is that ship, if the round reads its fuel later ([how](architecture/looks.md)). Split from what an `if` picked or a function gave back, as only a loop's name has a position: its round's.
- It closed a gap in the first step's error, found by trying it: inside `for ship in mut ships do`, `crew := ship.crew`, then `ship.crew[0] = 5`, still showed the new crew through `crew`. With no position, a loop's element wasn't known to be itself.
- Not timed apart: it is the comparison timed for `ships[i]` and `ships[j]`, with a position the loop has anyway. Planted bugs caught: 3 of 3.

### `picked-name-check` (Dec 22 2026)

- `best := if c then ships[0] else ships[i]` keeps its value: a change to the ship of the side that ran stops the program, by whatever name, one an `if` picked too ([how](architecture/looks.md)). Told while compiling where whichever side ran is changed.
- A field picked with `mut`, `mut w.ball`, has its place in `looks`, not beside an element's holder: the table of every change showed it, as every change through one went untold.
- Two older tests read a plain picked name after changing its row, and got `mut`.
- **It costs more than the check of positions alone** ([numbers](research/READING_THROUGH_NAMES.md)): about 0.35 ns a change in a tight loop, 43 to 61% of one doing nothing else.
- The random programs change a ship beside one an `if` picked; 1000 of them print what Python prints. Planted bugs caught: 6 of 6.

### `given-name-check` (Dec 22 2026)

- `best := longest(a, b)` keeps its value: a change to the one given back stops the program, told by which it was ([how](architecture/looks.md)). With no position to compare, where the two lie is compared; told while compiling where the function always gives the same part.
- Smaller than feared: a change around the list a look lies in is refused already, so nothing is searched while running (24 programs run before the plan).
- A list is compared by its start and its length: a window begins where its list does, and two lists never filled both lie nowhere. Each has a test, the second only after a planted bug was missed.
- 14 older tests read a plain name after changing what it looks at: named after the change now, or with `mut`. The random programs did too; 1000 of them print what Python prints.
- **Cost** ([numbers](research/READING_THROUGH_NAMES.md)): none seen with a force, 0.05 to 0.16 ns a change with almost no maths. The first timing had an `if j != i` that may have let LLVM drop the check.
- Found on the way: a change through a live name a function gave back, silent today; the next step. Planted bugs caught: 6 of 6.

### `sleep-loop-hook` (Dec 22 2026)

- A `sleep` in a loop is refused, after one waited 9 minutes past the end of a build that had already told its own ([hooks.md](architecture/hooks.md)). A hook, not a line in `CLAUDE.md`, which would be read each session and could still be forgotten. Planted bugs caught: 2 of 2.

### `bug-round` (Dec 22 2026)

- Phase 4 grew nearly as fast as it was built: 24 open lines on Dec 10, 73 on Dec 22, about 500 finished between. The user's idea: a bug nothing builds on waits for a round at the phase's end, a foundational one is fixed at once.
- The round is phase 4's last step, not a list beside it, so phase 5 can't start before it. "Found, not planned yet" went into it.
- The check for a change through a live name a function gave back moved there too: a silent wrong answer, but a rare one. Windows come next, as ordinary programs use them.

### `window-name-check` (Dec 22 2026)

- `part := u[1 .. 3]` keeps its value: a change inside it, read later, is an error, or a stop where only the run knows ([how](architecture/looks.md)).
- **Positions, not addresses,** though the plan told the user first said memory: the ends are known since the window was made, so nothing is loaded. Windows of windows, rows of one, loops over one and windows an `if` picked then worked with no code of their own, so two of the three planned steps became one. What a function gave back is left.
- Two older tests relied on a plain name being live, and got `mut`; the every-use table no longer leaves out a window around a row.
- **Cost** ([numbers](research/READING_THROUGH_NAMES.md)): none seen in order, 0.04 to 0.21 ns a change with positions from a list.
- Planted bugs caught: 5 of 6. The sixth showed a guard that did nothing, a position outside its window being told already as it is read; the guard went.

### `given-window-check` (Dec 22 2026)

- `part := middle(u)` keeps its value: a change to an element it covers, read later, stops the program ([how](architecture/looks.md)). Only the function knows the window's ends, so where the two lie in memory is compared, never told while compiling.
- **A crash went with it:** `part := two(u, v, c)`, a window into one of two `mut` lists, crashed the compiler since `window-name-check`, which took what the call gave for an interval.
- **A wrong number in a message too:** with `b := ships[1 ..]`, `pick(b, 0)` was told as having given back `b[1]`, the position in `ships`; now "a part of `b`".
- A range check put before the comparison did nothing, a position outside its list never lying in the window; it went before the plants.
- **Cost** ([numbers](research/READING_THROUGH_NAMES.md)): 0.02 to 0.23 ns a change with positions from a list, 0.39 to 0.90 ns in order, the dearest of these checks. Planted bugs caught: 4 of 4.

### `run-left-for-later` (Dec 22 2026)

- `add-test` step 6: what a step leaves for later is run once beside it, the user's choice at the twelfth rule never tried beside its neighbours. It would have caught the crash `window-name-check` merged, whose own list of what was left named the program.

### `given-changed-through-window` (Dec 22 2026)

- `best := pick(ships, i)`, then `ships[0 .. 1][j].fuel = 9`, stops the program where `best` is read later ([how](architecture/looks.md)). A loop over a window, `for r in mut grid[0 .. 1]`, and all of one replaced or traded at once were silently wrong too, and are told by the same check.
- **All of a window is one comparison with its two ends.** A list given back would need each element asked, but every such line tried is refused already, as the lists in the window may be replaced.
- **The number is left out,** "gave back a part of `ships`": `j` counts in the window, and the list's own number stands in no value the message could show.
- The first test of what runs on proved nothing: its struct held no list, so its name was a copy, not a look. Seen before its bugs were planted.
- Seen, not fixed: an exchange through a window written out, in the bug round. Planted bugs caught: 5 of 5.

### `plain-names-cheat-sheet` (Dec 22 2026)

- The agents' cheat sheet has a row for a plain name keeping its value, the step's last part. Each claim in it was run first: the error, the stop while running, the part that didn't change, a window, a loop's name, and what a function gave back.
- `returned-lists.md` still said in five places that a change "shows in" the name of what a function gave back, and `memory.md` that an element may be replaced under a plain name, both older than the rule. Each was run, is refused or stops the program, and is rewritten.

### `old-docs-before-merge` (Dec 22 2026)

- `merge-branch` step 2: a branch that changes what a program does searches the docs for the old behaviour, the user's choice at the third doc left behind. Weighed: the design docs' examples as tests, automatic, but blind to plain sentences, three of that day's wrong places.

### `list-means-list` (Dec 22 2026)

- Decided: `-> mut List[i64]` is a whole list, which may grow; a window given back gets a word of its own, still open. The first three options took from Dec 17's rule that both are written `List[i64]`; the user's "but `row()` is a list?" found the fourth, which changes that rule.
- `returned-lists.md` was at its budget, so what a caller changes moved whole to `given-back-to-change.md`.

### `slice-is-the-word` (Dec 22 2026)

- Decided: `-> mut slice List[i64]`, a word before the type as `look` is, not a type `Slice[i64]`; the user's question, "mut slice List or just mut slice?", showed that a type of its own would raise questions one list type doesn't have.

### `say-slice` (Dec 22 2026)

- The messages, their names in the JSON output (`slice-cant-resize`), the design docs, cheat sheets and roadmap say "slice" for a part of a list: "`part` is a slice of `u`, so it can't change size". The user saw that the roadmap mixed both words.
- **The code keeps "window",** and so do the architecture docs, finished steps, research and this log's older entries: renaming files and functions would change nothing for anyone writing Caracal.
- Two sentences explained one word by the other ("a slice is a window, not a copy") and were rewritten by hand; every other change was read one by one, which caught a "Windows", the system, turned into "Slices".

### `words-not-special-cases` (Dec 22 2026)

- The user's rule, in DESIGN.md's opening: a type given back with a restriction says it by a word before the type, as `look`, `mut` and `slice` do. No decision about what is given back breaks it.
- **Its neighbour, told to the user:** a parameter `mut xs: List[i64]` takes a slice, and the compiler reads the body to refuse one that grows it, their choice of Dec 17 over a word there. The rule is about what is given back, so it stands.

### `slices-as-inputs` (Dec 22 2026)

- Decided: the rule covers inputs too, `mut xs: slice List[i64]`, replacing Dec 17's body reading where a type is written. It also settles what a function value or an interface takes, open since then.
- intervals.md was near its budget, so the Dec 17 rule moved whole to `slices-as-inputs.md`, below the new one.

### `written-mut-plan` (Dec 22 2026)

- The plan for `-> mut List[i64]` and `-> mut slice List[i64]`, from reading how `-> look` is built ([plan](research/WRITTEN_MUT_PLAN.md)). Shown to the user; nothing built.

### `written-mut-lists` (Dec 22 2026)

- `-> mut List[i64]` and `-> mut slice List[i64]` on functions and methods, the way `-> look` is built: what a copy gives back is known from its first line, and each `return` is held to that.
- **A function may grow what a call of itself gives back,** `not-built-yet` where no type is written. For structs, the bug round's `down(fleet, n - 1).fuel = 1`, it waits for the plan's next step.
- Found by a test of two functions calling each other: `GivenLook::call` was only set where a struct with checks holds a list, but asked for wherever a result may lie in one of several inputs, so the lowering read another function's record, and here one past the last. With no type written the same number was wrong, though no program was seen to fail by it. Now always set.
- The checks of a written return's first line moved from `check.cpp` to `written_returns.cpp`.
- Planted bugs caught: 3 of 3.

### `typed-looks` (Dec 22 2026)

- Decided, not built: a type written on a name that only looks says `look`, `row: look List[i64] = grid[0]`. Found when the user asked which older choices broke the new rule on words before a type.
- Found by running it: `row: List[i64] = mut grid[0]` is offered by a message's fix, then refused; decided with the step.

### `written-mut-structs` (Dec 23 2026)

- `-> mut Ship` and `-> mut (i64, List[i64])`, structs and tuples holding lists, on functions and methods. They were given back by where they lie already, so only the first line and the messages were new; numbers need the second copy and got a step of their own.
- **The bug round's `down(fleet, n - 1).fuel = 1`** works where the type is written; its line now says "no type written".
- Found by trying a struct with a blank: `Box[T]`, a `T` beside a `List[T]`, counted as holding no list until `T` was known, so `-> mut Box[T]` was refused. One part surely a list now decides (`foundHoldsList`).
- Found and left for the bug round: `ps[0] = (10, [])` is told the empty list's type is unknown.
- Planted bugs caught: 3 of 3.

### `ship-of-theseus` (Dec 23 2026)

- An idea of the user's for the lesson on `.copy()` and `mut`, with a draft page ([idea](research/SHIP_OF_THESEUS.md)), not decided. Its three programs were run again on `982b1be`, with the same output and message.

### `merge-waits-for-suite` (Dec 23 2026)

- A hook blocks `git merge` and `git push` while the suite, a build or another heavy run goes ([hooks.md](architecture/hooks.md), "One at a time"), after `written-mut-structs` was merged with the random programs still running. It asks what the hook on two heavy runs asks, now in one function (`heavy_run_going`).
- Planted bugs caught: 3 of 3.

### `written-mut-numbers` (Dec 23 2026)

- `-> mut i64`, `-> mut P` for a struct or tuple without lists, and `-> mut T`: the plain copy still gives a value, the second copy the place.
- Left out: checking the promise in the second copy alone, as a function nobody changes through has none, and its mistake would stay silent.
- Found by the first run: where a function with a `[T]` is written, `item(xs, i)` of a `T` counted as a new one, since a `T` was taken for what may hold lists. It now goes as a number does there, so changing what another `[T]` function gives works too, `item(xs, 0) = new`.
- Planted bugs caught: 4 of 4.

### `written-mut-interfaces` (Dec 23 2026)

- `-> mut List[i64]`, `-> mut slice List[i64]`, `-> mut i64`, `-> mut Ship` and `-> mut ThisType` in an interface's line. Nothing new while running: each struct's own copy was compiled so already.
- `t.middle() = [7, 8]` through an interface asking for a slice is refused by the user's rule for an `if` that picks a slice or a whole list, as a method giving a whole list fits too. The plan hadn't seen it.
- Found by running it beside other rules: `gs[i].row(0).append(1)`, with `gs` a `List[T]`, crashed the compiler, as the element wasn't first made a place (`lookedAt`), which a function's own call does.
- A plant that went uncaught showed a check for converted numbers did nothing, `fits` never converting; it was taken out.
- Found, older, in the bug round: a function taking an interface isn't told where it is written of `print(t.xs, t.grow())`, and one line is told twice.
- Planted bugs caught: 6 of 6.

### `written-mut-function-types` (Dec 23 2026)

- `f: mut List[i64] -> mut List[i64]`, `-> mut slice List[i64]`, `-> mut i64`, `-> mut Ship` and `-> mut T`. Nothing new while running: a call through `f` is a direct call of the function given.
- What fits is asked in one place for interfaces and function types (`givenMisfit`), so the messages are the same; `givesLook` became `givenBack`, one of four.
- Found by running it beside other rules, both older, in the bug round: with `mut g`'s type left out, `f(g)` isn't held to `f`'s type; `f: mut (i64, List[i64]) -> nothing` is refused.
- Planted bugs caught: 6 of 6.
