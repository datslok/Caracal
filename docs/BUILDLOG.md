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
| [buildlog/phase-4-part-13.md](buildlog/phase-4-part-13.md) | 4, ownership and structs: `numbers-given-back` to `names-keep-their-value`, Dec 21 |
| [buildlog/phase-4-part-14.md](buildlog/phase-4-part-14.md) | 4, ownership and structs: `measure-same-element` to `typed-looks`, Dec 22 |
| [buildlog/phase-4-part-15.md](buildlog/phase-4-part-15.md) | 4, ownership and structs: `typed-slice-names` to `typed-looks`, the word built, Dec 23 |

---

## Phase 4: Ownership and structs

### `merge-needs-pass`, only files the suite passed on reach `main` (Dec 25 2026)

- **Why:** the merge hook only waited for a run to end, so a run that failed, was stopped, was too old or never sent let a merge through; an outside review saw it.
- **Git's hooks, not Claude Code's:** those read the command typed, and can't know what a merge will hold once `main` has moved; tried first in a throwaway repo.
- **The order turned round** when `main` moved: tested on the branch before the merge, as Rust's bors does, not on `main` after.

### `suite-tells-skips`, a skipped part is told from a passed one (Dec 25 2026)

- **Why:** an outside review found that `--times`, `--at-once 4` and `--no-bar` left the random programs out, as `--timeout 30` had until Dec 22, and that a run of them not needed still read "Passed: ... Random programs".
- The suite now decides whether they are needed; their script did, and its exit code of 0 couldn't say so.
- **Changed on purpose:** on a docs-only branch `--times` ran the whole suite; now the docs check alone, and `-Anyway` runs every part.

### `random-slices`, the random programs write slices (from Dec 24 2026)

- **Rows and ships:** until then no program wrote `x[1 .. 3]` itself, only slices of numbers that four functions gave back. Now slices of `g`, `h`, `fleet` and a ship's `rows` are written into, traded, looped over with `mut`, and copied and grown. No compiler bug found in 1000 programs.
- Two slips of the tool's own: slice lines behind an `if` almost never ran for the fleet, and one line drew its random number once per language, so 53 programs "failed".
- The tool's tests make each program once and share it, 19 s to 13 s; a pattern of one ran on across lines and is held to one.
- Planted bugs caught: 3 of 3.
- **Numbers:** slices of lists, of a grid's rows and of a ship's points, read, looped over, filled, overwritten, shifted onto themselves, traded and copied to grow. Their ends are left out or not, `..` or with `<`, counted from the back, or from `n`; the slices of rows got the same ends, but for those from the back. No compiler bug found in 1200 programs.
- Each statement uses three slices in a row: with one, some uses came 0 times in 500 programs.
- A trade that did nothing looked like a compiler bug: `caracal.exe` still held a planted one, as `plant.py` rebuilt nothing after plants tried only on the random programs. It now rebuilds what may hold one.
- Planted bugs caught: 3 of 3, after one that changed only an error message's text was moved to the code it was meant for.
- **Named and given to functions:** slices of numbers, rows and ships, with a type or without, to change or only to look, picked by an `if` in one line or in its branches, and given to five functions, two slices of one list in a call too. No compiler bug found in 700 programs.
- One slip of the tool's own: a name an `if` picked was given beside a list it might be part of, which Caracal rightly stops.
- New kinds of statement made the older ones rarer, and a test saw two gone: each program got one or two statements more.
- Not written yet: a slice given through a function's type or an interface that says `mut slice`.
- Planted bugs caught: 3 of 3.

### `comparing-lists-research` (Dec 24 2026)

- How other languages compare whole lists and each element, saved before the decision, which the user put off to a new session ([research](research/COMPARING_LISTS.md)).

### `comparing-lists-decided` (Dec 24 2026)

- `xs == ys` is one answer for the whole list, the user's choice: `==` is a test, not an operation. Nothing built yet; how each element is tested is the next decision ([comparisons](design/comparisons.md)).

### `each-element` (Dec 24 2026)

- `each xs > 0` tests each element, the user's choice over the dot, `.>`; it covers one test, and more needs brackets, by the rules already there ([comparisons](design/comparisons.md)). Nothing built yet.
- `each` was called free to use before a search found it as a function's name in lesson 12 and in tests; it becomes a keyword and they are renamed, a step of its own.

### `each-keyword` (Dec 24 2026)

- `each` is a keyword before its tests are built, as every decided word is ([names](design/names.md)): used as a name it is told so, and `each xs > 0` says it isn't built yet.
- Lesson 12's function `each` is `callOnAll`, the user's yes: `forEach` would stand beside `for` and `each` as a third thing.
- In the tests it is `call` or `item`, four letters too, so no column in an expected message moved.
- Planted bugs caught: 2 of 2.

### `phase-6-name` (Dec 24 2026)

- Phase 6, "Arrays", is "Maths on whole lists, and grids", the user's choice: the list is the maths array, so the old name read as a second type.
- Building `each xs > 0` moved there from phase 4: phase 4 holds lists, phase 6 calculates with them. `xs == ys` stays in phase 4.

### `session-end-each` (Dec 24 2026)

- Session's end: calling `each` free to use before searching for it as a name joins MISTAKES.md; Rust's `==` on its vectors is listed to be checked.

### `phase-6-moves` (Dec 24 2026)

- Two more go from phase 4 to phase 6, the user's choice: building decimal ranges, `0.0 .. 1.0 by 0.1`, beside the range by its number of points, and `min` and `max` of a list, beside `sum`. `min(a, b)` and its `nan` stay in phase 4.
- Comparing, searching, sorting and joining lists stay in phase 4: everyday use of a list, no maths on one.

### `every-part-smaller` (Dec 24 2026)

- `<` on tuples and lists asks every part, the user's choice against dictionary order, which was recommended: `==` already asks every part, dictionary order hides a ranking of the parts, and sorting needn't shape what `<` means.
- "Every part smaller" had been called maths' product order in tuples.md; that one lets parts tie if one is smaller. Both were weighed apart.
- The message "their order waits for sorting" stays until `<` is built.

### `lengths-that-differ` (Dec 24 2026)

- `<` between lists of different lengths stops the program, the user's choice: `==` has an answer there, `<` has none.

### `names-off` (Dec 24 2026)

- A function takes the names off a tuple, instead of one comparing two whatever their names: with `<` decided the same day, a comparing function would have covered one sign of six.
- It is a method, `b.values()`: as a built-in function `values` would be taken from every program, `examples/interference.car` among them.
- It takes off every name, however deep in tuples, the user's choice: the outer ones alone would leave a clash inside with nothing but rebuilding by hand.

### `list-equality-plan` (Dec 24 2026)

- The plan for building `==` on lists, saved for the next session ([research](research/COMPARING_LISTS.md)); making it turned up `(x, 1) == (0.1, 1)`, false with `x: f32 = 0.1`.

### `check-left-out-reasons` (Dec 24 2026)

- A line in the `plan-change` skill, the user's yes at a mistake's sixth time: the reason an option is left out is checked like an example, and so is what a term means. Worse than a wrong example, as the user never sees the option. Not a hook: a script sees that a program ran, not whether it was the one the claim was about.
- The user asked whether it changes any choice: no. Last session's messages show both claims were put right before they chose `b.values()` and "every part".

### `written-tuples-meet` (Dec 24 2026)

- `(x, 1) == (0.1, 1)` with `x: f32 = 0.1` was false without a word: a written tuple was made whole, its 0.1 an `f64`, before it met the other side. Each written part is now compared as it would be alone.
- Not as planned: giving the whole written tuple the other side's type would have made `(u, 1) == (300, 1)` an error, where `u == 300` is a warning. Part by part, both warn.
- The same cause, found by trying the forms beside it, and mended with it: a chain, `(x, 1) == (0.1, 1) == (x, 1)`; a u64's largest in a written tuple, refused; `(pair, 1) == (Pair(1, 2), 1)` with a `Pair[f64]`, refused; and without any tuple, `x == (if c then 0.1 else 0.2)`, false for an `f32`.
- Caught by its own test: a struct holding a list, moved into a written tuple that is now never made whole, was never freed. It goes to a nameless variable, as a part taken out of a nameless value does.

### `list-equality` (Dec 24 2026)

- `xs == ys` and `!=` on lists and slices of numbers and bools, as planned: a hidden function per pair of list types, made by the checker, so the elements go through the same `comparison` as two numbers alone.
- The lists pass what an argument only looked at does, so a list changed earlier on the line, one still waiting for its type and one with no name to free needed no rules of their own.
- Not in the plan: a chain, `xs == ys == grow(ys)`. A number's value is kept for the next comparison, but a list's is where its elements lie, which `grow` may move; the chain now goes on from `ys` itself, and the line is refused as `xs == grow(xs)` is.
- Found beside it and left (bug round): numbers an `if` picks inside a list, `xs == (if c then [0.1] else [0.2])`, are `f64`s beside a `List[f32]`, so never equal.
- Caught by the whole suite, not by the tests picked by name: refusing every tuple with a list anywhere in it also refused `(ship, 1) == (ship, 1)`, whose struct has its own `==`.

### `list-equality-inside` (Dec 24 2026)

- `==` and `!=` on lists of anything `==` compares, and lists inside structs and tuples. The hidden function already compared its elements as any two values are, so what was new is written lists and what is told.
- A written list's numbers take their type place by place. Taking or leaving the other side's type whole would have made `[(0.1, 1), (0.2, 300)]` beside a `List[(f32, u8)]` all `f64` and `i64`: one 300, and every 0.1 silently unequal.
- An older bug found while planning, fixed here as the step builds on it: with an `==` or `<` by hand on a struct holding a list, `p == grow(p)` compared the list's old memory, and printed `true` for lists of 52 and 1. It is refused now, as it was for lists alone.
- An `==` by hand comparing lists of ever bigger pairs would have kept the compiler making copies without end, as the hidden function between two copies hid who asked. It carries that on, and stops at 128.
- Planted bugs: 6 of 6.
- The user's choice at the mistake's 13th time: operators by hand join the every-use tables, which had calls, methods and function values but no operator. Weighed: only this bug's own tests, so the next gap waits to be stumbled on.

### `every-use-operators` (Dec 24 2026)

- Operators by hand in the every-use tables, 8 tests: the compiler was right in every case. The six comparisons in one test took 9.3 s alone and passed 10 s beside others, so they are three tests, by operator. Planted bugs: 3 of 3, the bug of Dec 24 itself caught by all three.
- Trying what the tables leave out, `+=` and chains, once by hand found an older bug: `s += eat(s)` adds to an emptied `s`, as a `+=` never notes that it reads its left side. On the roadmap, not fixed here.

### `plus-equal-kept` (Dec 24 2026)

- A `+=` on a value holding a list never counted as reading it: `assign` dropped that use for every assignment, right for `=` alone. So `s += eat(s)`, and wider than first seen, `r := s` then `s += t`, added to an emptied `s`. Both are told now.
- The tables were slower than expected (the user's question). Measured: no fault of the checker's, 97% is LLVM at `-O2`, about 10 ms a case of any kind. The comparison test had about 470 programs in one test; the guess that `<=` runs two operators was wrong.
- Planted bugs: 2 of 2.

### `list-equality-blocks` (Dec 24 2026)

- `==` on lists timed beside C++: level for decimals, up to 2.3 times slower for `i64`, 7 for `u8`. Lists of one number type now go a block at a time ([numbers](research/COMPARING_LISTS.md)): 1000 elements 1.25 to 3.5 times faster than C++.
- The plan was bytes, as Rust does. A trial showed blocks nearly as good or better, and right for decimals too, so the user was asked again.
- The first version made short lists up to twice as slow, and lists differing at once 5 ns slower, where the user had been told about 1. Found by timing just those; now the first pair is compared alone, and fewer than 16 elements go one by one.
- A guess that didn't hold: index checks stopping LLVM's vector code. The C++ trial with them added was as fast.

### `random-list-equality` (Dec 24 2026)

- The random programs compare lists, slices, and ships, tuples and stacks holding lists: 1000 programs, no compiler bug found. Planted bugs: 3 of 3, one of them a comparison that frees what it only looks at (40 of 150 programs).
- A fourth plant, the parameters' role changed, was missed: the role decides messages only, and `Function::keeps` who frees.
- Two gaps found, refused rather than wrong, both in the bug round: `alike(xs, [])` and `k == Stack()` say the empty one's type is unknown.
- A plant that didn't compile was reported as caught, as the random programs' own failed build is an exit code of 1; in the bug round.

### `lesson-comparing-lists` (Dec 24 2026)

- The Lists page has a section on `==` and `!=`, a quiz beside its answer key, its text approved by the user. The README and the cheat sheet already said that lists compare whole.

### `values-into-lists` (Dec 24 2026)

- Decided, not built: `b.values()` drops the names of tuples in a list inside the tuple too, for the reason it goes into tuples inside tuples.

### `tuple-values` (Dec 24 2026)

- `b.values()` built as a look a call gave back, with no new instruction. A written `-> look` goes by types, so names had to stop counting there, or a caller could free what it still looked at.
- Planted bugs: 6 of 6, one missed first: no test had a call of itself before the `return` that gives back its tuple.

### `values-help` (Dec 24 2026)

- The error for `p == b` with other part names tells of `b.values()`, the user's yes to the plan. Not where the same names stand in another order, nor on two lists, which have no `.values()`.
- Found while writing the tests: `s + s.values()` would ask only the last `s`, so such a side takes brackets; and a part called `values` hides the method, so the other side takes it, or there is no help.
- Planted bugs caught: 5 of 5.

### `no-always-done` (Dec 24 2026)

- The user's rule, after Grace Hopper: "we have always done it this way" is never a good reason. In DESIGN.md, and one line in CLAUDE.md, whose Status line lost its pointers to the design and the roadmap, said again under "Docs".

### `empty-lists-stop` (Dec 24 2026)

- Decided, not built: `<` and the other three between two empty lists stop the program, the user's choice over true, which I had recommended: without values there is nothing to be smaller. The same reason as for different lengths, which I had missed.

### `tuple-order` (Dec 24 2026)

- Decided first: a row that can't be compared stops the program whatever the rows before it say, the user's choice: a right answer for the wrong reason invites quirks. They gave the go for the plan, a substep at a time.
- `<`, `<=`, `>` and `>=` on tuples built, by the code `==` had; new is only finding a part with no order before anything is compared, so that the message names it and the help isn't offered where it can't work.
- "Their order waits for sorting" is gone with its kind of message.
- Planted bugs caught: 5 of 5.
- The table of every operation on every type still wanted `<` on tuples refused, found by the whole suite: it now checks their answers, and that `Ordered` refuses them.

### `list-order` (Dec 24 2026)

- `<`, `<=`, `>` and `>=` on lists and slices of numbers built, by the function per pair of types `==` had, now one per sign too.
- The lengths are asked where the comparison is written, not in that shared function, as the message names both sides: "`xs` has 2 elements, but `ys` has 3". Two checks a comparison, whatever the lists' length.
- Lists of anything but numbers are refused as not built yet, structs with a `<` by hand too: the next substep, with its tests.
- Planted bugs caught: 6 of 6.

### `chain-lengths-first` (Dec 24 2026)

- Decided, not built: a chain of lists looks at every length first, the user's choice, for the reason they gave for a grid's rows. Seen only once `list-order` was built: a `high` of another length went unnoticed wherever `low < p` was false.

### `list-chains` (Dec 26 2026)

- A chain of lists by `<` looks at every length first, built: each side is worked out before the `and` that may skip comparing its elements.
- Found beside it: a chain of four sides, `a < b < c < d`, crashes the compiler, for numbers too, as the third side is worked out inside the first `and` and read outside it. Gone for lists by `<`, whose sides are no longer inside; the others are fixed next, in `long-chains`.
- Planted bugs caught: 5 of 5.

### `long-chains` (Dec 26 2026)

- Fixed: a chain of four sides or more crashed the compiler, for numbers, tuples and lists by `==`. Now each `and` stays open until the chain ends, as the parts of two tuples already did.
- Not in the bug round, at the user's word, as long as it stayed small: one function, `chainedComparison`, and a look at whether the chain goes on.
- Planted bugs caught: 3 of 3.

### `add-test-quotes` (Dec 26 2026)

- The `add-test` skill's description is quoted: a colon and a space inside it is an error in strict YAML. Claude read it all the same.

### `hook-counts` (Dec 26 2026)

- The user's ask: a page counting what each hook blocks, kept up by itself. Only on this computer, their choice, as the counts are about the workflow, not Caracal.
- Claude's hooks first; git's own, and the blocks found in the session logs, are the next two steps.
- The rules' checks, once joined by `or`, are lists of a name and a check now, so a block knows its rule.
- Windows' waiting lock tries once a second: eight answers at once took 7 s, so it is tried every 10 ms instead, 0.4 s for the whole test file.
- Planted bugs caught: 10 of 10.

### `older-blocks` (Dec 26 2026)

- What the hooks answered before they counted, read from Claude Code's session logs: 1535 blocks since Dec 1, and the reminders. Before git's hooks, as the oldest logs may go around Dec 31.
- The count told the user first, 246, was wrong: the quick script looked for the hook's file, which most lines don't name.
- Tried on a copy of the log first, which showed it, and three wordings since changed.
- Planted bugs caught: 5 of 5, one only once its test quoted a refusal in a failed command's output.

### `git-hook-counts` (Dec 26 2026)

- What git's hooks refuse is counted on the same page: personal details, the docs check, the recorded pass. One small function in the shell, `checked`, so the checks themselves know nothing of it.
- What a personal detail was is left out of the log, though git ignores it: a page shown to someone would show it.
- Planted bugs caught: 4 of 4.

### `list-order-inside` (Dec 27 2026)

- `<`, `<=`, `>` and `>=` on lists of lists, tuples and structs, and lists inside tuples, every row's length looked at first.
- A row's place is only known while running, so the function finding it gives the steps as numbers, and the message is put together where the comparison is written. A function per pair of types, not a loop per comparison: only the message costs code each time.
- A chain of tuples holding lists wasn't in the plan; the rule for lists, every length first, covers it, so it went in.
- Looking at the lengths moved out of `list_order.cpp` into a file of its own.
- Planted bugs caught: 10 of 10, one only once its test had two tuples with no name in common.

### `list-order-blocks` (Dec 27 2026)

- Timed first, with a C++ trial of blocks beside it: 1000 numbers by `<` 2 to 28 times faster in blocks, and short lists no worse than for `==` ([numbers](research/COMPARING_LISTS.md)). So the code `==` had takes the question, and moved to a file of its own.
- A function per number type, where `==` needs one per size: -1 is smaller than 1 only when read with its sign.
- The answers were tested before the change too, by the loop: only the test that no loop is left failed.
- Planted bugs caught: 6 of 6.

### `random-order` (Dec 27 2026)

- `<`, `<=`, `>` and `>=` in the random programs, on lists, grids, tuples and lists of ships, in chains and beside lists written in the line. 1000 programs agreed with Python twice over; no bug found.
- The ways an answer is used, printed, named, asked by an `if` or a loop, moved to a function `==` and `<` share.
- Written lists were missing at first, seen only when the compiler's code for them was read to plant a bug.
- Planted bugs caught: 4 of 5. A list written in a tuple made twice was missed: it prints the same, probably as both are freed.

### `lesson-list-order` (Dec 27 2026)

- `<` on whole lists as a part of lesson 9: boxes and their weight limits, then a fourth box with no limit.
- The README and the cheat sheet had `<` since `list-order-inside`; each claim was run and holds.

### `lists-maybe-empty` (Dec 27 2026)

- Decided, nothing to build: no function for lists that may be empty; `len(xs) == 0 or xs < ys` says it where it is wanted.

### `lesson-empty-lists` (Dec 27 2026)

- Lesson 9 shows the line for lists that may be empty, right where it says that two empty ones stop.

### `decide-sorting` (Dec 27 2026)

- Decided, not built: `xs.sort()` and `xs.sorted()`. Why one had a dot and the other not, the user's question, showed `len(xs)` had no reason either, so it becomes `xs.len()`.
- The rules on dots and brackets moved from structs.md, which was full, to calls.md, with the user's rule on what is a field.

### `len-method` (Dec 27 2026)

- `xs.len()`, a list's method beside `append` and `copy`; `len` is no built-in name any more, so a variable or a function may have it.
- `print(len)` crashed the compiler, the one built-in function `isValue` had forgotten; gone with the name.
- `len(xs)` is an unknown name with the fix written out, brackets kept round an `if` or an operator: `(if c then xs else ys).len()`.
- About 130 files respelled by a script, tests, lessons, examples and docs; research and older logs keep what they said then. The messages were compared before and after, spelling and columns aside: only `lenn` changed, now asking "did you mean `len`?".
- The random programs write `xs.len()` and work Python's `len(xs)` out from it (`python_lengths`); 1000 agreed.
- Planted bugs caught: 8 of 8, one only after a test was added: that asking a row's length reads it, so a waiting grid's type is settled.

### `check-claims-about-all` (Dec 27 2026)

- The mistake at 7, a claim never checked: `plan-change` now asks that a claim about all the options is run for each.

### `row-length-waits` (Dec 27 2026)

- `grid[0].len()` settled a waiting grid as whole numbers, so `for j in 0 ..< grid[0].len() do grid[0][j] = 2.5` was refused. Found by the user's ChatGPT reading the docs: "a use that needs no type works" (Dec 14) had been applied to the outermost list only, and a test of the same day held the wrong behaviour in place.
- A row's length, a row printed, and the same of a slice now leave the list waiting. Told apart from a read by the tree's shape, as changes already were.
- Found beside it, older and silent: `xs := [0, 0]`, `xs[0 ..][1] = 3`, `xs[0] = 2.5` printed `[2.5, 1.5e-323]`, the 3 stored as a whole number in a list of decimals. Every change through a slice did it, as nothing noted what lay behind the slice; now it settles the list, as `mut xs[0 ..]` did.
- The suite's table of every change to a struct caught a crash the picked tests missed: `w.ball.set(r)` while another list waits, its read already taken back.
- Left for later, told to the user: a list waiting through its slices too, so `xs[0 ..][1] = 2.5` works; an error until then, never a wrong number.

### `plan-blind-reader` (Dec 27 2026)

- Planned, not built: a fresh agent predicts from a design rule alone, then the compiler is compared ([plan](research/BLIND_READER.md)). From the user's MathBook, whose chapters get a newcomer's reading; made blind on ChatGPT's idea.
- A table for waiting lists beside it, as the reader may share the builder's blind spots.

### `blind-reader-trial` (Dec 27 2026)

- One of the two bugs foreseen, a row's length; the silent one through a slice missed ([the trial](research/BLIND_READER.md#the-trial)). So both the reader's skill and the table are worth making.
- Judged by running, not by reading its programs: the build log said every change through a slice had been silently wrong, which would have made its four slice programs catch the bug. On the old compiler, rebuilt for it, each was a plain error.
- Found beside it: an empty list or struct inside a tuple or a list doesn't wait, though the rule says "everything empty"; in the bug round.

### `blind-reader-skill` (Dec 27 2026)

- The skill, the reader's brief in a file of its own, and a script for what a hand gets wrong: cutting "As built" notes out of the rules, and keeping, running and comparing the predictions. The trial's report through it gives the trial's counts, in 2 s.
- **Tried as a test is, on the compiler with both bugs:** a second reader found the row's length again and missed the slice again, though its brief had been changed for just that. The brief wasn't tuned further, as the table is what covers pairs ([the second reading](research/BLIND_READER.md#the-second-reading)).
- Cutting every design topic, not only lists, showed a line the script missed, "In an interface, as built (...):", whose bullets stayed.
- The second reader indented each program whole, as the brief's words could be read so: the words are mended, and the script moves such programs back.
- Planted bugs caught: 6 of 6.

### `waiting-list-table` (Dec 27 2026)

- Tried by a throwaway script first, 186 cases, each also run with its type written: that twin became the table's answer for what is printed, so no number is worked out by hand and none comes from the waiting code.
- 258 cases, all as the rules say or on the list of known gaps. New gaps: a length or a print two steps in through a slice, and a row reached through a slice ([what it found](research/BLIND_READER.md#the-table)).
- The other tables' check took one line a case; now an answer may have several, as `print(grid[0])` is itself a use.
- A gap is expected to be refused, so one that starts to be taken is told before its numbers are looked at; taken off the list, they are compared.
- Planted bugs caught: 5 of 5. The fifth, the silent number through a slice as it was before `row-length-waits`, changes two files, which `plant.py` can't, so it was put back by hand: 37 cases wrong.

### `split-phase-4` (Dec 27 2026)

- Phase 4 ends at its milestone and benchmark, bugs are phase 5, and threads, `shared`, text and what followed are phase 6 (the user's choice): the particle box needs none of these, yet the bugs waited behind them all.
- The old phases 5 to 10 are now 7 to 12. Older entries here and finished steps keep the numbers of their day.
