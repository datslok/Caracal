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
| [buildlog/phase-4-part-16.md](buildlog/phase-4-part-16.md) | 4, ownership and structs: `merge-needs-pass` to `empty-lists-stop`, Dec 24 to 25 |

---

## Phase 4: Ownership and structs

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

### `taking-out-of-lists` (Dec 27 2026)

- `xs.remove(1)` and `xs.remove(last)` (the user's own form, over `pop` and over `removeLast` with `removeAt`), before sorting, as it needs nothing from it. Until now a dead bullet could only leave its list by building a new one, copying every struct that held a list.
- Treated in the checker as a call with `mut xs`, not as a kind of `append`: it is the first method that changes a list and gives a value, so the first that can stand in the middle of a line.
- A first version refused `xs.remove(xs.remove(0))`, where a call, `xs.append(grow(xs))`, goes through: the list a method is called on is looked up again when it runs.
- The check of a position, now shared with `xs[i]`, first also read it, so every `xs[i]` read its position before its list. The random programs agreed with Python either way; the freeing tests told it.
- The parser looks two words back from a `(` for `.remove`, and with `f(last)` opening the file there were none: the compiler crashed. `lastIsAPositionOnlyInsideIndexBrackets`, older than the step, caught it, in the whole suite only.
- Blind reader (78,000 tokens): 58 cases, no silent wrong answer. Two differed, both `remove` on a value with no name, an error by a rule its packet left out (parameters.md), now in the topic file. It named what no test covered: several `last`s on one line have a test now.

### `lesson-remove` (Dec 27 2026)

- "Taking one out" in the lists lesson, the user's OK on the whole text. Its loop goes by position, as a loop over the list can't take from it, and shows why `i` stays where something was taken out.

### `names-by-name` (Dec 27 2026)

- Names go by name, positions by position, conflicts are errors: the user's choice, replacing their rule of Dec 3 that after one name all are named. It came from their asking why the quick `remove`'s `keepOrder` had to be named: that restriction was mine, against their rule that a name is optional.
- ChatGPT's answers, pasted by the user, gave the rule its simple form, found an example of mine wrong under its own option, and the reason against "no gaps", that writing out a default would change whether a call is allowed. The principle both then praised, "we don't babysit", had been the user's rule since Dec 21, and I hadn't looked.
- The one hard part was a struct built by lent fields: gathering them into their part moves what stands after them, so an unnamed argument now carries the place it was written in.
- `unnamed-after-named` is gone, `print`'s too: an option may stand anywhere, as it is reached only by its name.
- Planted bugs caught: 6 of 6.
- Blind reader (88,000 tokens with its look at the tests): 56 cases, no silent wrong answer. Four differed, none by the rule: three used the keyword `by` as a name, one a default its blank doesn't allow. What the rule left unsaid is now under "As built" in its topic file. Its cases that no test covered, 13 of them, are tests now, its predictions the expected answers.
- A build after taking a message kind out redid most of the compiler, and with `--quiet` its bar stood at 99% for minutes.

### `window-names` (Dec 27 2026)

- With no `--name`, the progress window names a run by its command, "Build" for ninja and cmake (the user's choice). The names are the hooks', now in one file for both, `tools/run_names.py`. A name made up for one run starts a bar that knows nothing of earlier runs, and `build/runs` held 46 names.
- `ninja --quiet` is refused, not only advised against: it was Claude's own habit that hid the count. The `add-test` skill's lines, which give no name, needed no change: they now get the right one.
- Planted bugs caught: 8 of 8, one only after its test was made stronger: a script named after Python's `-c` was hidden behind another word.

### `trace-unbuilt-examples` (Dec 27 2026)

- The fix for the mistake "a claim reasoned, not measured", at 8, the user's yes: `plan-change` has each example marked "not built yet" worked through by its own option's rule, as the compiler can't run it. No script can check this one, so it rests on Claude following the skill.

### `quick-remove` (Dec 28 2026)

- `xs.remove(i, keepOrder = false)`, the user's choice over a method of its own and over writing it by hand; the go in the same message.
- Measured on the laptop, bullets of six f64s, the first one taken out and appended again 50,000 times: with the order kept 0.85, 7.6 and 81 us each for 1,000, 10,000 and 100,000 of them; the quick way under 0.1 us for all three, lost in the run's own noise.
- `keepOrder` is an ordinary bool, not a word the compiler must see written: a known one makes one way only, another a branch.
- The suggestion for a misspelt option was `print`'s own; both now share it.
- Planted bugs caught: 6 of 6.
- Blind reader (101,000 tokens with its look at the tests): 60 cases, none differed; three it left open. Its cases no test covered are tests now, first a name still looking at the row that moves into the gap.
- Mixing it into the random programs moved every later pick, and a tool's test found one shape no more: it comes about 4 times in 1,000 programs, with or without this. It looks at 2,000 now.

### `remove-by-test` (Dec 28 2026)

- `xs.removeWhere(x => x < 0)`, the user's own name, over `remove` with a condition, `removeAll`, `removeEvery`, `removeEach` and `keepOnly`. It gives back what it took out, the user's choice: what you remove you can see, whatever its size or kind.
- One pass, written into the body that calls it, every element moved and none copied. On a line of its own no list is made of what went.
- Measured on the laptop, half of n six-field structs taken out: a loop with `remove(i)` 0.26 ms, 26 ms and 2.0 s for 1,000, 10,000 and 100,000 of them; `removeWhere` on its own line 0.4, 17 and 151 us, near the run's own noise; with the answer kept 63 us, 57 us and 3.5 ms.
- Found while building: a condition can't look at any list, nor at a struct holding one, as no unnamed function can keep one yet. That also refuses the list being changed, which must stay refused once they can.
- `filter` and `retain` are told to ask the opposite, with no fix: "did you mean `removeWhere`" would have taken out the wrong ones.
- Mixing it into the random programs made a rare shape of ordered lists rarer still, and the tool's test missed it; the test now looks for it across all the makers. 1,000 programs agree with Python.
- Planted bugs caught: 9 of 9.
- Blind reader (111,000 tokens with its look at the tests): 58 cases, no silent wrong answer. Four differed, none by the rule: a warning beside the right output, `test` used as a name, and two conditions looking at a list or a struct holding one. Its cases no test covered are tests now; one, a name still looking into the list, guards a line of the code no test had.

### `roadmap-looking-functions` (Dec 28 2026)

- A step of its own, right before sorting, for an unnamed function that looks at a list: the user's yes, after `removeWhere` met it. The roadmap only had the half where the function owns the list.

### `everyday-lists-phase` (Dec 28 2026)

- Phase 4 ends at the particle box and its benchmark. What was still open in it, lists, functions as values, `abs`, `min`, `max` and random numbers, is phase 5, the user's choice; the old phases 5 to 12 are now 6 to 13. Older entries here and finished steps keep the numbers of their day.
- The phase kept growing, and a rough box of 1,001 particles showed that it needs none of those: it ran on what is built, 1,000 steps in 0.26 s with its compiling (laptop), nothing leaked. This gives up two earlier choices of the user's, random numbers (Dec 12) and `abs` (Dec 15) before the box.
- Before the bugs, not after: their hunt then covers the new features too, and sorting comes sooner. Against it: the known bugs wait longer, mostly refusals and unclear messages in rare programs.

### `ideal-gas` (Dec 28 2026)

- Phase 4's milestone, `examples/ideal_gas.car`: a thousand particles in a flat box, nothing leaked. The user's idea was to see whether they follow an ideal gas's predictions.
- The pressure is measured from the momentum the walls get and set beside `N k T / A`, for a gas, half its area, twice its particles and twice its speed. The four differ from the law by 0.17%, 0.004%, 0.08% and 0.10%, over 20 units of time.
- The four gases, 10 million particle steps, take 0.26 s with their compiling (laptop).
- The particles never meet, so their speeds stay as they started, even from half to one and a half times the one given, not Maxwell and Boltzmann's: the law needs only the mean of v². Collisions are phase 5's milestone.
- No random numbers yet: places and directions come from the decimals of i√2, i√3, i√5 and i√7.
- The test adds its checks to the example's end, so it looks at each particle, not only at the table.
- Planted bugs caught: 5 of 5, in the example itself.

### `particle-box-benchmark` (Dec 28 2026)

- The particle box is level with C++: 1.4 ns a particle's step, as Clang and GCC (laptop, best of 7 rounds). numpy takes 18 times that, plain Python 290 times.
- A rough trial had said 23 and 370 times: one run each of Python, its program less tidy, and starting it counted.
- Looked at beside it, rough: without the running sum of what the walls receive, all three are about 25% faster and still level; by index, with its checks, level too; `x86-64-v3` instead of `v2` changes nothing.
- One run of four had every program about 1.6 times slower, the ratios as before, so the ratios are what to compare.
- The first check of answers, pressure and temperature, missed a planted bug: a particle mirrored to the wrong place hardly shows in them. The sum of all places joined them.
- Planted bugs caught: 6 of 6, after that one.

### `examples-newer-features` (Dec 28 2026)

- `membrane.car` is a list of rows, not one long list with its positions worked out by hand, and names the rows it reads and the one it changes (the user's choice). Before it's timed, as the C++ and Python versions will copy it.
- The whole program takes 0.61 s, where the long list took 0.75 and `u[j][i]` written out each time 0.71 (laptop, best of 5). Why wasn't looked at.
- The same errors but for one last digit of ten, the terms being added in another order.
- Tried and left out: its results as one aligned table, as every column gets the same decimals and the size read `32.0000000000`.
- `fib.car` has its `if` on one line.

### `remade-examples` (Dec 28 2026)

- Seven of the nine examples written again from scratch, as the user asked whether changing single lines was how they'd be written today. For the two slits it wasn't. `fib.car` and `ideal_gas.car` stay.
- Each prints exactly what the old one did, every digit, and leaks nothing.
- `interference.car` solves one line of points at a time, a row where it lies or a column copied out and back, where four lists went through every function with a start and a stride. 190 lines are 162.
- It is slower, 4.0 s against 3.3 (laptop, best of 4). Room reserved for its lists gives back about half, 3.7 s, and was left out for the reader's sake; the rest wasn't looked at.
- A struct holding the four lists was tried first: shorter calls, the same program otherwise, as quick as the old one.
- Its `movie` switch, off by default, printed every tenth frame as rows of numbers. Gone (the user's yes): plotting will show the wave.
- `membrane.car` does one step a round, then `old, u = u, old`: 0.53 s against 0.58.

### `benchmark-examples` (Dec 28 2026)

- The tool times several examples, not the box alone: the thrown ball is level with C++, 0.76 ns a step; the drum loses, 1.9 ns a point where Clang takes 0.38 of that and GCC 0.54 (laptop, best of 7 rounds).
- The drum's gap is most likely the index checks: C++ with its library's checks on took 0.55 s, Caracal 0.57, C++ without them 0.24, and without vectorising 0.35 (rough trial).
- The same trial for the rest, not in the tool yet, C++ the quicker of Clang and GCC: `sin` 3.4 times quicker in C++, `planets` 5, `fib` 2.8; the circle's area and the interference level; `bounce` 2.7 times quicker in Caracal.
- `planets` loses by its exact cube alone: 0.89 s, 0.17 with `fastPower`, C++ 0.18 with `r * r * r` and 0.73 with `std::pow`.
- The trial gave C++ the ball's steps a second while running, and it took twice Caracal's time, dividing by a number it didn't know; so C++ is now built for each size, as Caracal is.
- Planted bugs caught: 8 of 8.

### `benchmark-rest` (Dec 28 2026)

- All ten rows, Caracal's time and then Clang's and GCC's against it (laptop, best of 7 rounds): the box 1.4 ns, 0.97 and 1.0; the ball 0.70, 0.99 and 1.1; the drum 1.8, 0.38 and 0.54; two slits 51, 1.0 and 0.97; planets 25, 0.18 and 0.17; with `fastPower` 4.7, 0.99 and 0.94; a circle's area 2.0, 1.0 and 1.0; under a sine 17, 0.30 and 0.29; bouncing balls 75, 2.6 and 2.6; Fibonacci 1.1, 0.65 and 0.38.
- numpy is quicker than Caracal at the sine alone, 0.89; else 4.3 to 18 times slower. Python takes 7 times as long at the sine, 28 to 540 elsewhere.
- Why the sine, Fibonacci and the bouncing balls differ wasn't looked at: likely the correct rounding, the overflow checks, and Windows' `malloc` against our allocator.
- C++ has its own `Complex` for the slits, as the example does: with `std::complex` it took 1.5 times as long (rough trial).
- The slits' first check of answers counted next to nothing as equal, for the error after running time backwards, and missed a planted bug: after 2 steps the wall shows only in tiny numbers. Now all are compared strictly, and that error only as small or not.
- Planted bugs caught: 12 of 12, after that one.
- The suite failed once: `interference.car`, rewritten the same day, takes 6.7 s under `caracal run`, 4.3 without the checked heap (laptop), and passed the 10 s its test gave each example, tests running beside it. The test now gives 30, so the suite's own limit decides.

### `powers-not-nearest` (Dec 28 2026)

- Docs only: why three rows of the benchmark differ, tested, and what was found on the way, decimal powers that miss the nearest (POWERS.md, §8).
- Bouncing balls: a list's first room is 64 bytes, so 2 blocks a ball where C++ makes 5; C++ with one block of 16 takes 92 ns, Caracal 109, C++ as it is 283.
- Fibonacci, ns a call: Caracal 1.67; Clang 1.10, with overflow checks 2.02; GCC 0.65, with them 0.76.

### `nearest-powers` (Dec 28 2026)

- The research and its trial: LLVM's newest `pow` missed the nearest on none of 14 kinds of number, up to a million each, against MPFR (signalling `nan`s aside); no release has it. A small whole power of our own, two decimals, halves the planets' time ([POWERS.md](research/POWERS.md) §9).
- Found by the trial's "any bits": ours gives `-inf` for `2.5^1e30`, not only a last digit off.
- LLVM's maths headers now come from its `main`, pinned. The new tests failed on the old ones first: 244 of 1,947 hard powers, 1 `f32` power, `sin(1.4e-307)`, `2.5^1e30`; all pass now.
- The tests' answers use no maths library, so nothing outside joins the build; checked once against MPFR, all alike.
- Planted bugs caught: 5 of 5, in the parts the old maths got right: both cosines, the `f32` sine and cube, and the script.
