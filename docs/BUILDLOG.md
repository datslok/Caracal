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
| [buildlog/phase-4-part-10.md](buildlog/phase-4-part-10.md) | 4, ownership and structs: `nothing-on-first-lines` to `mut-in-function-types`, Dec 16 to 17 |

---

## Phase 4: Ownership and structs

### `read-windows` (Dec 17 2026)

- Reading a window, `u[1 .. 3]`, the first slice step, the user's go. A window is a look at its list exactly as a call's result is one at an argument, so `lookAtGiven` gave it the size rule, the list kept alive and the `looked-into` messages with nothing new; the new parts are the open ends, `isWindowEnds` and `listWindow`.
- Ends worked out in 128 bits, so a u64's `top <.. top` can't wrap; the stop prints the ends as written, its form picked while running, shared with the clamp's message (`intervalForm`).
- The decision left an empty slice's earliest end open: built as -1, so `u[0 .. n - 1]` works at `n = 0` and `u[0 .. -2]` stops, told to the user.
- Changing through a window said `not-built-yet`, `part.append(1)` too, until `change-windows`.
- Planted bugs caught: 11 of 11; one more was dropped before running, as it would have crashed the checker rather than fail a test.

### `build-progress` (Dec 17 2026)

- The user asked to see the build in the test window, as it is part of the run and takes a while; they chose the tests' bar over ninja's own lines. The build moved from the hidden shell into the window.
- A Python script, not PowerShell, reads ninja's `[n/total]` lines, so its formatting is unit tested and the window gets one bar line per file, drawn on `CONOUT$` as `tests.exe` draws its own; everything else goes to the log, so warnings are still in the printed log.
- The bar's width is written twice, C++ and Python; a test reads `tests/progress.cpp` and compares, so they can't drift.
- Planted bugs caught: 5 of 5.

### `random-empty-read` (Dec 17 2026)

- The user's first run with the build bar ran the random programs, and the maker wrote one Python refused (seed 1612569): `stepOne(c, xs => xs.clear())` emptied a list that a later line read at `[0]`. A bug in the maker from `mut-in-function-types`, not the compiler.
- Both unguarded reads of `a`, `b` or `c` now stand behind `if len(x) > 0 then`; the seed's program is a test, which also refuses either read unguarded. Planted bugs caught: 2 of 2.

### `quiet-nested-runs` (Dec 17 2026)

- The user saw stray bars in the test window, `0/5 misbehavingCrash` among `5/1231`: three framework tests start a `tests.exe` of their own, which drew its bar on the same window. Since `parallel-tests`, Dec 15.
- `--no-bar` turns it off; the three now start through one helper, `runNestedTests`, which always passes it, so their copied starting code went too.
- The first test passed before the change: an unknown `--no-bar` was quietly taken as a test-name filter. So `tests.exe` now refuses any `--` word it doesn't know, which the test can see, and which also catches a misspelt `--timout`.
- Whether the bar is drawn can't be seen by a test (the window's own screen); the plants check the option reaches the nested run and is taken. Planted bugs caught: 3 of 3.

### `suite-nothing-new` (Dec 17 2026)

- A mistake at 6, the user's choice A: the suite, sent beside a branch-and-commit a hook refused, ran whole on a clean `main`. `visible_tests.ps1` now asks `docs_only.py --nothing-new` first: on `main`, nothing uncommitted, `HEAD` as `origin/main`, it says so and exits 1; `-Anyway` runs it.
- Beside `docs_only.py`, which already decides from git what the suite needs; anything git can't tell counts as something new, so the guard never stops a run it should allow.
- Tested on a throwaway repo pushed to a bare one standing for GitHub; planted bugs caught: 3 of 3.

### `change-windows` (Dec 17 2026)

- Changing through a window, after the user's choice B (`decide-mut-windows`): a named window changes its list only with `mut`, as an element does. The window keeps its list as written; `changeableLocal` hands the question to it, so every permission the list has, a parameter's, a look's, a list with no name's, is the window's with no new message.
- An unnamed window counts as changing wherever a change targets it: `+=` reads its element, so the use passed down said `read`, and the first try refused `u[1 ..][last] += 5`.
- The first `refuseWindowChange` refused replacing any target that wasn't a plain variable, `ship.points = ...` too; six message files caught it.
- Left `not-built-yet`: `part = [...]` and `u[1 .. 3] = [...]`, a window given to a function that changes it (the next substep), and one an `if` picked: tried by hand, it said "only looks" with a fix writing `mut mut`, as an `if`'s picked places know no window.
- Planted bugs caught: 7 of 7.

### `mistakes-ask-again` (Dec 17 2026)

- The user asked why a row stood at 4 after its fix at 3: the session-start check let any "the user approved" end a row's question, so a fix stopping only some cases silenced it for good. Six rows had grown past such a fix, one to 11.
- The user's rule: an answer holds for the count it was given at. The check reads each answer's count, "at 4 the user approved" or "the user approved at 4", and shows a row whose count is past the highest; "chose" counts as an answer. One answer written with no count was found approved at 4 in the history and given it.
- The decisions hook takes "Decision needed: mistake at N" at any count as no design question.
- Seven rows wait now, each to be asked on its own.
- Planted bugs caught: 2 of 2.

### `refused-step-hook` (Dec 17 2026)

- The first mistake asked again under `mistakes-ask-again`, at 4: a step sent beside a call a hook refused. The user chose A: a refusal before a call runs (`commands`, `build-files`) leaves its reason in `build/hook-refused.txt`; the next commit, merge, push, `git stash pop` or suite run within 10 minutes is held back once, the reason told, and the mark used up.
- Weighed: a commit only alone in its message, which also catches a failed `sed` but slows every step; declining.
- The hooks' own tests now give every hook run a fresh project folder, so a test's refusal never marks the repo's build folder.
- `runs_suite` now names the suite's start once, for the piped-suite check and this one.
- Three of the row's four cases moved to the fixed file; the failed `sed` stays, at 1.
- Found at its own merge: a hook test calling the commands check inside its process left a real mark, which held back the commit; the merge sent beside it ran, as holding back used the mark up. The tests now mark a folder of their own; the user chose D: a held step marks 5 s, so steps sent together are all held. Two calls sent together ran 0.14 s apart; the 5 s rests on that.
- Planted bugs caught: 2 of 2 in the mark, 3 of 3 in the hold-back and the tests' own folder.

### `relative-program-hook` (Dec 17 2026)

- A mistake at 9, asked again under `mistakes-ask-again`: scripts written by hand started `build/debug/tests.exe` by its relative path, which Windows won't start; `tools/tests_program.py` already covered the tools. The user approved a hook.
- The `build-files` check now also reads a `.py` being written: one that uses `subprocess` and quotes a relative program path with `/` (`build/...`, or `.../x.exe`) is refused, unless that line makes it absolute (`abspath`, `resolve()`) or only prints it.
- Left out: backslash paths and bare names, which Windows does start; a script run inline (`python -c`), not written to a file.
- Found while committing: a held commit resent within 5 s is held again, since each hold marks 5 s; three resends were held before the mark was read. Waiting past 5 s works, as designed.
- Planted bugs caught: 1 of 1 (the full-path exemption turned off).

### `refuse-sed-in-place` (Dec 17 2026)

- A mistake at 9, asked again: a find-and-replace that changed nothing, or the wrong text, in silence, mostly `sed -i`. The user chose A, as recommended: the `commands` hook refuses `sed -i` (`-Ei`, `-i.bak`, `--in-place`) on any file in the repo; Edit refuses text it doesn't find exactly once, and the format and build-files hooks see what it writes. Weighed: B, the same plus `tools/replace.py` for many files at once, all or nothing, which would skip those hooks.
- A file outside the repo, the scratchpad's, may still be changed by `sed -i`; Git Bash's `/e/...` paths count as the drive's.
- The roadmap check's `sed -i … ROADMAP.md && git commit` case went: `sed -i` can't edit the roadmap now.
- The row split: its 7 `sed` and guessed-text cases moved to the fixed file; a script stopped halfway, 2, stays, its rule to find every old text before writing any file.
- The tests' first scratch path, under a user's home folder, was caught by the personal check at commit; they use `D:/scratch`.
- Planted bugs caught: 2 of 2 (`-i` not recognised; every path taken as outside the repo).

### `stash-list-not-discarding` (Dec 17 2026)

- The discarding check took every `git stash` for one that throws work away, so `git stash list` in a chain was refused, and the push after it held back once (found merging `relative-program-hook`). `list` and `show`, which only read, now pass.
- Seen failing first: the new test's two lines were refused before the fix.

### `mistake-fix-names` (Dec 17 2026)

- The user asked what keeps the mistake system working; the gap found that day: their Dec 16 answer for "a new rule never tried beside others" (`every-use-nameless`) was never written into its row, so the session-start check asked again. They chose both A and B, as recommended.
- A: the docs check fails when a ticked roadmap line `A mistake at N: …` ends in a branch no row of either mistake file names. Its first run found one: `run-option-examples`, whose row held the answer but not the branch.
- B: a rule in MISTAKES.md: before a row is asked again, search the build log and roadmap since its last answer for a fix already chosen.
- Left out: watching for "Decision needed: mistake at N" questions, as the Dec 16 answer came through a design question, which it wouldn't have seen.
- Planted bugs caught: 1 of 1 (a fix no row names passed).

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
