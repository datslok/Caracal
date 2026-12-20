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

---

## Phase 4: Ownership and structs

### `windows-to-functions` (Dec 17 2026)

- A window goes to a `mut` list parameter as a list does: lowering needed nothing new, the window already being the list's three numbers with no room.
- Refused when the function changes its list's size: `append`, `clear`, `reserve`, `shrinkToFit`, or handing it whole to one that does, however deep. Each body records what it does to its `mut` list parameters; the calls giving windows are settled once every body is checked (`settleWindowCalls`), so recursion, `down(xs[1 ..], n - 1)`, and a call above its body both work.
- A breadth-first walk back from the lines that change a size gives each parameter its nearest reason, so the notes follow the shortest chain of calls; its cost grows with the calls handing a list on, each followed once.
- Found while testing: a default's filler showed in the notes, "`growBy` gives it to `growBy`"; the notes now pass over fillers, never seen elsewhere either.
- Replacing the list whole, `xs = [1, 2]`, stays `not-built-yet` for a window, waiting on the open `part = [7, 8, 9]` decision.
- Left out: a window given inside a function nothing calls, its types left out, isn't refused: that body is checked with no copies, so its calls name none.
- Planted bugs caught: 7 of 7 (a hand-on never followed, replacing taken as resizing, a filler seen, windows never recorded, a chain's notes reversed, a body's own size change missed, every window's message after the first dropped).

### `windows-apart` (Dec 17 2026)

- Two windows of one list in a call that changes one, `addTo(u[0 .. 2], u[3 .. 5])`, are compared by position, as the rule of Dec 17 says; before, every such pair was refused, "`u[3 .. 5]` may be `u[0 .. 2]`", the window being a look given back with no place of its own.
- Found while testing: two `mut` windows, `swapParts(u[0 .. 3], u[2 .. 5])`, went through unchecked: their run-time check compared where the two looks were kept, never the same. Now compared as any window pair.
- Written ends, `noStart` as 0 and a `<` counted in, decide while compiling; `last`, a variable or an interval held in one waits for the run, two comparisons of where each window's elements lie (`checkWindowsApart`). An empty window holds nothing, so it never stops a call.
- A window beside its whole list is refused whatever its ends, "`u[3 .. 5]` is part of `u`", replacing "may be `u`".
- A window of a window lies at a position of its list the line doesn't show, so it always waits for the run.
- Left for a step of its own: an element beside a window of its list, `both(u[0 .. 2], u[4])`, is still refused as "may be part of"; windows aren't yet among the places in tests/every_use_test.cpp.
- Planted bugs caught: 6 of 6 (an empty window meeting, windows never meeting while running, written ends never apart, a `<` not counted, a window beside its whole list let through, two `mut` windows not compared); one plant first crashed the checker on its own, rewritten.

### `element-beside-window` (Dec 17 2026)

- An element changed beside a window of its list, `both(u[0 .. 2], u[4])`, was refused as "`u[4]` may be part of `u[0 .. 2]`"; now told by position, as two windows are: a written position against written ends while compiling, else the element's address against the window's block while running.
- The run-time check is the windows' own (`checkWindowsApart`), its element side one element long; a list and an element of its type differ in type, so lowering tells them apart with no flag.
- A look named at an element, `m := mut u[5]`, counts as its position; a loop's look names none and keeps "may be part of".
- Planted bugs caught: 4 of 4 (an element pair not taken by position, a written element inside let through, a position before the window not seen as apart, an element's block taken as empty while running). A test of a position before the window was added before planting, as none had it.

### `window-writes` (Dec 17 2026)

- `u[1 .. 3] = [7, 8, 9]`, `part = [7, 8, 9]` on a `mut` window and `u[1 .. 3] = 0` built as decided; the overlap, `u[0 .. 2] = u[1 .. 3]`, asked first: the user chose numpy's result, one `memmove`.
- Which it is goes by the value: a list of the window's type, or `[...]`, is written in; anything else fills. So `grid[0 .. 1] = row` is a fill of rows, refused (`window-fill-copies`) since each place would need its own copy.
- Found: lifting the `not-built-yet` in `window` also let `u[1 ..], n = [7, 8, 9], 5` through another path, which replaced `u` whole, giving `[7, 8, 9]`. Refused again there, on the roadmap as a step of its own.
- A change note for large values (`large_values.cpp`) was written, then dropped: no line can read a struct before a window write and use it after, once the one-line form is refused. That step needs it back.
- A moved list's error was hidden in the message file by the body's other errors, as for any list; given its own file.
- Planted bugs caught: 8 of 8 after the large-value plant was dropped with its code (the copy's ends swapped, one-way length checks while running and compiling, old rows or the given block not freed, the fill starting at 1, the one-line form let through).

### `every-use-targets` (Dec 17 2026)

- The fix approved at 3 for refusals lifted on one way only: every two places changed by one line, `a, b = x, y`, 144 cases from tuples.md's rules (once a line, nothing inside a list replaced beside it, no change through a look that reads or a value with no name).
- Passed at once: the places so far had no such gap. Windows join the places next, the gap `window-writes` found.
- Planted bugs caught: 2 of 2 (a place changed twice let through, an element changed beside its list let through).

### `every-use-windows` (Dec 17 2026)

- Three windows join the every-use places, `other[0 .. 1]`, `grid[0][3 .. 4]` and `part := mut other[2 ..]`: 11754 cases, from 7470. Rules added: windows meet by position, never move, never grow; a named look breaks when the list it lies in grows (`row` in `grid`, `part` in `other`), not when the list it looks at does (`seen`).
- Found: `outer(grid[0][3 .. 4], grow(grid[1]))` refused, "changes `grid[1]` after `grid[0][3 .. 4]` was read". The read-before-change check compared the window itself, which holds no position; it now compares the window's list, as the call check does.
- The test failed before the fix and passes after; the largest table now takes about 8.7 s, from 6.6.
- Seen, not fixed: a window kept or put in a tuple says "`other[0 .. 1]` may be `other`, so it can't be moved", wording made for an `if`'s pick.

### `if-picked-windows` (Dec 17 2026)

- A window an `if` picked, `part := if c then mut u[0 .. 1] else mut v[1 ..]`, changes the list of the side that ran: elements, a loop, a function changing numbers, `part = [7, 8]` and `part = 0`; never grown, "`part` may be a window into `u`".
- The user chose an error for `=` on a pick of a window and a whole list, `part[0 ..] = [7, 8]` offered as the fix: one meaning a line.
- Lengths: told while compiling when no side's written length fits, "holds 2 or 3 elements"; otherwise checked while running against the side that ran.
- An element beside a picked window, changed or read, is compared while running, as beside a lone window; it was refused, "may be part of `part`".
- Found probing: a row only read beside a window of rows, `firstOf(grid[0 .. 1], grid[k])`, crashed LLVM since `element-beside-window`: the check got the row's value, not its address. Fixed; the crash was hidden behind the refusal above.
- Fixed on the way: a lone `mut` window used after `double(w)` was refused; the `mut mut` fix; a crash beside a list of its own.
- Plants: 7, 5 and 3 caught; the address fix can't be planted without the crash, which is no catch.
- Seen, not fixed: the five largest every-use tables, 7-8 s alone, go past their 10 s when run together, before this branch too.

### `every-use-split` (Dec 18 2026)

- The user chose A for MISTAKES row 60 at 6: elements read by position, numbers and rows, and a window of rows join the every-use table. This first step makes room: run together, four tables timed out at 10 s (16 places, 11754 cases).
- Split by every third first place, not by its type as planned: 14 of the 16 places are lists, so by type one part held nearly all. By position the parts stay even as places are added.
- Seven tables in three parts each, `everyUseBesideAnotherInACallPart1` and so on; the six under 4 s stay whole. All 27 together: none over 3.8 s, from four timed out.
- Not planted: the cases checked are the same, only spread over more files.

### `every-use-elements` (Dec 18 2026)

- Four places join the every-use table: `grid[i]` and `other[j]` at a variable position, `grid[0 .. 1]`, a window of rows, and `other[1]`; numbers are a type of their own, copied where only read or kept (parameters.md), a change adding 1.0, their value printed after.
- The user chose B for positions only the run tells apart: a line that may stop beside a place they meet is left out, as one stop ends the file; lines only reading, or copying a number, stay in.
- Found on the first run: `bump(y[1], keptLength(y))`, a `mut` number named before a later call keeps its list, was written after the list was freed (`-9.87e148`); `ship.speed` beside `oneKeepShip(ship)` too. Fixed: `noteStillRead` notes it, `changeableLocal` tells it as a row is told. MISTAKES row 60 at 7.
- Rulebook fixes: a number held by `mut` while its list grows is refused, as a row in a growing grid.
- Not built yet, on ROADMAP: a read, then a change later on the line, compared by position, `outer(grid[0], grow(grid[i]))` and `part` beside `other[1]`; refused, safe, and the table says so.
- The interface keep table split too: 29 tests, none over 7 s run together.
- Plant of the `if-picked-windows` address fix tried twice: not caught, and it does not bring the crash back, so no catch either way. The table never changes a window, as every change appends: on ROADMAP to weigh later. The fix here was seen failing first, its message test and the table both.

### `read-then-change-by-position` (Dec 18 2026)

- A read, then a change later on the line, that only positions keep apart is compared before the inner call, as a call's own two arguments are: `outer(grid[0], grow(grid[i]))` runs, and stops only where `i` is 0, "...; here both are `grid[0]`". The user's go, Dec 18.
- The "may meet" checks split in two, deciding (`windowsMeeting`, `elementMeeting`, `listAndPartMeeting`) and telling, so the line can decide without reporting; the call uses the same three.
- A window read beside an element changed outside its written ends now passes while compiling; it was refused, its list being changed at all.
- A place looked up inside the changed list is compared only as an `=` or `+=` target (`assignedAt`); a number only read, `grid[0][0] + grow(grid[i])`, is copied first and still runs whatever `i` is.
- Left out, told while compiling still: what an `if` picked, `show(if c then xs else ys, grow(xs))`, though a call compares those while running; and a place looked up then handed to a `mut` parameter.
- every_use_test's "not built yet" refusal gone: the nested-call table passes, its parts 4 to 5 s.
- Found by the random programs, 16 of 1000 (broken LLVM code): the targets of `a, b = ...` stay until the next such line, so a later call compared an earlier line's, in another block. Now only while their line is read; and every `=` target of a range counts, not only its last.
- Planted: six caught (two rows never compared, the check left out, the wrong message, a target never told, a window apart refused, a pick compared); one more was planted after a `return`, never ran, and was redone (MISTAKES row 42 at 4).

### `mistakes-what-counts` (Dec 18 2026)

- The user's choice A: a mistake counts only when it got past the step (committed, merged, told the user, found by them, or a whole redo); one Claude's own checks catch in the step isn't written down. Asked after a new row came with almost every change: 33 of 52 rows had never been seen twice.
- MISTAKES.md cleaned by it (the user's ask): 52 rows to 31. Dropped, caught in their step: a stale suite log, a roadmap line misplaced, a resend held, a script stopped halfway, CRLF endings, a stray `cat`, docs forgotten (the hook refused it), a link from memory, an unsearched name, a script before its input, `fits` misread, `sed` over its own input, a Git Bash path, a module's name, PowerShell's UTF-8, cache-answered timings, a narrow-type test, a plant test's catch. Moved to the fixed file: plant words, plant `expect:`, split literals.
- MISTAKES_FIXED.md compacted, 20 KB to 9 KB: each row the mistake, its count, what stops it and the user's approvals; case stories dropped. Dropped too, one-off compiler bugs a named test now guards: a cache key, named arguments' copy, a nested `if`'s list, a choice's nameless list, a broken name after an `if`, a message kind's file, the Stop hook's decoding, a heredoc after a branch. Git keeps every row.

### `docs-review-mistakes` (Dec 18 2026)

- A docs review after the mistakes rebuild (the user's ask). The docs check passed; its report's 12 names the code no longer has were read one by one.
- Stale, fixed: `atKeptInput` became `atFunctionInput` (it takes `mut` too, since `mut-in-function-types`), `looksOnlyForKind` became `bigOnlyForKind`, `elementMayMeet` became `elementMeeting` (`read-then-change-by-position`).
- False alarms, left: Windows' `RtlCaptureStackBackTrace` and Java's `FloatToDecimal`, named as what we don't use; Rust's `ErrorGuaranteed`; `interfaceCheck` and `everyUseBesideAnotherInACall`, the starts of test names; `snake_case`, `PascalCase` and `MAX_N`, naming styles.
- `mistake-pointers` had missed eight comments in `tools/hooks/test_claude_hooks.py` and `tests/framework_test.cpp` still naming MISTAKES.md for fixed rows, three with stale counts; a new MISTAKES row at 1.
- Not run, as no phase closed: the compile-time table and the phase's roadmap trim.

### `every-use-window-writes` (Dec 18 2026)

- The user's choice A, after weighing it: the every-use table changes its four windows in place, `a[0] += 1.0`, as no change there may grow one. `write` functions are made only for lists and grids, the windows' sorts; the parts went from 29 tests to 37, each table in four.
- Found on the first run, a crash: a window named first, then a later call on the line growing its list, `outerWriteGrid(grid[0 .. 1], oneChangeGrid(grid))`, an access violation; the list and row cases ran only while the list had room. A window's place was its list's own, so the check took it as still where it was. Now its contents are a step below (`placeOfContents`), refused as an element is. MISTAKES row at 8, the user approving this branch as its fix.
- Found too, refused for nothing: a window given to `mut` taken to change its own size, so `row` beside `oneWriteGrid(grid[0 .. 1])`, `grid[1]` changed or `other[1]` beside a window write were refused. Now only what lies among its elements may resize (`mayResizeAround`), told "may change the lists in `grid[0 .. 1]`".
- The table's rulebook corrected twice by the compiler: `part` beside itself or its list's elements is told while running (intervals.md), so left out as `grid[i]` is; a window of rows may still grow each row in it (parameters.md's first line), so `grid[0][3 .. 4]` named before it is refused.
- Planted: four, all caught; one first MISSED, as its expected line was caught by the place fix alone; the index after the call, `other[writeFirst(other[0 .. 1])]`, was the case it guards, added to the run test.
- The interfaces take windows already: each call gets its copy of the method, so its body is read.

### `every-use-growth` (Dec 18 2026)

- A reviewer noted the every-use tables grow as lines × uses² × places² and suggested grouping cases by their ownership relationship. Only places grow in practice: doubling them is about 4× the time.
- The user chose A: the table stays whole, split in more parts as it grows, revisited when a part passes 10 s run together or the parts outnumber the 16 cores. Weighed: a routine tier of one case per relationship, the full table only when `src/check/` or `src/lower/` change; it saves little while nearly every phase 4 branch changes the checker, and row 60's bugs lay in cases it would have grouped with passing ones.
- Covering arrays (NIST) left out: five factors with many values each make 4-way coverage nearly the whole table ([research](research/COMBINATION_GROWTH.md)).

### `hook-hold-no-refresh` (Dec 18 2026)

- Found merging `every-use-growth`: after a refusal, each step held wrote the mark again, so a step resent within 5 s was held again, six times in a row. Now the held window runs from the first hold; steps sent together are still all held.
- Found beside it: `test_a_refusal_inside_the_tests_marks_no_repo` failed whenever Claude had a real refusal in the last 10 minutes, as it wanted no mark in the repo; it now checks the repo's mark is left as it was.
- Planted: the old refresh, caught by `test_the_held_window_runs_from_the_first_hold`.

### `index-pointer` (Dec 18 2026)

- `CLAUDE.md` points to `docs/INDEX.md` again, its line lost on Dec 1 2026 (`ccf4537`): the docs rules told agents to list docs there, nothing told them to look one up.
- Found by a fresh agent planning a change to windows from the docs alone: it found its files by text search, its example sharing names with the build log, so whether the line helps is still to be tried.

### `freshest-setup` (Dec 18 2026)

- `CLAUDE.md` no longer sends agents to copy Ocelot's setup: Caracal's is the freshest now (the user's word), and Mewton takes from it.

### `function-value-overlap` (Dec 18 2026)

- Found from another project: `f(xs, grow(xs))` with `f` a function value printed 0.0 from freed memory. `takeInputs` replaced the argument by a plain value, dropping `changedBy`; it now asks `refuseChangedUnread` first. Structs, windows and a changed element (the new value read) alike.
- Right already: `mut` and `keep` inputs, rows apart by position, a function value as the changer.
- Planted: three, all caught. Not in the every-use table, which has no calls through function values.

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
