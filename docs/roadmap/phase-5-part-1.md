# Phase 5: finished steps, part 1

Moved here from `ROADMAP.md` by `tools/roadmap.py`, each under the steps it belongs to.

**Phase 5**

- [x] A lesson on tuples, number 4, after Functions; the page shown to the user first (lessons.md): `tuple-lesson`

**A `const` can be a tuple or a struct, `const green := (40, 200, 80)`, so functions see a program's colours**

- [x] Tuples (syntax.md): `const-tuples`
    - [x] A number read from one stays a written number, `x: u8 = green[0]` (syntax.md)
- [x] Structs, one breaking its own `check` told while compiling (syntax.md): `const-structs`
- [x] A struct leaving a field to its default, `const ball := Ball(1)` (consts.md): `const-struct-defaults`

**Phase 5**

- [x] A `const` can be a tuple or a struct, `const green := (40, 200, 80)`, so functions see a program's colours
    - [x] Snake's colours made `const`s: `snake-const-colors`

**Shapes in the window: smooth lines and filled circles, beside the squares; researched first**

- [x] How a place is given: a point, `(x, y)` (`window-shapes`, the user's choice, Dec 30 2026; window.md)
- [x] Decided: a struct passes as a tuple with its fields (`struct-as-tuple`, the user's choice, Dec 30 2026)
- [x] Built: a struct passes where a tuple with exactly its fields is expected (`struct-passes-as-tuple`, Dec 30 2026)
- [x] Built: a written list takes the type it is given, element by element (`written-list-takes-its-type`, Dec 30 2026; written-lists.md)

**Phase 5**

- [x] The window's file sees only its own names, so `const width := 480` works (modules.md): `window-names-apart`

**Shapes in the window: smooth lines and filled circles, beside the squares; researched first**

- [x] Decided: y grows up, from an origin the program places (`window-origin`, the user's choice, Dec 30 2026; window.md)
- [x] Built: `origin`, y growing up, and `window.square` given a point: `window-origin` (window.md)
    - [x] Snake drawn and steered with y growing up
- [x] Decided: a line's ends are round (`window-lines-circles`, the user's choice, Dec 30 2026; window.md)
- [x] Built: `window.line` and `window.circle`, smooth: `window-lines-circles` (window.md)

**Phase 5**

- [x] Shapes in the window: smooth lines and filled circles, beside the squares; researched first
    - [x] The ideal gas moving on screen while it is measured, its checks kept (window.md): `ideal-gas-window`
- [x] A session's start no longer tells of a missing delete guard (hooks.md): `drop-guard-reminder`
- [x] A mistake at 10: every example shown to the user is run first (`CLAUDE.md`, rule 1): `run-shown-examples`

**A basic plot, written in Caracal: one or more lines from lists, axes that fit themselves (plotting.md)**

- [x] Fix first: a mistake in a step crashes the compiler beside an unnamed function: `given-beside-a-mistake`

**Animations, before a plot alone (the user's choice, Dec 30 2026; animations.md)**

- [x] Decided: a shape's size in the units of its position, its colour in its own call (animations.md)
- [x] Decided: the live plot has a point for each line, its `PlotSettings` inside the animation's (animations.md)
- [x] Decided: `animate` closed before its `until` is true stops the program (animations.md)
- [x] Decided: `until` is checked after each step, never before the first (animations.md)
- [x] Decided: an interval's ends are read as `start` and `end` (intervals.md)
- [x] Fix first: a function given beside a left-out default that is a function crashes the compiler: `default-function-crash`
- [x] Fix first: a left-out default naming a list empties it, `show(x, p = x)`: `default-takes-list`
- [x] A table test of calls: each way to give an argument with each kind of parameter: `every-call-table`
- [x] `x.start` and `x.end` of an interval: `interval-ends` (intervals.md)
- [x] `animate(state, step, draw, settings)`, `line`, `circle`, `overlay`, in a Caracal file of their own: `animate` (PLOTS.md)
    - [x] A pendulum in `examples/`
- [x] `T*`, none, one or a list: what a function takes, gives back, and a function given gives: `one-or-many` (one-or-many.md)
- [x] `draw` gives one shape or a list, laid over each other by `animate`: `one-or-many` (animations.md)
- [x] Its background colour, `background` in `AnimationSettings`, black when left out: `animate-background`
- [x] A shape's colour may be left out, `color` in `AnimationSettings`: `default-color` (animations.md)

**Phase 5**

- [x] The planets' barycenter at rest, and their masses counted in Kepler's law: `planets-barycenter`

**Animations, before a plot alone (the user's choice, Dec 30 2026; animations.md)**

- [x] A line's thickness in pixels, 2 when left out; the pendulum rewritten: `line-pixels` (shapes.md)
- [x] `dots` and `box`: `dots-and-box` (shapes.md)
- [x] `animateAll`, several simulations at once (animations.md): `animate-all`
    - [x] A window drawn in only within a box, so no shape reaches into the next view (desktop-window.md)
    - [x] `examples/ideal_gas.car` rewritten with `animateAll`, `dots` and `box`
- [x] Decided: the live plot's axes grow in jumps, only what is new drawn; following a setting (live-plot.md)

**Animations, before a plot alone (the user's choice, Dec 30 2026; animations.md) > Its live plot, `plot = p => (p.time, p.angle)`, one line in one colour, with axes that fit themselves**

- [x] A curve kept on the window from picture to picture, its edges staying smooth (LONG_LIVE_PLOT.md)
- [x] Decided: half the window each, `portion` and `aspect` in `PlotSettings` (live-plot.md)
- [x] Decided: a calm start, an empty frame for a second, an axis at least doubling (live-plot.md)
- [x] `plot` in `animate`, with `portion` and `aspect`, axes growing in jumps, a long curve thinned

**Animations, before a plot alone (the user's choice, Dec 30 2026; animations.md)**

- [x] Its live plot, `plot = p => (p.time, p.angle)`, one line in one colour, with axes that fit themselves
    - [x] Its bounds set in `PlotSettings`, for both axes or one (the user's ask, Dec 31 2026)
        - [x] Decided: `x = 0 .. 20, y = -1.5 .. 1.5`, either or both, and they hold (live-plot.md)
- [x] The live plot follows the newest part, the oldest fading, `follow = 10` in the simulation's time (live-plot.md)
- [x] Round numbers along the axes, only digits, minus and dot, drawn by us; titles and labels wait for text
    - [x] The digits as lines, and which numbers an axis gets, its power of ten once (live-plot.md)
    - [x] Their room and place beside the live plot, wide numbers moving its left side

**Animations, before a plot alone (the user's choice, Dec 30 2026; animations.md) > The drum, the planets with trails and the two slits moving on screen, their calculations and checks kept**

- [x] The planets' table line split into named steps: `body`, `d`, `measured`, `predicted` (BUILDLOG.md)

**Animations, before a plot alone (the user's choice, Dec 30 2026; animations.md)**

- [x] Trails: Caracal remembers where something has been (moved from phase 13, the user's choice, Dec 31 2026)
- [x] The planets moving on screen with trails, their table and checks kept; the benchmark's source follows
    - [x] Their test runs the animation to its end, unseen

**Phase 5**

- [x] Only examples changed: the suite runs what reads them, nothing else (testing.md)

**Animations, before a plot alone (the user's choice, Dec 30 2026; animations.md) > The drum and the two slits moving on screen, their calculations and checks kept**

- [x] Decide first, researched: how a coloured surface is drawn in `animate` (shapes.md)
    - [x] What it is given: a grid, and a function giving each point's number
    - [x] Where it lies, and whether that may be left out
    - [x] Its colours, chosen from pictures
    - [x] Which number gets the strongest colour: `z`, a third axis
    - [x] Blocks or smooth between the points: smooth, with a setting for blocks
- [x] `surface` built (shapes.md)
    - [x] Its tests
    - [x] The shape itself, its colours drawn by the runtime

**Phase 5**

- [x] Animations, before a plot alone (the user's choice, Dec 30 2026; animations.md)
    - [x] The drum and the two slits moving on screen, their calculations and checks kept
        - [x] The drum: its table first, then watched until closed: `moving-drum-slits`
        - [x] A box around the drum, as around every boundary (the user's rule, Jan 1 2027; shapes.md)
        - [x] The three slit experiments side by side, as the gases (the user's choice, Jan 1 2027; BUILDLOG.md)
            - [x] Their tests
- [x] The slits' animation runs longer, so the pattern is seen (the user's ask, Jan 1 2027): `longer-slits`
- [x] Claude's photos of a window taken unseen, and a hook against windows popping up (the user's go, Jan 1 2027): `hidden-photos`
    - [x] Their tests

**Several lines in the live plot, `[(x, y), (x, z)]` (live-plot.md)**

- [x] Decided: the number of points changing while it runs stops the program (live-plot.md)
- [x] Several lines, each in a colour of its own, `colors` in `PlotSettings`, and the stop
- [x] Their cost measured, and their tests quicker: the animations compared are one program
- [x] Decided: each line the next colour of a list of eight, where no `colors` are said (live-plot.md)
- [x] Its messages name a point or a list of them, where `plot` gives something else
