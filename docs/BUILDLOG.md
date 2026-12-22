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

---

## Phase 4: Ownership and structs

### `build-speed` (Dec 19 2026)

- Builds and tests timed ([numbers](research/PARALLEL_TESTS.md)); the user kept them as they are. A mistake at 9, function values outside the every-use table: the user chose no new rule.

### `window-beside-changes` (Dec 19 2026)

- Asked of a swap of three, the user found that "two may trade, three not" had no reason: it was only how `swap` was built. Decided: any number of places may trade, lists in a list and windows; those two steps are next.
- `u[1 ..], n = [7, 8], 5`: writing into a window split in two, `windowWrite` (worked out, checked) and `writeWindow`, so every value is known before any place changes.
- A window read isn't copied, so a change before it on the line would reach it: refused, with `.copy()` the fix.
- Found by trying 37 lines each in a program of its own, before any commit: `ys, v[0 .. 1] = xs, xs[0 .. 1]` read freed memory, as `ys`, never used again, was freed at once; `v[0 .. 1], n = xs[0 .. 1], change(xs)` took the new number. Both refused now.
- An older bug, in `main` since `windows-to-functions`: `add(ps[1], change(part))`, `ps` holding large structs, gave the changed numbers, as `large_values.cpp` didn't know windows; fixed.
- Two windows trading still get the `.copy()` error; the random programs don't write windows yet (ROADMAP.md).
- Planted bugs caught: 6 of 6.

### `decide-trade-meeting` (Dec 19 2026)

- Trading in a circle with two places found to be one while running, `i == k`: numbers give `[10, 10]`, a chain of swaps `[10, 20]`. The user brought the case, and chose to stop the program there.

### `every-use-number-structs` (Dec 19 2026)

- The every-use table holds large structs of numbers, the user's fix for a mistake at 10: `add(ps[1], change(part))` gave the changed numbers. Each kind of line runs again with `other`'s numbers made structs of six, by rewriting the program's text, so places and rules are written once.
- No relative of the bug found. About 11 s of work, 1.5 s of a run eight at once; as new places in the whole table it would have been some 2,000 pairs more.
- `std::regex` can't be used in `tests.exe`: lld's library carries a copy of its own, and the link fails on two.
- Planted bugs caught: 2 of 2, the old bug for a window written in place, named and not.

### `trade-in-circle` (Dec 19 2026)

- Places holding lists trade in a circle of any number, rows, fields, looks, parameters and variables mixed. Every place is read, then every one written, instead of the N - 1 swaps planned: a script trying every order and meeting of up to five places showed that this always ends as numbers do, where a chain of swaps doesn't.
- The stop compares only the pairs that matter: one, `i == k`, in a circle of three. `i == j == k` changes nothing, so it runs.
- Two swaps on one line, `grid[i], grid[j], grid[k], grid[m] = grid[j], grid[i], grid[m], grid[k]`, with `i == k` ran one after the other and gave what numbers wouldn't; they count as one trade now, and stop.
- Found, not fixed: a new list given to a place the trade also finds, `grid[k], grid[i], grid[j] = [5], grid[j], grid[i]` with `k == i`, gives `[[2], [5]]` where numbers give `[2, 1]`; nothing is lost or freed twice (ROADMAP.md).
- The random programs write circles, 1000 like Python's. Planted bugs caught: 6 of 6.

### `new-list-beside-trade` (Dec 19 2026)

- `grid[k], grid[i], grid[j] = [5], grid[j], grid[i]` with `k == i` gave `[[2], [5]]` where numbers give `[2, 1]`; it stops now. The user pointed out that their rule for trades already covered it.
- A script over every order of the three places: only a new list written before the place it meets differs from numbers, so only those pairs are compared.
- Planted bugs caught: 2 of 2.

### `windows-trade` (Dec 19 2026)

- `u[0 .. 1], u[2 .. 3] = u[2 .. 3], u[0 .. 1]`, two windows or any number, rows too: one loop reads an element of each and writes them all.
- Found by trying 20 lines one at a time before the tests ran: `row, u[0 .. 1] = u[0 .. 1], row` was taken as a trade and did nothing; refused, as before.
- Timed: small windows came out up to twice as slow as by hand. LLVM had removed every check the trade adds; what was left was each window's range check, in 128 bits. In 64 bits, the same answer for every type but u64 (checked by script and at the edges), every window is cheaper, trades or not.
- Now at least as fast as by hand but for three windows of 1 or 2 elements, about 0.3 ns a line slower. Against `.copy()` 2 to 40 times faster, the most for small windows.
- A guess that the slowness came from the benchmark trading the same 12 numbers over and over was wrong: walking along a list gave the same.
- The random programs don't write windows yet (ROADMAP.md).

### `windows-given-back` (Dec 20 2026)

- `middle(u)[0] = 99` changes `u`, where every `return` gives a window that may change. Nothing new while running: the call gave the window's three numbers already.
- The decision of Dec 17 said `u` couldn't be used beside `m := mut middle(u)`, though it could beside `m := mut u[1 .. 3]`; asked, the user chose the same rules for both.
- First every result was a window over what the call gave. The every-use table found `addTo(tail, other)` then stopped the program, where the rule for a window beside its whole list is an error: one that can only lie in one list is now a window into it.
- Some 130 lines tried each in a program of its own. `middle(u)[0] += middle(u)[1]` is refused, as a call with `mut` counts as growing its list.
- "`u[0 .. 1]` may be `u`, so it can't be moved" says "is a window into `u`" now.
- Planted bugs caught: 6 of 6.

### `one-mistake-one-message` (Dec 20 2026)

- Found by another Claude writing Caracal, brought by the user: `xs := []` then `xs.append(speed)`, with no `speed`, first said "`xs` is never given anything", which isn't true, and only then named the typo.
- Wider than reported: about 20 kinds of line did it, `xs = typo`, `xs = 5`, `add(xs, typo)`, unpacking, rows, returns and structs.
- The list isn't taken as broken at once: a later line may still say its type, so later mistakes are still found.
- Planted bugs caught: 6 of 6.

### `one-message-cousins` (Dec 20 2026)

- The same tester tried the fix and brought two cousins: `xs.appendd(1.0)` and `fil(xs)` still said "never given anything" first, and `aligned` complained about a list whose only mistake was a typo in a row.
- `aligned` also refused a right program, `print(table, aligned = true)` before the first `table.append([1.0])`: it took "nothing known yet" for "no grid".
- `rows[0].appendd(1.0)`, its rows empty, hid the typo behind "given only empty lists before this"; now the typo is told.
- The tester's `a = 5`, four messages for one `:`, first looked like a question of telling a name once or at each use. It was another mistake: the names now count as made by that line, and misspellings stay told at each use.
- Left: a list printed with `aligned` before anything is known, then given plain numbers, isn't told; it prints as ever.
- Planted bugs caught: 11 of 11.

### `unread-lines` (Dec 20 2026)

- The same tester again: `return x / 2 * 3` got its message about brackets, then the function's call "gives no value", as the dropped line left a function with no `return`.
- One cause, six untrue messages: "gives no value", "gives nothing" of a function given to another, "doesn't return a value on every path", "calls itself before any `return`", "never given anything" and "isn't defined" for a name made in a skipped `if`. A function with no block below it did the first and third too.
- Planted bugs caught: 6 of 6.
- Each line of every example broken in turn, by script: 317 of 325 programs gave one message. Left: a field that couldn't be read, then `Vec2(1, 2)` "has 1 field, but was given 2"; and a broken `Body := struct` line, then an empty list's type.

### `broken-lines-test` (Dec 20 2026)

- The user's choice after the tester's third find: a test breaks each line of every example in turn and wants one message.
- The last 8 of 325 fixed: a struct's field that couldn't be read, and `[]` where the type written is a mistake. The second was wider than the examples showed: a default, an argument, a `return`, `Stack()` and a list still waiting, with any misspelled type.
- Planted bugs caught: 3 of 3.

### `checks-through-given-windows` (Dec 20 2026)

- Found while planning rows, structs and numbers given back: a change through a window a function gave back skipped the `check` of a struct only the function knows, `fleet[i]`. Rows and numbers would have had the same hole.
- The function tells its caller where each such struct lies. Left out: checking every struct in the list, whose cost grows with the list; refusing the change, as the same line written out is fine.
- One address for each struct type wasn't enough: `wrapped(ws, first) := either(ws[0].port.speeds, ws[1].port.speeds, first)` has two worlds of one type, so the function also tells which input the window lies in.
- Found by its tests, in `main` already: a window given to a function that changes it was never checked after; the check after an `if`'s pick worked out the other side's position, stopping with "index 1 is out of range" in a right program.
- Found, its own step: a struct with checks inside a `mut` parameter, `s.ball.radius = -1`, is checked neither in the function nor at the call.
- Planted bugs caught: 6 of 6.

### `checks-inside-mut` (Dec 20 2026)

- `shrink(mut s: Scene) := s.ball.radius = -1` left a `Ball` its own `check` forbids: the function left the checking to its caller, whose walk goes outwards from `s` only. Since structs' checks were built, in every form tried (17).
- Each function notes the structs inside its `mut` parameters it changes, and its caller checks those. Left out: the caller checking every struct inside the argument, as a call on a large struct would pay for parts never touched.
- Planted bugs caught: 3 of 3.

### `every-change-checked` (Dec 20 2026)

- The user's choice A for the mistake at 11: a table changes a struct with a `check` in every way there is, 42 changes in 16 places, by the script and by a function.
- A check that fails ends its program, so these print what they see and always hold: hundreds of changes in one program, 14 s in all in a debug build, where a program each would be 1416 builds.
- Found at its first run: in a function, nothing an `if` picked was checked inside a `mut` parameter, a window's struct or the struct around one, as everything under a parameter was taken for the caller's.
- Left out: exchanges in a loop, where the second ball gets what the first had.
- Planted bugs caught: 3 of 3.

### `structs-given-back` (Dec 20 2026)

- `pick(fleet, 1).fuel = 9` was refused though the struct already came back by where it lies: only the checker had to learn that a change through it is one of its arguments, so it costs nothing while running.
- The windows' parts did most of it: which `return`s may change, the arguments remembered, the structs with checks told of. Now one path for both.
- Found by the every-change table: `s = Ship(...)` by a `mut` name was refused as "`s` still looks into `s`".
- Found by trying lines by hand: changing what `down` gives back inside `down` was told as only looking; now `not-built-yet`.
- The table went over 10 s with eight more places, so it is six tests now, by how the struct is reached.
- Planted bugs caught: 6 of 6.

### `rows-given-back` (Dec 20 2026)

- `row(grid, 1)[0] = 99`: the caller has the row's three numbers, as a window's, so a whole list given back counts as a window over all of it, and nothing is new while running.
- What it can't count as a window for is `row(grid, 1) = [7, 8]`, which must replace the row where a window would be overwritten: told as not built yet, with everything else that changes its size.
- Found by running the debug tests by a wider name: the merged `structs-given-back` read a filler's return type before it was known, for a window or struct given back with a default left out (`usual(fleet)[0] = 3`). Debug's checks stopped the compiler; the release suite passed.
- Planted bugs caught: 3 of 3.

### `release-library-checks` (Dec 20 2026)

- The user's choice A for the mistake at 3: the C++ library's checks on in the release build too, as three bugs had passed its tests that debug's stop.
- Measured first, in a trial build: the front end 4% slower, the suite the same.
- In `CMakeLists.txt`, not the release preset: a build folder already set up, on the laptop too, never reads its preset again.

### The laptop set up, and `readme-lld` (Dec 20 2026)

- A fresh laptop: MSYS2's package list from Sep 26 offered LLVM 22.1.8 only; LLVM, lld and Clang 23.1.3-1 installed by version from MSYS2's repository with `pacman -U`, the list not refreshed. The README now names lld and how.
- The Store's `python` placeholder came before Anaconda (WindowsApps is in the system `PATH` too), so git's hooks failed; the user turned off its two app execution aliases.
- Measured on the laptop: the every-use table parts take 6-11.5 s run together (3.8 s at most at home), past the 10 s limit; all pass at 60 s. Defender adds about 15-20 ms to a new program's first start, so it isn't the cause.
- The user chose a 30 s limit on the laptop only (`CLAUDE.local.md`), not more parts nor the one-case tier: home is unchanged. With it, 1348 tests, 0 failed.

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
