# Roadmap

Caracal: a programming language that reads like Python, is written like maths and runs like C++, for games, simulations, ClowderOS's apps and quick prototyping. Fast and easy.

Only what is ahead stands here. Finished steps are in `docs/roadmap/`, a file per phase, moved there by `python -I tools/roadmap.py`, never by hand; it writes "Now" too ([how](docs/architecture/roadmap.md)).

Each phase ends with a **milestone**: something you can run and see. A phase is done when its milestone works and has tests.

Each step is one short line: what it builds, its branch names and the doc holding its plan. The language itself: [docs/DESIGN.md](docs/DESIGN.md).

The top open step is the next one; a change of order is made here first (the user's ask, Dec 8 2026).

## Now

- **Phase:** 5: Basic plots and animations
- **Milestone:** a pendulum swinging beside its own live plot.
- **In:** Animations, before a plot alone (the user's choice, Dec 30 2026; animations.md) > Its live plot, `plot = p => (p.time, p.angle)`, one line in one colour, with axes that fit themselves
- **Next:** `plot` in `animate`, beside the picture, its axes growing in jumps, a long curve thinned
- **Then:** The live plot follows the newest seconds, the oldest part fading, `follow = 10` (live-plot.md)

---

**Principles**
- Fast and easy: every feature is weighed against games, ClowderOS apps and prototyping.
- No hidden costs: cost grows with what a program uses.
- Build it ourselves to learn: the front end by hand, LLVM for machine code.
- Measure before optimising.

**Finished phases**

| Phase | Done | Its milestone |
|---|---|---|
| [0: Design and research](docs/roadmap/phase-0.md) | Dec 1 2026 | The core language decided and written down, its research checked, the later phases planned |
| [1: Tooling](docs/roadmap/phase-1.md) | Dec 1 2026 | `caracal --version`, and a test seen to fail and pass |
| [2: First program](docs/roadmap/phase-2.md) | Dec 1–2 2026 | `caracal run fib.car` prints Fibonacci numbers; a typo gives a clear error with line and column |
| [3: Numbers and functions](docs/roadmap/phase-3.md) | Dec 2–8 2026 | A projectile simulation printing a table (`examples/projectile.car`) |
| 4: Ownership and structs, parts [1](docs/roadmap/phase-4-part-1.md), [2](docs/roadmap/phase-4-part-2.md), [3](docs/roadmap/phase-4-part-3.md), [4](docs/roadmap/phase-4-part-4.md) | Dec 8–29 2026 | A thousand particles bouncing in a box, the leak report empty (`examples/ideal_gas.car`) |

---

## Through every phase

- **A tiny program runs end to end first,** then each phase widens it; nothing waits for a whole stage to be finished.
- **Lessons as we build:** each phase ends with its "Learn Caracal" lessons in `docs/learn/`; every example in them is a test.
- **Examples:** `examples/` grows each phase; they teach people and agents alike.
- **Compile time measured** from phase 2 on (Rust's top complaint); **error messages** are a feature, each with a test.
- Each phase gets its detailed steps when it starts.

## Phase 5: Basic plots and animations

Milestone: a pendulum swinging beside its own live plot.

Quick and basic, so the examples can be watched (the user's choice, Dec 29 2026). Phase 13 may replace anything here.

- [ ] Animations, before a plot alone (the user's choice, Dec 30 2026; animations.md)
    - [ ] Its live plot, `plot = p => (p.time, p.angle)`, one line in one colour, with axes that fit themselves
        - [x] Decided: half the window each, `portion` and `aspect` in `PlotSettings` (live-plot.md)
        - [x] Decided: a calm start, an empty frame for a second, an axis at least doubling (live-plot.md)
        - [ ] `plot` in `animate`, with `portion` and `aspect`, axes growing in jumps, a long curve thinned
        - [ ] Its bounds set in `PlotSettings`, for both axes or one (the user's ask, Dec 31 2026)
            - [ ] Decide first: how they are written, and what a curve reaching past them does
    - [ ] The live plot follows the newest seconds, the oldest part fading, `follow = 10` (live-plot.md)
    - [ ] Round numbers along the axes, only digits, minus and dot, drawn by us; titles and labels wait for text
    - [ ] The drum, the planets with trails and the two slits moving on screen, their calculations and checks kept
        - [ ] The planets' table line split into named steps: `body`, `d`, `measured`, `predicted` (BUILDLOG.md)
- [ ] Several lines in the live plot, `[(x, y), (x, z)]` (live-plot.md)
    - [ ] Decide first: the number of points changing while it runs, an error or not
    - [ ] Decide: several live plots beside one animation; dots instead of a line
    - [ ] Decide: one scale for both axes, so a circle is round and a planet's path true (live-plot.md)
- [ ] `T+`, at least one, for `plot` (one-or-many.md)
    - [ ] One thing holding a list, kept in a variable, lent to a `T*` without `[ ]`: `count(shape)`
    - [ ] `shapes: HasArea*` and `p: Pair*`, an interface and a struct with a blank left open
    - [ ] Decide: `if a > 0 then a else []` under `-> f64*`, one side one thing, the other a list
- [ ] A plot alone in its window, `plot(curve(x, y))`, of one or more curves, written in Caracal (plotting.md)
    - [ ] Its settings, `PlotSettings`; how one says that an axis fits itself, with no "nothing" value yet
    - [ ] Decide: a `width` in the live plot's `PlotSettings` an error, as a default can't be told from a given one
    - [ ] Decide: what a shape does in `plot` alone, as `plot(circle(…))`, its axes in seconds and radians
    - [ ] Decide first: line or dots, and the colours, where the live plot hasn't settled them
- [ ] A command window opens at the first print, and stays until closed (window.md); tried small first
    - [ ] `animate` closed early says why only where one is open already (animate.md)
- [ ] A lesson on drawing and plotting
- [ ] The milestone: the pendulum beside its plot, in `examples/`

## Phase 6: Everyday lists and functions

Milestone: the box's particles bounce off each other too, each finding its neighbours through a tree.

A phase of its own, as the particle box needs none of it (the user's choice, Dec 28 2026). Before the bugs, so that their hunt covers it too.

- [ ] An element put into a list at a position (taking-out.md)
    - [ ] Decide first: how it is written
- [ ] An unnamed function used on the spot looks at a list, or a struct holding one (the user's choice, Dec 28 2026)
    - [ ] Research unnamed functions looking at lists; one being changed stays an error (taking-out.md)
        - [ ] Also where the call itself changes it, `apply(i => xs[i], xs)`, or `noalias` is wrong (NO_OVERLAP.md)
- [ ] Lists compared, `xs == ys`, searched, `x in xs`, and sorted; had no step
    - [ ] Decide first: how a sort is told what to go by, tuples too, and largest first (sorting.md)
    - [ ] Decide first: where a sort puts `nan`, and whether equal elements keep their order (sorting.md)
    - [ ] `xs.sort()` and `xs.sorted()` built, mixing them up an error both ways (sorting.md)
    - [ ] Decide, with `x in xs`: what `each xs in ys` means, anywhere in `ys` or pair by pair (comparisons.md)
    - [ ] Decide, after `x in xs`: taking out by value, `xs.remove(value = 3)`, what it gives back
- [ ] Two lists joined, and a list of n equal values: Python's `xs + ys` and `[0] * n`, as `+` and `*` are maths
    - [ ] Decide first: how each is written, such as numpy's `concatenate` and `zeros` (arrays.md)
- [ ] Trees, a `Node` holding a `List[Node]`; freeing a very deep one researched first
    - [ ] A function walking down a tree gives back a part at any depth: what its calls hold must not grow without end
- [ ] Intervals and ranges, each decided when first needed: length, equality, printing, indexing, a range's ends
- [ ] Intervals in lists and in consts, and `Interval[T]` in a function for any type, all refused so far
- [ ] Functions as values, the rest of the open questions (FUNCTION_VALUES.md); another function in a variable
    - [ ] A maths built-in as a value taking a struct by its method, `apply(sqrt, d)` (maths.md)
    - [ ] Decide: may a function change a variable it captured, and how the overlap rule sees it
    - [ ] Decide: what holds a function that owns a list it captured: moved or copied (memory.md)
- [ ] Every "isn't built yet" the compiler says read one by one: each on a step here, or asked about
- [ ] `abs`, `min` and `max`, built in (maths.md)
    - [ ] Decide first: `min` and `max` with a `nan`: `nan`, or the other number
    - [ ] Decide first: `min` and `max` of more than two numbers, `min(a, b, c)`
- [ ] Random numbers: the generator, its seed, fixing it in a test; researched, then decided (the user's choice, Dec 12 2026)
    - [ ] Decide first: the bit operators, `& | ~ << >>`, and exclusive or, which generators are made of
- [ ] The milestone: the particle box with collisions, in `examples/`

## Phase 7: Bugs

Milestone: every bug and gap listed here fixed or decided, and a long run of the random programs finding none.

A phase of its own, as it may grow a lot once we go looking (the user's choice, Dec 27 2026). Bugs and gaps no later step builds on wait here (the user's choice, Dec 22 2026).

- [ ] A change through a live name a function gave back: `x := mut pick(ships, j)`, `x.fuel = 9` under `a := ships[i]`
    - [ ] The same for a slice given back, `x := mut middle(u)`
- [ ] A function changing what a call of itself gives back, `down(fleet, n - 1).fuel = 1` in `down`, no type written
- [ ] A mistake in `mass := 0.0 $` also calls `mass` ambiguous in a struct's `check mass > 0` (structs.md)
- [ ] A struct with a broken line, set, returned or put in a list as an `(x, y)`, gives a second message
- [ ] The help for `x.start` on a `T` offers an interface with `start`, which no interval fits (intervals.md)
- [ ] Fix: `at(g, 0) = x` in a function with a `[T]`, refused when `at` gives back a bare `T`
- [ ] `cell(u, 0) = cell(u, 1)`, `middle(u)[0] += middle(u)[1]`: refused, though `u` keeps its size
    - [ ] Decide first: may the body tell that a `mut` call can't grow its list, as for slices (parameters.md)
- [ ] `ps[0] = (10, [])` is told the empty list's type is unknown, though `ps[0]` says it
- [ ] `count(n => [])`, `f: i64 -> List[f64]`, is told `[]`'s type is unknown, though `f`'s type says it
- [ ] `alike(xs, [])`, `alike[T: Equals]`, is told `[]`'s type is unknown, though `xs` says it
    - [ ] The same for an empty struct beside `==`, `k == Stack()`, `stacks == [Stack()]`
- [ ] `z: (f32, i64) = if c then (0.1, 1) else (0.2, 1)` refused, and beside `==` its `0.1` is an `f64`
    - [ ] The same in lists: `xs == (if c then [0.1] else [0.2])`, `xs == [if c then 0.1 else 0.2]`, `xs` a `List[f32]`
    - [ ] The same for a struct with a blank: `p: Pair[f64] = if c then Pair(1, 2) else Pair(3, 4)`
- [ ] `t: (List[i64], i64) = ([], 1)` is told the empty list's type is unknown, though the line writes it
    - [ ] The same for a list whose elements share no type alone, `t: (List[f64], i64) = ([a, n], 1)`, `a` a `u8`
- [ ] A variable called `Window` in one function hides the built-in one from every other (modules.md)
    - [ ] Decide: whether a variable may be called `Window` at all; `Window, door := 3, 4` is refused today
- [ ] A comma after the last parameter, `f(x: i64,) := x`, is taken; undecided, so an error until then (DESIGN.md)
- [ ] Decide: whether an empty slice with written ends, `u[3 .. 2]`, warns as a loop does (intervals.md)
- [ ] Misleading messages, each found by hand
    - [ ] `total, other := 1, 2` with `total` there already: the fix writes `total = 1, 2`, an error itself
    - [ ] `xs.removeWhere(…)` in a loop over `xs` is told to use `removeWhere`
    - [ ] `u[3 .. 2]` is told to write `3 .. 2 by -1`, which no slice takes yet
    - [ ] `u[.. by 2]` and `grid[.., 0]` expect "an expression", where `u[0 .. 4 by 2]` says "isn't built yet"
    - [ ] `rows := []`, `rows[0].append(1)`: the help writes `List[f64]`, where only a list of lists fits
    - [ ] `(5).copy()` is told of a struct's field; on a variable it works
    - [ ] `check r >= 0, "a radius can't be negative"`: four messages, the first the right one
    - [ ] `return` alone, its value indented below: three messages for one mistake
    - [ ] A program's own `Picture` given to `animate`: "gives a Picture, not a Picture"
    - [ ] `peek(a: Ends) := a.end()` is told to write `keep a: Ship`, where its fix writes `keep a: Ends`
    - [ ] `if a`, with `a` of a type `T` or an interface, is told to try `a != 0`
    - [ ] `s == r`, both `Stack()` given nothing yet: "can't mix a Stack[T] and a Stack[T]"
    - [ ] `xs[i], xs[j] = xs[j], xs[i + 0]` is told twice to `.copy()`, never that it is nearly a trade
    - [ ] A plain slice of a slice, `v[1 .. 4][1 .. 2]`, changed: `mut` isn't offered, though it works
    - [ ] `t.row().append(1)` under `r := t.row()` is told twice, once for `t` and once for `t.row()`
    - [ ] A slice of one element is told as "holds 1 elements" at run time
    - [ ] `r: look List[i64] = if c then a else b`, whole names, says "can't be moved", not that they have names
    - [ ] An exchange through a slice written out, `u[0 ..][i].xs, other = other, u[0 ..][i].xs`, is refused; through one named with `mut` it works
- [ ] `xs := [0, 0]`, `xs[0 ..][1] = 2.5`: a slice settles its list, so a decimal through it is refused (lists.md)
    - [ ] The same for a slice filled or given a list, `xs[0 .. 1] = 2.5`, `xs[1 ..] = [1.5, 2]`
    - [ ] The same for a row reached through a slice, `grid[0 ..][0].append(3)`, `grid[0 ..][0][1] = 3`
    - [ ] A length asked or a print two steps in, `grid[0 ..][0].len()`, `xs[0 ..][0 .. 1].len()`, settles the list
    - [ ] Decide: a change through a name or a loop, `row := mut grid[0]`, `for row in mut grid`, settles or waits
- [ ] `same(a: (n: f64, xs: List[f64])) := a`, given an `n` that is an `i64` or a struct for a tuple: crashes
    - [ ] The same with `-> look` written, its type converted: two messages, one offering `-> look look`
- [ ] `const h := Box(Square(true, 2.0))`, `Box[S: Shape]`: a script's `const` asking what a struct does crashes
- [ ] `made(k => [1, 0])` is refused where `f: i64 -> List[f64]` is asked, though `(1, 0)` for a tuple passes
- [ ] An empty list or struct inside a tuple or list doesn't wait: `stacks.append(Stack())`, `p := ([], 7)`
    - [ ] The same for one with a name, `inner := []`, `outer.append(inner)`
    - [ ] Decide: does a list of written numbers in a tuple variable wait, `p := ([0, 0], 7)`, `p[0][0] = 2.5`
- [ ] A left-out default looks at the list it names, `compare(xs, base = xs)`; an error until then (arguments.md)
- [ ] More than some 65,000 types crash the compiler: `Type` holds 16 bits, unchecked; 70,000 unnamed functions did
- [ ] The compiler's own code
    - [ ] Starting a program: Windows failing to resume, stop or wait for it is told, and no wait is endless
    - [ ] `plant.py` counts a plant that doesn't compile as caught when only the random programs run
    - [ ] `toldLater`, marked "taken out before merging", is still in: `checker.h`, `interfaces.cpp`
    - [ ] A comment in `node_kinds.def` puts a parameter's `mut` after the name; it stands before it
    - [ ] No build warnings: four missing initializers in two tests, CMake's reserved target name `codegen`
    - [ ] The messages' lessons in a table of their own: naming one rebuilds 203 of 292 files, 8 min 22 s (laptop)
- [ ] Two functions calling each other: `one(u, 2)[0] = 99` is refused, "`one` may give back a new one"
- [ ] `w.ball = Ball(...)` under `s := oneOf(w.ball, w.other)` is refused, also where `s` is the other
    - [ ] Under a name an `if` picked it is checked while running instead
- [ ] A name an `if` picked costs 0.35 ns a change checked; two sides in one list could share one ([READING_THROUGH_NAMES.md](docs/research/READING_THROUGH_NAMES.md))
- [ ] `print(t.xs, t.grow())` with `t` of an interface is told only once a struct is given, not where written
    - [ ] The same for a function taken by its type, `print(f(g), f(g))`
- [ ] A function's type isn't held to where an argument's type is left out: `f(g)` with `mut g` may grow a slice
    - [ ] An interface's line alike: `loose(p: Plain, mut u) := p.paint(u[0 .. 1])` goes by the method given
- [ ] A tuple can't be a function type's `mut` input: `f: mut (i64, List[i64]) -> nothing` is refused
- [ ] `print(42)` is a 10.5 KB `.exe` (Dec 23 2026), where `README.md` said 8: find what grew
- [ ] The test `oneHelperAtATimeFindsTheSame` failed twice, on a busy laptop: its inner run gives each test 1 s
    - [ ] Acted on only if it fails again
- [ ] `Ball(-1)` in ordinary code, its `check` surely broken, told while compiling, as in a `const` (checks.md)
- [ ] Go looking for more, how planned when the phase starts; each one found gets its line here

## Phase 8: Threads, `shared` and text

Milestone: the particle box on all the processor's cores, a line of text telling how it goes.

- [ ] Threads and parallel loops, before `shared`, whose count they shape; researched first (the user's choice, Dec 12 2026)
    - [ ] Our allocator timed against mimalloc, in the benchmark only (benchmark.md), and against Windows' `malloc`
    - [ ] Decide: the allocator with threads, three ways known ([ALLOCATOR.md](docs/research/ALLOCATOR.md))
- [ ] `shared` and `weak`; arenas (memory.md)
    - [ ] Decide first: what `shared` may change while two names hold one object
    - [ ] Decide first: a struct with a `shared` field, copied in silence or big (memory.md)
    - [ ] No `noalias` on what is `shared`, as two names may reach it (NO_OVERLAP.md)
    - [ ] Decide first: a "nothing" value, which a `weak` name gives once its object is gone (names.md)
    - [ ] Decide: a list of mixed types, `List[HasArea]` (STRUCTS.md)
- [ ] Text, all of it together (the user's choice, Dec 4 2026): written and built, printed beside numbers; researched first
    - [ ] Decide: a printed number's format: an exponent asked for, numbers inside text (numbers.md)
    - [ ] Decide: a struct's own way of printing, and whether `use` lends it (embedding.md)
    - [ ] A `check`'s own message, after a comma (checks.md)
- [ ] Complex numbers and quaternions, small vectors and matrices for games; researched, then decided (DESIGN.md "Still open")
    - [ ] Defining `@`, with matrices
- [ ] Small questions no other step needs, one at a time (DESIGN.md "Still open")
    - [ ] Decide: the first value of `if c then a else b` settling a function's type, as a `return` does
    - [ ] Decide: `->` between true or false and numbers, `n -> bool`
    - [ ] Decide: a function ending by calling itself endlessly, which hangs at `-O2`
    - [ ] Decide: a field's type taken from its default, `mass := 1.0` (STRUCTS.md)
    - [ ] Decide: unpacking a tuple by name; parameters given only by name or only by position
    - [ ] Decide: two operators with a blank taking the same sides, refused where defined or where used (structs.md)
    - [ ] Decide: whether an interface may ask for `x in 0 .. 1` or `n -> T` (interfaces.md)
- [ ] `caracal check`: the messages without building or running (building.md)
    - [ ] Decide: whether a program found in the cache gives its warnings again (command-line.md)
- [ ] The docs' Caracal examples pass `caracal check`, their code blocks marked ```` ```car ````
- [ ] GitHub colours `.car` files as Python, one `.gitattributes` line (Linguist; *from memory*, check first)
- [ ] Bug round, the phase's last step: bugs and gaps found after phase 7

## Phase 9: Errors, modules and tests

Milestone: a project of several files whose tests pass with `caracal test`.

- [ ] A type's own cleanup at its block's end (memory.md), with the first type needing it (the user's choice, Dec 12 2026)
    - [ ] Decide first: files and GPU handles, never copied; how cleanup is written; a `close()` that can fail
- [ ] `try` and `raises`, `import`, `test` blocks, scripts against projects
    - [ ] An error travelling up is a way out too: a `mut` list moved out must be back by then (parameters.md)
    - [ ] Decide first: a project's settings file, its name and format (modules.md)
    - [ ] Decide: how a project, and a script of one file, says which Caracal version it is written for
    - [ ] Decide: a warning for a public function without `-> T` in a project
- [ ] `private`, with its open questions (STRUCTS.md); a private field implements nothing (interfaces.md)
- [ ] `assert`, stopping with the call stack (errors.md, tests.md)
- [ ] `xs.tryReserve(n)`, an error instead of a stop when memory runs out (heap.md)
- [ ] A project's layers, checked by the compiler (modules.md)
- [ ] Looping over a struct's fields while compiling, `fieldsOf` (structs.md)
- [ ] The formatter (syntax.md, names.md)
    - [ ] Decide first: a comma after the last argument or element, `f(a, b,)`, `[1, 2,]`
    - [ ] Decide first: whether `:=`, `=` or a comma may end a line that goes on (lines.md)
    - [ ] Decide first: `√x` without brackets (names.md)
    - [ ] Decide first: whether "needs brackets" shows the user's own code or letters (syntax.md)
- [ ] `caracal fix`: applies the messages' `sure` fixes to the files, lists the rest ([LANGUAGE_VERSIONS.md](docs/research/LANGUAGE_VERSIONS.md))
- [ ] Debug files, DWARF or PDB, to step through Caracal lines in a debugger (building.md, errors.md)
- [ ] Basic editor support: highlighting, `\theta` + Tab
- [ ] Compile time as a timeline file for the browser, LLVM's own profiler ([COMPILE_TIME.md](docs/research/COMPILE_TIME.md))

## Phase 10: Maths on whole lists, and grids

Milestone: the README's pendulum and the heat equation run, their speed measured against numpy and C++.

- [ ] The order `sum` adds in: strict, fixed lanes or free; researched, then decided (the user's choice, Dec 12 2026)
- [ ] `min(xs)` and `max(xs)` of a list, a `nan` as in `min(a, b)` (the user's choice, Dec 24 2026)
- [ ] Maths on whole lists, `xs + ys`, broadcasting, fusion and its three rules, `@`
    - [ ] `each xs > 0` built, with its bracket errors (comparisons.md)
    - [ ] Decide first: the grid `d[i, j]`, its type's name and how it prints (lists.md, list-printing.md)
    - [ ] `x.column`, `x.row` and `grid.reshape(…)` (arrays.md)
        - [ ] Decide first: brackets on `x.column` and `R.T`, as every other calculation has them (calls.md)
    - [ ] Slices with a step, `x[.. by 2]` (intervals.md)
    - [ ] Decide: a loop inside brackets, `sum(s.area() for s in shapes)` (functions.md)
    - [ ] Decide first: a list given to a blank, `double[T: Numeric](x: T)`: per element, or whole as `T` (arrays.md)
    - [ ] Decide first: large arrays of a fixed size, whether there are any, and if so moved or copied (memory.md)
    - [ ] Decimal ranges built, `0.0 .. 1.0 by 0.1` (the user's choice, Dec 24 2026; intervals.md)
    - [ ] Decide: a decimal range by its number of points, numpy's `linspace` (arrays.md)
    - [ ] Decide: a pipe, `data |> clip(0, 1) |> smooth(3)`, once real chains show the need
- [ ] The rest of the everyday maths functions, built in: `exp`, `log`, `tan` and their like (maths.md)
- [ ] Linear algebra, FFT, ODE solvers: ours, C's or Python's; researched first (the user's choice, Dec 12 2026)

## Phase 11: Speed

Milestone: the README's table timed again, each row level with C++ or its reason known.

A phase of its own, after the maths it speeds up (the user's choice, Dec 29 2026). Each speed-up shows its gain in a trial before it is built.

- [ ] `x³` and an `f32`'s `x^y` with FMA, the same digits (SMALL_POWERS.md, POWERS.md)
- [ ] `exp`, `log`, `tan` and their like with FMA, chosen while running as the sine is (runtime.md)
- [ ] Several sines at once for a whole list, only if the digits stay the same; researched first
- [ ] Our own `memcpy`, `memset` and maths functions timed against the C library's, tuned where they lag
- [ ] What a struct's `check` costs in a hot loop, measured (checks.md)
- [ ] Whether tiny lists' blocks show in the time; a `SmallList[T, 8]` only if they do (lists.md)
- [ ] Slowdowns seen but not looked into
    - [ ] LLVM's part of compiling since number types apart: the drum 76 to 84 ms, snake 69 to 73 (laptop)
    - [ ] Structs with sorted fields 4 to 8% slower, jumping around small lists (STRUCTS_IN_LLVM.md)
- [ ] Go looking for more: programs timed, what is slow in each found; each one gets its line here

## Phase 12: REPL, notebooks and hot reloading

Milestone: a running simulation picks up an edited function.

- [ ] One JIT, the compiler's own (Mojo nearly lost its REPL to two); libraries cached compiled (Julia's lesson)
- [ ] Decide first: a later cell using `a` after an earlier one's `b := a` moved it (DESIGN.md)

## Phase 13: Plotting

Milestone: a million points read from a file and plotted live.

- [ ] First, reading CSV and perhaps `.npy` files, so plots show real data; researched first (the user's choice, Dec 12 2026)
- [ ] Calling the system's own functions from Caracal, Windows' first (moved from phase 15, Dec 14 2026)
    - [ ] Decide first, researched: how such a function is declared and called, and what the compiler can check
- [ ] Snake's window (phase 4) made ready for plots: its mouse read, its size changed; researched first
    - [ ] Decide first: whether it has a thread of its own, how its calls, colours and keys are written (window.md)
    - [ ] Decide: whether the window moves to the standard library, once there is `import` (window.md)
- [ ] Drawing in Caracal: smooth lines, points, filled shapes, colours; saved as images
    - [ ] Decide first, researched: every pixel by the processor, or by the graphics card, for millions of points live
- [ ] Text on the axes
    - [ ] Decide first, researched: letters drawn by us from a font, or by Windows
- [ ] The plots: lines, scatter, histograms, heatmaps, redrawn while a simulation runs (plotting.md)
- [ ] Trails in `animate`: Caracal remembers where something has been (the user's go, Dec 30 2026)
- [ ] An animation saved as a video or a picture; researched first (the user's go, Dec 30 2026)
- [ ] After it: maths animations inspired by 3Blue1Brown's and by Jupyter notebooks; researched, then decided (plotting.md)

## Phase 14: Learn website

Milestone: the lessons as web pages, w3schools-style, with "Try it yourself" running in the browser.

- [ ] A message's second `lesson:` line, the page's address (errors.md)

## Phase 15: Standard library and other systems

Milestone: one program runs on Windows and Linux, and as a ClowderOS app.

- [ ] Calling C libraries, researched and decided first: Vulkan (NVIDIA's driver), for ClowderOS's apps and compositor
    - [ ] Decide first: the word for a struct whose fields lie exactly as asked, for C and the GPU (building.md)
- [ ] The rest of files; dictionaries, sets (syntax.md); Linux system calls; ClowderOS
    - [ ] Decide first: hashing a struct by itself, for dictionary keys (STRUCTS.md)
- [ ] The call stack's walker on Linux and ClowderOS: `.eh_frame` read by us, or frame pointers; researched first

## Later and optional

- Units of measure; decide first: new units, units in parameter types, angles (numbers.md)
- One source for CPU and GPU; decide first: how a GPU call is spelled (building.md)
- A Python bridge; self-hosting
- Our own correctly rounded `pow`, `sin`, `cos`, `exp`, `log`, swapped in once equal to LLVM libc's bit for bit, and as fast; `x^k` exact past 2⁵³ too (powers.md)
- A `writing-caracal` skill for deeper detail than the cheat sheet, once the language needs it (the user's idea)
- Our own back end, only if a fast linker and LLVM's quickest mode aren't fast enough (Zig and Odin: years of work)
- Before the first public release, decide: the compiler keeps compiling old versions, or only converts them
- From that release on, `caracal migrate`: old programs rewritten for a new version ([LANGUAGE_VERSIONS.md](docs/research/LANGUAGE_VERSIONS.md))
- A licence, once Caracal is usable; none until then (the user's choice, Dec 1 2026)
