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
| [buildlog/phase-4-part-17.md](buildlog/phase-4-part-17.md) | 4, ownership and structs: `tuple-order` to `trace-unbuilt-examples`, Dec 24 to 27 |

---

## Phase 4: Ownership and structs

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

### `small-whole-powers` (Dec 28 2026)

- `x^3` to `x^8` and `x^-2` to `x^-6` our own way, an `f32`'s to 128 either way: in a built program `x^3` takes 7.5 ns a round, not 18, an `f32`'s 4.0, not 10.5 ([SMALL_POWERS.md](research/SMALL_POWERS.md)).
- Found by the trial: an `f32` power too small even for an `f64` lost its sign, 0 for -0, as -0 less -0 is +0.
- Planted bugs caught: 6 of 6, one missed at first: the `f32`'s margin made far too small. Only 14 of a billion powers need it, so a search found them and they are a test.
- An `f64`'s margin has no such test: its hard numbers are too rare to search for, so it rests on the working in SMALL_POWERS.md.
- `fastPower(x, 3)` is now about 7 times faster than `x^3`, not 14.

### `planets-timed-again` (Dec 28 2026)

- Docs only. The planets take 14 ns a pair, not 25, and the cube is now right: C++ takes 0.36 (Clang) and 0.34 (GCC) of that, where it took 0.18 and 0.17. With `fastPower` 4.9 ns, level with C++.
- The whole table, for the README, in one run: Caracal's time, then Clang's and GCC's against it (laptop, best of 7 rounds): the box 1.6 ns, 1.00 and 1.0; the ball 0.77, 1.1 and 1.0; the drum 1.8, 0.39 and 0.55; two slits 53, 1.1 and 1.0; a circle's area 2.0, 1.00 and 1.0; under a sine 18, 0.28 and 0.28; bouncing balls 76, 2.7 and 2.7; Fibonacci 1.2, 0.67 and 0.40.
- numpy against Caracal: the box 17, the drum 9.3, two slits 5.0, the circle 5.7, the sine 0.93. Python: the box 300, the ball 200, the drum 95, two slits 32, planets 200, with `fastPower` 550, the circle 100, the sine 7.1, bouncing balls 58, Fibonacci 47.

### `why-cpp-is-quicker` (Dec 28 2026)

- Docs only: the reasons for the README's table, each tested by taking it away ([WHY_CPP_IS_QUICKER.md](research/WHY_CPP_IS_QUICKER.md)).
- The drum's index checks were thought to be the whole gap, and are about half of it. The rest: LLVM isn't told that writing a decimal can't change a list's address, so each row is looked up again at every point.
- Fibonacci: the overflow checks against Clang; GCC also copies `fib` into itself.

### `readme-table` (Dec 28 2026)

- Docs only: the README's table has all ten rows in place of the box alone, C++ the quicker of Clang and GCC, "level" within a tenth, and a reason for each win and loss.

### `session-end-dec-28` (Dec 28 2026)

- Docs only: a mistake counted, reasons called tested when only partly so, and one claim from memory listed to be checked.

### `checks-cost` (Dec 28 2026)

- Docs only. Every benchmark row timed with checks left out: only the drum (index checks) and Fibonacci (overflow checks) pay for them ([CHECKS_COST.md](research/CHECKS_COST.md)).
- In a small C++ copy of the drum's loop, the promise to LLVM and one test in front of the loop took it from 1.60 to 0.55 ns a point; each alone to 1.19 and 1.08.
- Corrected: nearly half the bouncing balls have 17 heights, not 16 (told by the user), so Caracal asks for memory two or three times and C++ five or six. Counting again showed the README's "a little quicker" for C++ with the length told was wrong too: it had been given room for 16. Given 17 it is 1.6 times quicker.

### `count-in-timed-program` (Dec 28 2026)

- Docs only: the mistake at 9, a claim reasoned and not measured. The user chose a rule: a number that explains a time is counted in the very program timed.

### `number-promise` (Dec 28 2026)

- LLVM is told that writing a number never changes a list's address or length ([number-promise.md](architecture/number-promise.md)). The drum is 9 to 17% quicker over five runs, every other row and the compile time as they were ([CHECKS_COST.md](research/CHECKS_COST.md)). In the README C++ goes from 2.6 to 2.3 times faster there.
- Less than the copy's quarter: three of the drum's four rows are still looked up at each point, as an index check stands before each. That is the next step's, so nothing was added for it here: with the checks left out in a trial, the drum took 0.82 ns, not 1.73. The first test asked for none in the drum's own loop, and was changed to loops where only the promise decides.
- Planted bugs caught: 4 of 4, two only after a new test. A struct holding numbers and a list, promised to be one of the two, went unnoticed, as replacing a struct frees its old list first, a call LLVM can't see into. Swapping two makes no call.
- Safe where a freed block comes back for another type, as the heap's functions are finished machine code to LLVM.

### `plan-snake` (Dec 28 2026)

- Docs only: the user wants something to play with soon, so snake comes before the rest of phase 4, not in phase 11 with the plots. Only the window was missing; the game's own rules ran at the first try.
- Their choice: the program has the loop, over a built-in `play(game)`, as nothing made only for games goes into Caracal ([window.md](design/window.md)).

### `window-research` (Dec 28 2026)

- Docs only: the rest of what snake's window needs from Windows, tried on a window never shown ([GAME_WINDOW.md](research/GAME_WINDOW.md)). A hidden window can be made, given a key and drawn, so no test has to pop one up.
- Found on the way: a window dragged, or a frame of several seconds, stops the program or gets it called not responding. Whether the window has a thread of its own is asked before it is built.

### `snake-window` (Dec 28 2026)

- `Window(480, 480)` opens a window, draws coloured squares, reads the arrow keys and space, and keeps a beat ([desktop-window.md](architecture/desktop-window.md)). `examples/snake.car` is the first game. The user wanted something playable first and the careful design with the plots, so its three steps were built in one go.
- The struct `Window` is Caracal code, `window.car`, over five functions of the runtime. Its shape ran in the compiler as it was before anything was built, so only the way down to Windows had to be added.
- Played by a script on a hidden window with real key messages: into a wall, started again, into another, closed. The rules alone, steering themselves, ate 22 times before the snake bit itself.
- Found on the way: a `const` can't be a tuple, so the game's colours are variables; `private` and a check's own text aren't built either, which `window.car` would use.

### `delete-guard-warning` (Dec 28 2026)

- A session starting on a PC without the user's delete guard says so ([hooks.md](architecture/hooks.md)). The guard, a hook for every project, is in the user's private `claude-setup` repo, not here, as the worst delete is outside a project and can start from any. Weighed: the guard in this repo, which needs no setup but guards Caracal alone.
- The session-start tests get user settings of their own, or their answer would hang on the PC they run on.

### `test-before-loop` (Dec 29 2026)

- Before an innermost loop the program asks whether all its index checks will pass, and runs a copy without them if so ([checks-ahead.md](architecture/checks-ahead.md)). A trial compiler came first: the drum from 1.60 to 0.77 ns a point, Clang's time ([CHECKS_COST.md](research/CHECKS_COST.md)).
- The trial knew only loops whose own end comes last. LLVM often moves the first check in front of a loop, and then a check comes last: found as the tests ask whether each loop was copied, not only whether it runs right.
- Such a test compares two builds, and those always differed, as a program holds its source's folder. Two older tests, that `optimize` and `processor` reach LLVM, could never fail for that reason. All now build in one folder (`programBytes`).
- Planted bugs caught: 6 of 6, two only after the tests were changed: a wrapped step and a first index past the end were each caught by another part of the question.
- 600 random loops, 412 of them stopping with an error, did the same with it on, off and with nothing copied: a script run once, not kept.
- Rows of a grid: a grid's four-neighbour loop went from 290 to 86 ms, matrices multiplied from 295 to 73, the whole drum program from 494 to 232. The trial left the rows' addresses to LLVM's own pass for moving things out of loops, run once more; the step now reads them ahead itself, as it already knows which are safe.
- Three of the new tests couldn't fail for the reason they named: the row's own check was asked first and already refused. The danger is a row whose check LLVM took out, as an `if` or `break` before it proves it; they are written so now, and the exact rules are tested on a loop in LLVM's own language.
- 530 random loops over uneven grids, a loop copied in 484 of the programs and 321 stopping with an error, did the same with it on and off. Planted bugs caught: 10 of 10.
- The benchmark again: the drum from 1.7 to 0.79 ns a point, from 2.3 times slower than C++ to level. The first run was timed with MSYS2's Python by mistake, quicker than Anaconda's and without numpy, and thrown away.

### `fast-maths-note` (Dec 29 2026)

- Docs only: a setting for faster, less exact maths was talked through and dropped for now ([powers.md](design/powers.md)). Nothing was built or timed for it.

### `struct-field-order` (Dec 29 2026)

- A struct's fields, and a tuple's parts, are sorted in memory where that makes it smaller ([field-order.md](architecture/field-order.md)). A million enemies of mixed fields, gone through in order: 5.5 to 4.1 ns each ([measured](research/STRUCTS_IN_LLVM.md)).
- Both orders were timed first, written by hand in Caracal, so the choice was made before the compiler changed. The one case made to be bad for sorting lost 11%.
- Lowering handed a part's written number straight to LLVM in 12 places; all now ask `Types`. The GPU and C will want their own order, which has one place to go.
- Planted bugs caught: 7 of 7.
- No blind reader: a program can't show where its fields lie, so there is nothing to predict.

### `no-overlap` (Dec 29 2026)

- LLVM is told that what a function is given by its address is reached no other way, `noalias` ([no-overlap.md](architecture/no-overlap.md)). Two structs changing each other: about twice as fast. Of seven other loops six are the same machine code as before; the benchmark's rows and compile time are level ([NO_OVERLAP.md](research/NO_OVERLAP.md)).
- A trial compiler came first and showed that the loop the step was waiting for, `u[order[k]][i]`, gains nothing from it: the promise stops at a list's address. Number types kept apart do that, 3.5 times as fast: a step of its own now.
- Dropped: each list's elements marked as its own, which gained nothing more and is false once two lists trade in a loop.
- One loop seemed 14% slower; its machine code was the same, and timed again it was level.
- The first test passed before the code: LLVM sees by itself that two elements of one list lie a whole number of structs apart. It takes them from two lists now.
- Planted bugs caught: 4 of 4. 3000 random programs right.
- No blind reader: no rule of the language changed.

### `mistake-suite-beside-commit` (Dec 29 2026)

- The user found a dead progress window. The record showed why: the suite had been sent beside a commit whose reminder asked for one more change, so it was stopped as its window opened. A step sent beside the one it needed, for the third time; they chose a hook ([hooks.md](architecture/hooks.md)) over a line in the `merge-branch` skill, which has to be remembered.
- The rule offered, "within 5 seconds of a commit", would have missed that very case: calls of one message run one after another, the suite's hook 6 s after the commit's. The hook reads in the session's file which calls share a message, so a suite sent by itself is never held.
- Tried live: a stand-in for the suite beside a commit was held. Sent again at once it was held a second time, by the mark a refusal leaves, so this hook leaves none.
- Its tests first failed beside any heavy run, as they would have in the suite: they no longer look at what really runs.
- Planted bugs caught: 4 of 4.

### `basic-plots-phase` (Dec 29 2026)

- Docs only: a small phase of basic plots and animations between the particle box and everyday lists, the user's idea, so the examples can be watched. It is phase 5; the old phases 5 to 13 are now 6 to 14. Older entries here and finished steps keep the numbers of their day.
- Tried first with what is built: the gas, the drum and a pendulum's plot all ran in snake's window ([GAME_WINDOW.md](research/GAME_WINDOW.md)).
- The full plotting phase stays. Its milestone, the pendulum plotted live, moved here; its new one is a million points read from a file and plotted live.
- A `const` holding a colour moved here from the bugs, as every drawing example wants one.

### `number-types-apart` (Dec 29 2026)

- LLVM is told that writing a number never changes one of another type ([number-promise.md](architecture/number-promise.md)). `v[i] += 0.5 * u[order[k]][i]`, rows picked by a list of whole numbers, is 3.4 times as fast, 193 to 56 ms (laptop); the benchmark's rows are level ([NO_OVERLAP.md](research/NO_OVERLAP.md)).
- The gain comes through the checks ahead of a loop: `order[k]` can now be read before it, so the copy without checks has no lookup left.
- LLVM's part of compiling, best of 15: the drum 76 to 84 ms and snake 69 to 73, three other examples level. Why wasn't looked into.
- Planted bugs caught: 4 of 4.
- No blind reader: no rule of the language changed.

### `sine-with-fma` (Dec 29 2026)

- `sin` and `cos` use fused multiply-adds where the processor has them, asked once while the program runs: 16 to 8 ns a call on the laptop, `f32`s 3.9 to 3.0, the same bits on every f32 and on 480 million f64s ([MATHS_FUNCTIONS.md](research/MATHS_FUNCTIONS.md) §8). A program with a sine is 9 KB larger.
- The benchmark's area under a sine: 18 to 9.6 ns a strip; C++ is 1.9 times faster, not 3.4, and numpy 1.6 times slower, not 1.4 times faster. The other rows are level.
- A trial came first: FMA alone is as quick as all of x86-64-v3, and asking on each call can't be measured on an f64 sine.
- The compiler itself holds only the way without FMA and folds with it.
- A program only ever runs the way its processor takes, so the other would have gone untested: the tests load the runtime's own machine code and call both. The bits being the same, which one ran is seen by changing the one with FMA to give back its argument.
- Powers were left as they are: FMA hardly helps the general f64 one, 14.4 to 13.4 ns, but would the f32 one, 10.0 to 5.4 ([POWERS.md](research/POWERS.md)), and a cube, 12.3 to 8.7 ([SMALL_POWERS.md](research/SMALL_POWERS.md)): a step of their own, if wanted.
- Planted bugs caught: 4 of 4.
- No blind reader: no rule of the language changed.

### `speed-phase` (Dec 29 2026)

- Docs and one comment: a phase for speed after maths on whole lists, the user's idea ([benchmark.md](design/benchmark.md)). It is phase 11; the old phases 11 to 14 are now 12 to 15. Older entries here and finished steps keep the numbers of their day.
- Phase 4's last three measurements left it, two for the speed phase and the allocator's for phase 8. What is left of phase 4 is closing it.

### `numpy-everywhere` (Dec 29 2026)

- numpy timed for all ten rows, the user's choice after asking why four examples had none ([benchmark.md](design/benchmark.md)). It takes 14 times Caracal's time for the thrown ball, 63 and 190 for the planets, 7.1 for Fibonacci, and beats Caracal at the bouncing balls, 0.69. As it keeps their heights another way, the README says every program solves the same problem, no longer that it does the same work (an outside review the user passed on).
- Planted bugs caught: 3 of 3.
