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
| [buildlog/phase-4-part-19.md](buildlog/phase-4-part-19.md) | 4, ownership and structs, and 5's first: `docs-review-phase4` to `ideal-gas-window`, Dec 29 to 30 |

---

## Phase 4: Ownership and structs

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

### `animate` (Dec 31 2026)

- **`animate`, `line`, `circle`, `overlay`** ([animate.md](architecture/animate.md)), 88 lines of Caracal over the window, and [a pendulum](../examples/pendulum.car). It is the second built-in file, and the first using another.
- **The trial drew outside its view,** so shapes would have shown in the strips the design leaves empty; they are covered.
- **Closing with no `until` goes on, closing before one stops,** but a default saying `false` for ever looks like the program's own. The compiler tells whether the function is the default. Weighed: a flag in the runtime that the default sets, hidden state for the same answer.
- **The 17th animation stopped the program,** found by trying 20: a program may have 16 windows, closed ones counted. `animate` gives its window's place back.
- **A help told the program to rewrite `animate`** where `draw` changes its state; such helps are left out for built-in files.
- **Planted:** twenty bugs, among them the larger fit, a strip left uncovered and the program's `until` taken for the default. One was missed at first: the test asked whether the program held the window's code, which the optimiser drops anyway; it asks whether the file was joined now.
- **A blind reader** (58 cases, some 195,000 tokens with its look at the tests) found no difference in the rule, and seven gaps in the tests, the default speed among them. Where it doesn't say, a step giving a new state back instead of changing it is taken in silence, and the picture stands still.

### `one-or-many` (Dec 31 2026)

- **`T*`, none, one or a list** ([one-or-many.md](design/one-or-many.md)), for what a function takes, gives back, and what a function given gives; `draw` gives one shape or a list of them, and the pendulum gives its rod and bob in brackets.
- **It came from the user's wish that `draw` give a list,** `animate` laying it out. The star is the Kleene star, ChatGPT's idea pasted by the user; one thing is plain, several always a list, their rule.
- **The type is the list, with a mark beside it,** so nothing below the checker knows of it: one thing becomes a written list of one where it meets the type.
- **`f64*` in a variable's type crashed the compiler** at first, found by the message tests; two helps offered a line that doesn't compile, found by 34 programs putting it beside the older rules.
- **The table of calls** has two kinds more, `f64*` and `T -> f64*` ([every-call.md](architecture/every-call.md)); all agreed.
- **Planted:** ten bugs, nine caught. The tenth, a missing mark on a method that forgot `self`, changes nothing a program can show, as its call is silent then.
- **A blind reader** (58 cases, some 64,000 tokens before its look at the tests) found three differences, all not built rather than wrong: one thing holding a list lent from a variable, `HasArea*`, and `n => []`, which a `List[f64]` meets too. Ten of its forms are tests now.

### `to-check-xpath` (Dec 31 2026)

- Docs only: a claim about XPath, made from memory in the research of `T*`, put on the list to check.

### `animate-background` (Dec 31 2026)

- **`background` in `AnimationSettings`,** black when left out ([animations.md](design/animations.md)): one fill of the window before the shapes, and the strips beside the view in the same colour.
- **The tests' window prints a fill's colour now,** not only its place, so a square's colour is tested too.
- **Planted:** four bugs, all caught: the first fill only as wide as the view, a strip left black, red and blue swapped, white as the default.
- **No blind reader:** a setting of `animate`, no rule of the language.

### `to-check-manim` (Dec 31 2026)

- Docs only: two claims about default backgrounds, in the research of `background`, put on the list to check.

### `default-color` (Dec 31 2026)

- **A shape's colour may be left out** ([animations.md](design/animations.md)): white, black on a light background, or `color` in `AnimationSettings`.
- **"None given" is a colour far below 0,** not the trial's `(-1, -1, -1)`: the window takes a colour below 0, so one faded past black would have turned white with no message.
- **Planted:** five bugs, all caught: the settings' colour ignored, the middle grey counted as dark, red and green weighed the wrong way round, every shape in the settings' colour, and any red below 0 taken for none.
- **No blind reader:** a setting of `animate`, no rule of the language.

### `thickness-and-dots` (Dec 31 2026)

- Docs only, the user's choices for [an animation's shapes](design/shapes.md): a line's thickness in pixels, 2 when left out; `dots(things, at)`, 3 pixels across; `box`, two opposite corners.
- **Seen, not described:** 2 and 4 pixels for a line, and 3, 5 and 8 for a dot, side by side in a real window, settled both at once.
- **`animations.md` was split,** at its budget: the live plot moved, word for word, to [live-plot.md](design/live-plot.md), then the shapes to [shapes.md](design/shapes.md).

### `default-thickness-rule` (Dec 31 2026)

- Docs only, the user's rule: 2 pixels is the default thickness of every geometric shape that isn't a dot ([shapes.md](design/shapes.md)).

### `planets-barycenter` (Dec 31 2026)

- **`examples/planets.car` drifted, found by the user:** the Sun started at rest and nothing balanced the planets' momentum, so in 12 years the barycenter carried everything 0.031 AU along, 6 times the size of the Sun's own orbit. It now rests in (0, 0), its velocity and place taken from every body.
- **Weighed:** the opposite momentum to the Sun alone, five lines shorter, but the planets then fly too fast for their circles, Jupiter's year 11.880.
- **The planets' masses count in their starting speed and in Kepler's law,** T² = a³ / (M + m), after the user asked why they were left out. Jupiter's year is 11.8620 against Kepler's 11.8625, one step of 0.0005 apart; it was 11.834 against 11.868, a third of that gap being the drift.
- **Left as it is:** a lap ends at y = 0, not at the Sun's height, so Earth's year reads 1.0005.
- **The benchmark's three copies start the same way,** and aren't timed again; the README's results link to the version timed ([benchmark.md](design/benchmark.md)).
- **A small compiler bug found:** a script's variable named as a field, its own line broken, is called ambiguous in the struct's `check` as well, two messages for one mistake (phase 7). The example's sum is called `total`.
- **Planted:** four bugs, all caught: the drift left in, the barycenter off the middle, a planet's mass left out of its speed, the drift in the Python copy alone.

### `plan-planets-table` (Dec 31 2026)

- Docs only: when the planets are animated, `planets.car` is tidied too, the user's wish. The long `table.append(…)` line becomes ChatGPT's named steps, pasted by the user and run: `body := system.bodies[i + 1]`, `d := distances[i]`, `measured := body.laps[0]`, `predicted := √(d³ / (1 + body.mass))`, then `table.append([d, measured, predicted])`. Its `planet` is refused, as a function has that name.
- **Its drawing to aim for,** once `dots` is built: `draw(s: System) := dots(s.bodies, b => b.position)`.

### `line-pixels` (Dec 31 2026)

- **A line's thickness is in pixels, 2 when left out** ([shapes.md](design/shapes.md)), the same for every view and window size. A stroke says whether its radius is in pixels, which `dots` and `box` need too.
- **The pendulum's rod** is `line((0, 0), bob, color = grey)`, 2 pixels where it was 7.7.
- **`line(a, b, red)`,** the colour where the thickness stands, is an error at the colour, "`line` takes an f64 here", which doesn't name `color`.
- **Planted:** four bugs, all caught: the thickness scaled with the view, a circle's radius taken for pixels, 3 as the default, and the thickness taken for the radius.
- **No blind reader:** a shape of `animate`, no rule of the language.

### `dots-and-box` (Dec 31 2026)

- **`dots(things, at)` and `box(corner, opposite)`** ([shapes.md](design/shapes.md)), both strokes in pixels, so the drawing itself is unchanged.
- **Tried first as stand-ins:** structs with a place of their own type, points, angles, rows of numbers, a named function and an empty list all went in.
- **A gas of 1,000 particles** needs one line to be drawn, `[box((0, 0), g.size), dots(g.particles, p => p.position)]`. The ideal gas itself is rewritten with `animateAll`, now a step of its own.
- **Planted:** seven bugs, all caught: a dot twice its size, in the simulation's units, and 2 pixels by default; a box's corners swapped, a side a diagonal, a side's thickness in the simulation's units; and `box` left out of the names a program sees.
- **No blind reader:** shapes of `animate`, no rule of the language.

### `animate-all` (Dec 31 2026)

- **`animateAll(states, step, draw, settings)`** ([animations.md](design/animations.md)): several simulations side by side, each to its own end. `animate` and it share the stepping (`catchUp`), the places and the drawing.
- **The runtime can clip a window now.** What reached out of the view was painted over after the shapes, four strips beside it; with several views that would have painted over the neighbours.
- **The gap is a part of the view,** not 20 pixels as the ideal gas had: with 1,000 simulations in 960 pixels, gaps of 20 leave next to no room for the views.
- **`examples/ideal_gas.car`** lost 39 lines, of drawing, looping and catching up, and gained 7; its table is the same to the last digit printed. Closed early it prints none, as decided.
- **Found by the example:** a struct with a broken line, given where an `(x, y)` is asked, was told a second time as no tuple. Mended for an argument and for what a given function gives, as `box` and `dots` need; set, returned or put in a list it still is (phase 7).
- **No blind reader:** a function of `animate.car`'s, no rule of the language.

### `live-plot` (Dec 31 2026)

- **How a long curve is drawn was tried on a phase portrait first** ([research](research/LONG_LIVE_PLOT.md)): joining nearly straight stretches leaves 1 point in 33 of a pendulum's loop, but still takes 66 ms a picture at a million points, so the curve is kept on the window and only what is new drawn.
- **Following the newest seconds is the user's idea,** instead of an axis that always ends at the newest point, which would draw everything again at each picture.
- **A curve kept on the window** ([desktop-window.md](architecture/desktop-window.md)), first of the two steps. For each dot it keeps the most any stroke covered, so a loop gone round a hundred times has the edge it had the first time.
- **Planted:** six bugs, all caught: the last stroke's cover kept, covers added up, drawn outside the clip, kept at another scale, not cleared, kept by a closed window. The fourth crashed the tests at first, reading past the old curve, so the test moves to a smaller scale.
- **`plot` in `animate`** ([live-plot.md](design/live-plot.md)), with `portion` and `aspect`, the user's idea. How the window is shared was chosen from three ways running at full size in one window.
- **The start was janky,** as the user saw at once: 19 and 21 jumps of the two axes in the first second. Every test had passed, and photos after 3 and 20 seconds had shown nothing. Now an empty frame for a second, axes that at least double, and 5 seconds for the time.
- **The user asked if 5 meant units or seconds:** it is seconds of watching, so `5 * speed` units; five units would be wrong for planets in years.
- **Planted:** 22 more bugs. Three were missed at first and got a test each: an axis shrinking at the end that still had room, both ends running out at once, and a curve bending the other way, as the test only had a circle; it is a figure eight now.

### `plot-bounds` (Dec 31 2026)

- **A plot's bounds, `x = 10 .. 12`, `y = -1.5 .. 1.5`, either or both** ([live-plot.md](design/live-plot.md)): the user's ask, to see one feature along an axis. So the free axis fits only what is seen, or a tall peak elsewhere would squash the feature.
- **Found by a test:** with both axes set none grows, so the first drawing rested on the window saying it holds no curve yet, and asked for point -1 where it said otherwise. It is drawn whole the first time now, whatever the window says.
- **Planted:** eight bugs. Two were missed at first, the tests too loose: one took minus infinity for a place far away, one looked at how far across a line ends, not how high.

### `plot-follow` (Dec 31 2026)

- **`follow = 10` shows the newest part of the run,** sliding or as a trail, the oldest quarter fading ([live-plot.md](design/live-plot.md)). In the simulation's own time, the user's choice.
- **The user struck out a con:** "a poor fit for something lasting a microsecond" was none, as `speed` has to be in that unit already.
- **Fading is a strength in the kept curve,** not a colour for each piece: with colours, an old faint piece drawn over a crossing would hide what is under it, and each joint of two pieces would show.
- **Its cost is lost in the noise,** at most 0.4 ms a picture ([measured](research/LONG_LIVE_PLOT.md#following)).
- **Planted:** eleven bugs, all caught.
- **No blind reader:** a setting of `animate`'s, no rule of the language.

### `plot-numbers` (Dec 31 2026)

- **Round numbers along the live plot's axes** ([live-plot.md](design/live-plot.md)), every digit drawn as lines. The power of ten once at the axis's end, the user's choice of two ways seen at full size.
- **The user asked about several orders of magnitude:** one curve over many of them needs a logarithmic axis, which no plan had. It is in phase 13 now, their choice.
- **Meant for a file of its own, `axis_numbers.car`:** each joined file sees only its own names, so `Axis` was unknown there. It is a section of `animate.car` until there is `import`.
- **Its cost** (laptop, 20,000 pictures, the window hidden): the whole plot, its numbers included, took 0.02 to 0.07 ms of processor time a picture, of 0.5. Timed by the clock it showed nothing, as the window holds the pace.
- **Planted:** 15 bugs. One was missed at first, a 6 with its bow at the wrong side: the places looked at were too far out to tell.
- **No blind reader:** nothing of the language's rules changed.

### `planets-table` (Dec 31 2026)

- **The planets' table line is five short ones now,** `body`, `d`, `measured`, `predicted` and the row, as agreed in `plan-planets-table`. It prints the same, byte for byte.

### `plan-trails` (Dec 31 2026)

- Docs only: trails are Caracal's own, moved from phase 13 to before the planets ([shapes.md](design/shapes.md#trails)). The user chose the look from the trial's pictures, the newest year in a thin grey line.
- **The step "the drum, the planets and the two slits" is three now:** trails, the planets, and the drum with the slits, which need a coloured surface that `animate` can't draw.
- **Tried first:** the program keeping its own trail, whole, fell behind; thinned and cut it kept pace ([research](research/TRAILS.md)).

### `trails` (Dec 31 2026)

- **How the planets will look on screen, the user's choices from pictures of the real thing:** a window of 1300 by 1300, a circle in a colour of its own for each body, `trail = 0.25`, a quarter of a year, and as radius 2.2 times the square root of the real one, both in AU. The trial: `build/kept/plot/planets/real_quarter.car`.
- **Weighed:** all sizes 50 times too large, where the inner planets can't be seen; planets 600 times and the Sun 30, where Jupiter is larger than the Sun; and `trail = 1`, where three planets are full rings that look alike.
- **`trail = 1` on `circle` and `dots`** ([shapes.md](design/shapes.md#trails)), 1 pixel thick, in the shape's colour dimmed. Kept as straight pieces, thinned once, as a view never changes its scale.
- **A falling ball showed that pieces need a longest time:** all of its trail is one straight line, and cut at an even speed it would end in the wrong place.
- **A cover of its own in the window,** as the plot's curve is kept from picture to picture and the trails aren't.
- **Its cost** is 0.1 to 0.4 ms a picture for the planets, 13 ms for a gas of 1,000 dots with `trail = 1` ([measured](research/TRAILS.md#what-it-costs)).
- **Planted:** 17 bugs, all caught.
- **No blind reader:** a shape of `animate`'s, no rule of the language.
