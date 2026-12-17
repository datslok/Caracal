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

---

## Phase 4: Ownership and structs

### `nothing-on-first-lines` (Dec 16 2026)

- `greet() -> nothing :=`, or left out: the user's choice, as `-> f64` may be written or left out.
- Found while asking: a function giving nothing couldn't call itself, unless a bare `return` stood above the call; the message said to write a type that couldn't be written. A block with no `return` of a value now gives nothing from its text, looked at only when it calls itself.
- First thought of as writing `-> nothing` for every such block, but a body ending in a forgotten `return`, `x * 2` alone, would then get a second message at each call.
- Left for the user: `start(fuel) -> nothing := launch(fuel)`, refused until decided.
- Planted bugs caught: 7 of 7.

### `drop-answers-on-one-line` (Dec 16 2026)

- `start(fuel) -> nothing := launch(fuel)` drops the answer: the user's choice. C# has this very rule, for calls only.
- Small: such a body goes through the check of a line alone.
- Found: the old message's help, "put it on a line of its own below", was wrong. One indented line below `:=` is the same one-line body, so it met the same error. The question to the user showed that block as the way out too.
- Tried by a script: 29 bodies, each on one line and in a block, both taken or both refused every time.
- Planted bugs caught: 3 of 3, the last only once its test built a struct whose `T` takes a written number.

### `run-option-examples` (Dec 16 2026)

- A line in the `plan-change` skill: each option's example goes through the compiler before the question is sent. The user's choice, at the third claim never run. Not a hook: many examples show what isn't built yet, so a script can't tell a mistake from a plan.

### `random-nothing-types` (Dec 16 2026)

- The random programs give named and unnamed functions to types like `f: List[i64] -> nothing` and `f: (keep Ship, i64) -> nothing`, and drop answers on first lines, each said or left out by a coin. `keep` had never been in them; now lists and ships are handed over, changed, stored and given back.
- Found by the first 150 programs: `ship => pointsOf(ship)` refused where nothing is asked, as its answer "may lie in a list that ends". Such a function now says `-> nothing` in silence.
- Found while narrowing that down, worse and in `main` since Dec 14: `print(longer(made()[0], [1]))`, a row of a list with no name given to a function that may give it back, was freed twice. A part of a struct with no name was right all along. The random programs had no nameless rows either; now they do, and catch it.
- A program accepted before is now refused, rightly: `f(xs) := longer(made()[0], xs)` gave back a row of a list that ends with `f`, and printed freed memory.
- The plant tool called failed random programs "CRASHED", checked by hand until now; it takes them as a catch.
- Planted bugs caught: 6 of 6, four of them by the random programs, both bugs above among them. 6000 programs print what Python prints.

### `every-use-nameless` (Dec 16 2026)

- `made()[0]` and `madeShip().points`, parts of values with no name, join the test of every two uses on one line: the user's choice, after such a row was freed twice. 7326 cases, up from 4790.
- No new bug: the compiler agreed with the rulebook on every case, the first time.
- The two places alone couldn't have caught that bug: it needs a function that may give back what it was given, and the table had none. `either(first, a, b)` is now a line of its own, its answer used at once or named.
- Planted bugs caught: 3 of 3, that bug among them, by the new line only.

### `keep-small-values` (Dec 16 2026)

- `keep p: Particle` is allowed whether `Particle` holds a list or not: the user's choice, as you can't always know in advance. A small one is copied.
- Mostly taking a refusal out: `keep x: T` already copied a number, so the rest of the path was there.
- One rule had to follow: a function keeping a small value fits where a function's type only lends it, as it takes nothing. Interfaces did this already; functions' types refused it, for a `keep x: T` given a number too.
- The help for a function keeping a list and a number, `f: (keep List[f64], i64) -> i64`, names only the list.
- Research: structs in LLVM moved from OWNERSHIP.md, over its budget, to STRUCTS_IN_LLVM.md, unchanged.
- Planted bugs caught: 4 of 4.

### `research-keep-self` (Dec 16 2026)

- How Swift, Rust and Mojo let a method take its own value, for the decision on `keep self` (OWNERSHIP.md, section 1). Asked, not yet answered.

### `decision-hook` (Dec 17 2026)

- A mistake at 3: an option worse in every case offered (last, "no" to `keep self`). CLAUDE.md rule 1 already said so and was broken anyway, so a line in a skill alone would not do: nothing made the skill load.
- The `decisions` Stop hook reads the session's transcript: the last reply's text (Claude Code's `last_assistant_message` when given) and whether a `Skill` call or a typed `/plan-change` loaded the skill. It stops once (`stop_hook_active` lets the next stop through), so it never loops.
- Checked on this session's real transcript: it passes, as `plan-change` was loaded.
- Planted bugs caught: 1 of 1 (the skill never asked for: 3 tests failed).

### `stall-record` (Dec 17 2026)

- The stall seen three times: `aListNamedInNestedIfsIsFreedOnce`'s files in `caracal_helpers/1` showed both builds and the plain run done by 08:21:56.981, and the optimised program's output file opened at 56.982 and left empty. Its own 4 s limit never fired, so the wait was outside it: Windows starting the program, or the kill's wait with no limit.
- No crash report and no Defender event then; 240 programs started 8 at a time, half never seen before, took 46 ms at most. So the cause can't be seen yet, and the next stall now says which wait it was.
- `driver::ProgramStart::onWait` tells each wait; the tests record it in `step.txt`, which the run reads for a `TIMED OUT` line.
- `commandInterpreter()` moved to `tests/process_helpers.h` for `misbehavingWait`.
- Planted bugs caught: 7 of 7.

### `warm-up-caracal` (Dec 17 2026)

- The first suite run after `stall-record`'s rebuild timed out 8 tests, all "waiting for: caracal.exe to end", started within 1.5 s. A copy of `caracal.exe` with 64 bytes appended, so never seen, run 8 at once: 3.84 s the first time, 0.02 s the next, three times out of three.
- `tests.exe` now runs registered set-ups before its helpers; the one there runs `caracal.exe --version`.
- Checked the real way: 64 bytes appended to the release `caracal.exe`, then the whole suite: 1222 tests, none timed out.
- Planted bugs caught: 1 of 1.

### `keep-self` (Dec 17 2026)

- `scrap(keep self)`, the user's go: `self` was already the first parameter, so it was mostly taking out the refusal; calls, moves, interfaces and blanks needed nothing new.
- Two messages followed: storing `self` without `keep` said "keeping it isn't built yet", now "write `keep self`"; an interface lending `self` helped "ask for `keep self: ThisType`", now "ask for `keep self`".
- The random programs' ships have `scrap` and `dock`, used up from a variable, a copy, the fleet and a new ship.
- parameters.md went over its 20 KB: what was weighed for where `mut` and `keep` go moved to OWNERSHIP.md, and a message quoted twice became a reference.
- Planted bugs caught: 5 of 5; Python's `dock` plant only by 1 random program of 1000, as a docked ship's rows are often empty.

### `decide-mut-in-function-types` (Dec 17 2026)

- `step: mut List[f64] -> nothing` allowed (the user's A): a stepper written as a direct call is; the other way, `keep` and `ps = step(ps)`, ran today but is longer.
- The docs' old-form check read the decision's own example as `x: mut T`: it knew only `keep` could be a function type's own. Its test failed first, then it passed.
- Research: Swift's `(inout T) -> U` checked (SE-0031); how Mojo writes `mut` inside a `def(...)` type not found.

### `decide-look-fits-mut` (Dec 17 2026)

- A function that only looks fits where `mut` is asked (the user's A), as with `keep`; their reason: `mut` is a permission, not a duty.

### `mut-in-function-types` (Dec 17 2026)

- `step: mut List[f64] -> nothing` built: the type holds which inputs say `mut` (`BuiltType::muts`), beside `keep`'s; a looking function fits, a changing one fits only there, an unnamed one changes what the type says.
- A call through `step` leaves its argument the place it names, so the named-call checks apply unchanged: a parameter that can't change, a value that is no place, the overlap rule.
- Surprise: the checker read `step: mut …` as the old `x: mut T` form, `step` itself `mut`; `keep` had the same hole, harmless as keeping a function value only copies it. The parser's `isFunctionType` is now shared with the checker.
- Surprise: a stand-in's inputs have no names, so the overlap message read `if` (the empty name); they are now "its first input", and the stand-in has the parameter's name, `f`.
- Two older messages improved: "`bump` changes `x`, which is only lent to it", with the help writing `mut` in the type.
- The random programs write it: `stepOne`, `stepAll` (over a grid's rows, `for row in mut rows`), `stepWith` and the ship's `fly`, given `bump` or `grow` (changing), `tell` or `pointsOf` (looking) and unnamed changers, `xs => xs.append(3)`. No bug found: 1000 programs print what Python prints.
- Its test first missed cases by chance at 200 programs a maker; it now reads 500, about 5 s more.
- Planted bugs caught: 7 of 7 by the tests; of 4 more, the random programs caught 3 (an unnamed function not changing, the argument copied, a named changer refused). The 4th, a stand-in's input not `mut`, changes only a message: the message tests caught it.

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
