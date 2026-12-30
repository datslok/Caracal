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
| [buildlog/phase-4-part-18.md](buildlog/phase-4-part-18.md) | 4, ownership and structs: `quick-remove` to `numpy-everywhere`, Dec 28 to 29 |

---

## Phase 4: Ownership and structs

### `docs-review-phase4` (Dec 29 2026)

- Phase 4 closed. Its milestone, `examples/ideal_gas.car`, ends with exit code 0 on the checked heap, nothing leaked, its four gases within 0.2% of the gas law. With `--set freeLists=false` the same program names 10 blocks and ends with 102, so the report can fail.
- Four agents, read-only as in phase 3, checked every architecture doc, design file and cheat sheet against the code and some 200 small programs; the language claims and the bugs were run again before a doc was changed. No name was stale and no program crashed or gave a wrong result; some 70 places were out of date, most calling something unbuilt that is built, or giving a list since grown.
- Compile time against phase 3's own compiler, built again (c728e22) and timed on the same laptop, best of ten, two rounds in turn, each compiler with its own day's examples: `projectile.car` 195 and 225 ms then, 33 and 33 now; `fib.car` 30 and 33, now 42 and 36; `fib_fast.car` 29 and 40, now 39 and 35. LLVM is level on the small ones, linking up from 13–18 ms to 16–19.
- New since: `ideal_gas.car` 72 ms, `snake.car` 86, `membrane.car` 90, `interference.car` 159, LLVM 60 to 83% of each. Caracal's own checking stays under 0.8 ms.
- The first timing was thrown away: the agents ran programs beside it, and it came out half as slow again.
- Decided things and open questions that stood on no roadmap line got one: slices with a step, `x.column` and `reshape`, `xs.tryReserve`, a `check`'s message and its cost, seven "Decide" lines. 12 small bugs and misleading messages went to phase 7.
- Lessons: some 40 sentences and exercises run by hand, two stale, on what a list may hold and on `keep`.
- 15 links in this log's older parts led nowhere, written as if from `docs/`; mended.
- Tuples, built in phase 3, had no lesson; the user chose a page of their own as number 4 ([lessons.md](design/lessons.md)), the first step of phase 5.
- Finished steps kept their substeps, though the `docs-review` skill says to cut them: they hold decisions and branch names, and no longer weigh on `ROADMAP.md`.

### `tuple-lesson` (Dec 29 2026)

- Lesson 4, tuples: `split(200)` giving hours and minutes, unpacked, kept whole, its parts named; then `a, b = b, a`, which rids lesson 3's fast Fibonacci of its `next`. The user saw the page before it was built and took it as it was. Every program and exercise on it was run first.
- Lesson 3 keeps its longer `fib`, as the new page shortens it. Left out for length: tuples in tuples, `==` and `<`, `.values()`, and when to use a struct instead.
- Lessons 4 to 16 became 5 to 17. Older parts of this log and finished roadmap steps keep the numbers of their day; `lessons.md` and `MISTAKES.md` now name a moved lesson by its topic, so the next move leaves them true.
- `tuple-needs-brackets` names the lesson; its test failed first.

### `const-tuples` (Dec 29 2026)

- A `const` may be a tuple of numbers, `true`, `false` and other consts, each use as if written there ([consts.md](architecture/consts.md)). The user's go; a struct follows, its broken `check` told while compiling. I had offered "told while running" as an option for that, though their rule of Dec 2 already ruled it out.
- **A part read stays a written number,** `x: u8 = green[0]`, and so does `(40, 200)[0]` without a const. First built with the part typed when read, as written tuples had been since phase 3; then `x == pair[0]`, `x` an f32 and `pair` `(0.1, 0.2)`, was false in silence.
- **The blind reader** found that at once: 60 programs, 15 not as predicted, 12 of them this, and 12 agree since. The others: one also meets an `if` picking between two written tuples, on the roadmap already; one used `by` as a name; one printed as predicted, with a warning. It took about 121,000 tokens, and 14,000 more to compare its cases with the tests: those no test covered are now `aConstTupleMeetsEachPlaceAsWritten`.
- It also showed that `mut box[0]` on a const didn't say it was a const; it does now, and so does a `mut` argument, for numbers too.
- **A check taken out and put back:** `needsRunning` looked dead, as a planted bug in it was missed; once a part could be read without making its tuple, `const one := (n, 1)[1]` got through, and a call there would have been lost. The test written for the missed plant caught it.
- A script's tuple that a function can't see is offered as a const, unless a line changes it or a part of it.
- Planted bugs: 8 caught of 9, the missed one the check above, caught once it was back.

### `const-structs` (Dec 29 2026)

- A `const` may be a struct, one breaking its own `check` told while compiling, used or not ([consts.md](architecture/consts.md)). The compiler runs the check's own instructions on the const's values, so there is one meaning of a check, not two.
- **More than asked, from the same machinery:** a const's formula may use numbers with a type, comparisons, `and`, `or`, `not` and `if`, `const k := h * 2` after `const h: f32 = 9.81`. All were refused, though the rule of Dec 2 allows formulas.
- **Less than asked:** a struct leaving a field to its default is refused for now, a roadmap line of its own.
- **The blind reader:** 55 programs, none breaking the rule. Three differed: one leaves a field to its default, two used `by` as a name and agree with another. It took about 118,000 tokens, and 24,000 more to compare its cases with the tests; the uncovered ones that could break on their own became tests, all passing at once.
- It read "such a struct can't be a `const`" as whatever its numbers; built, only a check that comes to the call is refused. Told to the user.
- Planted bugs: 22 caught of 24. The two missed work an f32's step or power out as an f64 and round it, which gives the same f32 on every number tried.

### `const-struct-defaults` (Dec 30 2026)

- A `const` struct may leave a field to its default, `const ball := Ball(1)`, worked out while compiling as if written there ([consts.md](architecture/consts.md)). The user's go; no choice was open, as the rule for defaults and the one for consts already said it.
- **Which consts come first** is read from the fields left out alone. Taking every default of a struct named would have been simpler, and refused `const size := Ball(1, 3).radius` with `radius: f64 = size`, which worked before.
- **The defaults run as the program's own instructions,** in small functions of the const's own: the program's may call functions whose bodies aren't checked yet when the consts are worked out.
- **An older crash went with it:** a default building a struct with a blank defined below it stopped the compiler, as that struct's defaults weren't checked yet. They are now checked when first met.
- **The help "it can be a const"** now comes for a struct with defaults too, unless one calls a function or holds a list.
- **The blind reader:** 55 programs, none breaking the rule: 31 printed as predicted, 18 errors as meant, 6 on which the rule says nothing, each answered by an older decision or an "as built" note. It took about 77,000 tokens, and 32,000 more to compare its cases with the tests; the uncovered ones that could break on their own became two tests.
- Planted bugs: 13 caught of 13.
- `design/syntax.md` was at its 20 KB, so the rules for consts moved whole to [design/consts.md](design/consts.md).

### `session-end-cleanup` (Dec 29 2026)

- The user noticed the folder at 6.5 GB: 3.2 the build, 3.2 `build/kept`, seven compilers saved for comparisons at about 400 MB each and a copy of phase 3 with its build. Those went, and `build/kept` is 28 MB.
- At a session's end only the newest build stays, the user's choice: a step in the `new-session` skill. My first idea, deleting at each merge, would have missed trials that never reach one.
- The small scripts and notes in `build/kept` stay, as git doesn't have them and `GAME_WINDOW.md` points to some.

### `snake-const-colors` (Dec 30 2026)

- Snake's four colours are `const`s, the last of the step that let a `const` be a tuple or a struct. The game plays as before: into the wall in a hidden window, its score printed.

### `window-shapes` (Dec 30 2026)

- Research on lines and circles, and the first decision: a place is a point ([window.md](design/window.md)). No code.
- I had offered points and "anything with an `x` and a `y`" as opposites, having tried the second only with untyped parameters. The user brought ChatGPT's question why both couldn't be had; an interface asking for two fields already takes a `Vec2`. So whether a struct may pass as a tuple became a question of its own, before the ideal gas is drawn.

### `struct-as-tuple` (Dec 30 2026)

- Research and the decision: a struct passes where a tuple with exactly its fields is expected ([struct-as-tuple.md](design/struct-as-tuple.md)). No code.
- The first way of asking, with each rule that follows listed, was too much; two lines on one particle, "should this just work?", were enough.

### `struct-passes-as-tuple` (Dec 30 2026)

- A struct passes where a tuple with exactly its fields is expected ([struct-as-tuple.md](design/struct-as-tuple.md)), in the checker's one question of what a place takes, `meets`, so every such place got it at once. Asked where two values only stand beside each other, `[t, v]`, it says no.
- **An older double free went with it:** a variable's tuple holding a list, given where a number in it becomes a decimal, was freed by the call and by its owner. The rule opened a second way there, a struct beside a list, so it was fixed here: such a tuple only looks at the list.
- **Found and left for phase 7:** a function giving back that whole converted tuple crashes the compiler, with plain numbers too.
- **An operator's versions** are now looked up under each side's struct, not the first one's alone, as a tuple side may take another struct.
- **The blind reader:** 60 programs: 30 printed as predicted, 18 errors as meant, 11 on which the rule says nothing, 1 against its reading, `ts: List[(x: f64, y: f64)] = [v, w]`, an error as `[n, n]` is for a `List[f64]`: asked of the user. About 98,000 tokens, and 10,000 more to compare its cases with the tests, which gave two tests and eight error cases.
- Planted bugs: 12 tried. Two were missed at first: one test line didn't reach its code and was replaced, and one guard did nothing and was taken out.

### `written-list-takes-its-type` (Dec 30 2026)

- A list written in place takes the type it is given, element by element ([written-lists.md](design/written-lists.md)). Every written list now keeps its elements apart until it meets a type, as a written tuple does; before, one with a variable in it was made at its `]`. Converting the finished list was too little: `[v, t]` and `[n, 0.5]` for a `List[f32]` ask each element.
- **An older bug went with it:** `return Stack()` after `return Stack([1])` was told as two types, as the return went by the type read before it settled. The change would have brought `Stack([n])` there too.
- **Found and left for phase 7:** a list written in an unnamed function doesn't take the type its function is asked to give, `k => [1, 0]` for `i64 -> List[f64]`.
- **The blind reader:** 55 programs: 30 printed as predicted, 10 errors as meant, 12 on which the rule says nothing, 3 against its reading: the unnamed function above, a slip of its own, and a list of functions, not built yet. About 63,000 tokens, and 8,000 more to compare its cases with the tests, which gave one test of ten more places and three error cases.
- Planted bugs: 10 tried, all caught; one was rewritten twice, as it crashed the compiler instead of failing a test.

### `window-names-apart` (Dec 30 2026)

- `window.car` sees none of the program's names, nor the program its, but for `Window` ([modules.md](design/modules.md)). Each global name is kept with its file, and a body is checked from its own: the first piece of `import`.
- Found by trying a pendulum at half speed for the user: `const framesPerSecond := 60` was told at a line of `window.car`, and so was `const width := 480`. Phase 7 already listed a function called `Window`; the consts are what ordinary programs write.
- Weighed: odd names inside `window.car`, but a parameter is named in the call, `show(framesPerSecond = 10)`.
- **The blind reader:** 58 programs: 31 printed as predicted, 20 errors as meant, 4 on which the rule says nothing, each as `print` is or by an older rule, 3 against its reading. One was a parameter in an interface's line, free for `print` too. Two were variables called `Window`, which my wording of the rule promised and the user never decided: the wording is mended, the question in phase 7. About 81,000 tokens for the reading; comparing its cases with the tests gave one test and two error cases.
- `blind_reader.py` now runs its programs with their windows hidden.
- Planted bugs: 11 tried. Three were missed at first, as no test used the program's own names beside a window where nothing calls them, in a first line, or in a const made from another; a new test and a line in another catch them.

### `window-origin` (Dec 30 2026)

- `y` grows up in a window, from an origin the program places, `Window(480, 480, origin = (240, 440))`, and `window.square` takes a point, its bottom left corner ([window.md](design/window.md)). I had offered `y` down from the top or up from the bottom; the user asked for an origin of the program's own, which beat both.
- **The runtime is told a box's edges, not its size.** With `y` turned over, `top + side` can miss the next square's edge by a last digit, and so by a dot on the screen.
- **`window.car` had no test of where it draws,** as a program's picture is in its own process. Its text is now made a program's own struct, over functions that print what the runtime would be told.
- **Snake** plays as before, but its board is turned over: the food comes in the same places counted from the bottom.
- No blind reader: the language's rules are as they were, only the built-in window changed.
- Planted bugs: 3 tried, all caught.

### `window-lines-circles` (Dec 30 2026)

- `window.line(start, end, thickness, color)` and `window.circle(center, radius, color)`, with smooth edges and round line ends ([window.md](design/window.md)). The user chose round over flat ends from a picture of both.
- **One function of the runtime draws both,** as a circle is a line of no length with round ends.
- **Clang called the C library's `sqrt`,** which no program has, so no program with a window linked: it does so to set `errno`. The runtime's flags now say `-fno-math-errno`; the number is the same.
- **Measured** on the laptop, 1000 by 1000 dots: 0.5 µs a circle of radius 3, 66 µs a line 3 thick across the picture, 140 µs a circle of radius 400, where a square as large takes 70. The large circle took 270 until its filled part shared the square's loop.
- **A `nan` end drew nothing only by luck:** its length came out as 0, but every row's part was empty. The length is `nan` now, and a test holds it.
- No blind reader: no rule of the language changed, only the built-in window.
- Planted bugs: 11 tried, all caught.

### `ideal-gas-window` (Dec 30 2026)

- `examples/ideal_gas.car` shows its four gases side by side while it measures them ([window.md](design/window.md)). The user chose it over a table first and a gas to look at after, from two programs to run.
- **How long you watch changes nothing:** my first version measured for as long as its window was open. The user brought ChatGPT's point that the simulation should say when it is done.
- **Its table is as before,** digit for digit. Nothing in the compiler changed.
- **The test's own `Window`** stands in for the real one, so what a program draws is counted with no picture read.
- **A script's `const` can't be called as a parameter is:** `dt` and `radius` were refused beside `step(mut self, dt: f64)`, and are `timeStep` and `dotRadius`.
- No blind reader: no rule of the language changed.
- Planted bugs: 3 tried, all caught.

### `decide-command-window` (Dec 30 2026)

- Docs only: a command window opens at a program's first print and stays until closed ([window.md](design/window.md)), to be built in phase 5, not 13.
- **It came from the ideal gas:** the user started it by a double click, and its table, printed last, was gone with the command window.
- **The user's rule beat Claude's "press any key to close":** a player pressing the arrow keys would have closed the score at once.

### `drop-guard-reminder` (Dec 30 2026)

- A session's start no longer tells of a missing delete guard ([hooks.md](architecture/hooks.md)), the user's choice. They asked whether others who clone Caracal are blocked by it: they aren't, but were told to clone the private `claude-setup`.

### `plot-research` (Dec 30 2026)

- Docs only: how a plot and an animation are written ([plotting.md](design/plotting.md), [research](research/PLOTS.md)), nothing built.
- **It began as a plot and became `animate`:** the user noticed that the ideal gas was cluttered with animation code, 32 of its 100 lines, and wanted one function to do it.
- **Claude recommended keeping the loop in the program;** the user chose otherwise, as a physicist shouldn't need to know how to animate.
- **"Would that work for any physics?" changed the design:** `animate` had called `step(dt)` and read `time`, which a drum or a formula doesn't have. The step is now given, as the drawing is.
- **ChatGPT's questions, pasted by the user, found two faults:** a list can't mix a line and a circle, and `+` between pictures copies them each time, 1,198 ms against 12 for 40,000 circles. `step` with `draw` was its pick too, over Claude's `step` with `picture`.
- **Trials** are in `build/kept/plot/`, which git doesn't have.

### `run-shown-examples` (Dec 30 2026)

- Docs only: the mistake at 10, a claim reasoned and not measured. Explaining `animate`, Claude showed examples that couldn't compile, and `plan-change` asks for a run only of an option's example. The user chose that every example shown to them is run, with a stand-in for what isn't built.
- **It stands in `CLAUDE.md`,** read in every session, as an explanation loads no skill. To make room, its dates say "the user's" for "the user's rule", and two sentences are shorter.

### `decide-view` (Dec 30 2026)

- Docs only: the rest of how a simulation is animated ([plotting.md](design/plotting.md), [research](research/PLOTS.md)): the view, the end, several at once, the speed, a live plot beside it. Nothing built.
- **The user's measure for each:** Caracal handles as much of the complexity as possible. It dropped `column([row([…]), row([…])])` for four gases, which Claude recommended, for `animateAll`, which takes one gas's step and drawing.
- **Claude recommended the time step in the animation's settings, and took it back:** ChatGPT, whose answers the user pasted, saw that a setting for watching would then change the physics. It also found that a step forgetting its clock would hang the animation.
- **A compiler crash found by the trials,** a mistake in a method reached beside an unnamed function; to be fixed before `animate` is built.
- **Trials** are in `build/kept/plot/`, which git doesn't have.

### `given-beside-a-mistake` (Dec 30 2026)

- **The crash found while planning `animate`** was wider than its program: any mistake in one argument, a misspelt name too, `both(missing, x => x * 2)`, ended the compiler if a later argument was a function whose body wasn't checked yet. So did a struct given for an interface, a condition on a `T`, a struct's own blanks and a default.
- **The cause:** the silent question before a call, which bodies must be checked first, stopped at the first argument that didn't fit; the call then told every argument's mistake and met the unchecked one. The question now goes through what the call tells, in its order.
- **Left out:** passing over an unchecked argument once a mistake is told. It is a smaller change, but a second mistake would come only at the next compile.

### `decide-plot-alone` (Dec 30 2026)

- Docs only: how a plot alone in its window is written, `plot(curve(x, y))` ([plotting.md](design/plotting.md), [research](research/PLOTS.md)). Nothing built.
- **The user turned down `overlay`, then a list, for the simplest plot,** both recommended by Claude: one shouldn't have to know of either. A question of theirs, curves made in a loop, showed that a list must still be taken.
- **Claude first offered `plot(…)` then `show()`** without seeing that it breaks the rule that functions never see a script's variables; found when the user liked it.
- **The order changed:** the animations come first, then functions taking any number of arguments, then the plot.

### `decide-shape-sizes` (Dec 30 2026)

- Docs only: in an animation, a shape's size is in the units of its position ([plotting.md](design/plotting.md)). The user first said SI units, then asked whether binding to them was wise; `planets.car`, in AU, shows why not.

### `decide-plot-settings` (Dec 30 2026)

- Docs only: `plot` takes a settings struct, `PlotSettings`, by name and always optional ([plotting.md](design/plotting.md)); the user's idea.

### `decide-live-lines` (Dec 30 2026)

- Docs only: several lines in the live plot are a list of points, and its settings a `PlotSettings` inside `AnimationSettings` ([plotting.md](design/plotting.md)).
- **The user found the list:** Claude had proposed more numbers in one row, then agreed with ChatGPT's tuple of points; "why not a list?" showed that neither fits a number of pendulums known only while running.
- **The nested settings are ChatGPT's, pasted by the user,** over Claude's `plotColors` in `AnimationSettings`, which would have written each plot setting twice.
- **One line in one colour comes first** (the user's idea): several need a function that may give back one point or a list.

### `decide-closed-early` (Dec 30 2026)

- Docs only: `animate` closed before its `until` is true stops the program ([animations.md](design/animations.md)); the user's idea, over the same day's "the rest is calculated at once".
- **`plotting.md` was split:** what is decided on `animate` moved, word for word, to `animations.md`, as the file was at its budget.

### `decide-until-check` (Dec 30 2026)

- Docs only: `until` is checked after each step, never before the first ([animations.md](design/animations.md)). The question came from another chat with Claude, pasted by the user: a ball thrown from the ground would have ended at once.

### `animate-research` (Dec 30 2026)

- Docs only: `animate` tried in Caracal over today's window ([research](research/PLOTS.md)), and three open questions on plots put on the roadmap. The trial found a compiler crash and that an interval's ends can't be read, both in its way.

### `default-function-crash` (Dec 30 2026)

- **A left-out default that is an unnamed function no longer crashes the compiler,** where a `T` is worked out: `go(x, twice)` with `until: T -> bool = q => false`. Found by the trial of `animate`, which has that shape.
- **Why it did:** the names in a default are asked for before its part of the tree is measured (`bindBlanksBefore`, then `startRange`), and `namesUsed` read those measures to know where a function inside ends. It counts the functions it is inside of instead, and needs none.
- With it, decided: an interval's ends are read as `start` and `end` ([intervals.md](design/intervals.md)), and `animate`'s steps put on the roadmap.

### `plan-call-table` (Dec 30 2026)

- Docs only: a table test of calls goes on the roadmap before `animate`, the user's choice after the sixteenth meeting of rules nobody had tried together ([MISTAKES.md](MISTAKES.md)). `animate` mixes nearly all of them in one call.

### `default-takes-list` (Dec 30 2026)

- **A left-out default naming a list no longer empties it:** `show(x, p = x)` gave `p` the list and left `x` empty inside `show`, with no message, where `x` has no type or a `T`. Found by planning the table of calls, with a struct holding a list as the state.
- **Why it did:** whether a default may keep its value was asked at the definition alone, where an untyped parameter's type isn't known; filling it in moved the list unasked.
- **The help was wrong too, with every type written:** "write `keep x`" never helped, as the function still gets `x`. A default has a message of its own, offering only `x.copy()`.

### `every-call-table` (Dec 30 2026)

- **A table test of calls** ([every-call.md](architecture/every-call.md)): every two of 21 kinds of parameter beside a `T`, each given in every way, right and wrong. The plan was tried in Python first, on some 250,000 calls.
- **It paid before it was built:** a struct holding a list as the state found `show(x, p = x)` emptying `x` (`default-takes-list`), and 125,000 calls in one file found that the compiler numbers its types in 16 bits, unchecked (phase 7).
- **Unoptimised for the whole, both levels for a part:** 22,664 calls took 10 to 13 s at `-O0` and about 160 s at `-O2`.
- **Planted:** the old crash brings `tests.exe` down; a default taking a list unasked and an argument's name not looked at each fail it.

### `plan-default-looks` (Dec 30 2026)

- Docs only: a left-out default naming a list is to look at it, the user's choice, in phase 7 ([arguments.md](design/arguments.md)).

### `interval-ends` (Dec 30 2026)

- **`x.start` and `x.end` of an interval,** as written, only read ([intervals.md](design/intervals.md)). An instruction of its own, not a tuple's part: those are places, which `=` and `mut` may reach.
- **Ranges left out** (the user's go): one keeps its first and last points, so `(0 .. 10 by 3).end` would need the 10 stored too, 16 bytes more in a `Range[i64]`, and nothing uses it.
- **Planted:** the other end read by the program, the other end in a const, a changed end told as any value, a help for an interval with no name; all caught.
- **A blind reader** (59 cases, some 110,000 tokens) found no difference in the rule. Eight cases met older gaps: lists of intervals, `Interval[T]`, and the brackets `else` asks for beside `..`. Its wording of the help, `r = r.start .. 9`, was better than ours and taken.
