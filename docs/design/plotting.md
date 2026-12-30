# Plotting

Part of [Caracal's design](../DESIGN.md). Every decision here is the user's, made on Dec 1 2026 unless a section says otherwise.

## Our own plotting library

**Rule (the user's): plotting is Caracal's own library, written in Caracal; no bridge to Python's matplotlib.**

```
t := 0 .. 10 by 0.01
plot(curve(t, sin(t)))
```

- **Starts with the basics:** lines, scatter plots, histograms, heatmaps, saving as images. A rarer kind of plot is added when it's needed.
- **Fast and live:** millions of points, and drawing while a simulation runs.
- **Animations** (the user's ask, Dec 3 2026): a physics simulation is seen moving live, its plot redrawn as each step runs, not only a picture at the end. Phase 5's milestone, a pendulum swinging beside its own live plot, is this.
- **A quick and basic version first, as phase 5** (the user's choice, Dec 29 2026), so the examples can be watched: lines from lists, axes that fit themselves, and digits, minus and dot drawn by us. Histograms, heatmaps, zooming, saved images, files and the graphics card wait for phase 13, which may replace anything in the quick version.
- **Explaining animations, later** (the user's wish, Dec 8 2026): more capable animation features or libraries, inspired by how 3Blue1Brown makes his maths videos (Manim, his Python library *(from memory)*) and by Jupyter notebooks. What that means in Caracal is still open: researched, then decided, once live plots work.
- **No library for the window either:** it is asked of the system directly, Windows' own functions there, as printing is ([how it's built](building.md)); the plot in it is drawn by our own code. So calling the system's functions from Caracal comes before plotting (the user's go, Dec 14 2026). Still open: who draws the letters, and whether the graphics card does the drawing.
- **Everywhere Caracal runs,** ClowderOS included, with no Python installed.

**Why:** quick prototyping rarely needs unusual plots (the user's experience), and a bridge would need Python installed, pass big data across slowly, and mix two languages' errors.

## A plot alone in its window

**The user's choice, Dec 30 2026: `plot` is given its curves, as many as one likes, or a list of them.** Not built yet; `curve` is its working name:

```
plot(curve(times, angles))                          # one
plot(curve(times, angles), curve(times, speeds))    # several, on the same axes
plot(curves)                                        # a list, collected in a loop
```

- **One call is the whole plot:** its axes fit themselves, it opens a window, and the program waits until that is closed. A second `plot` after it starts afresh, so there is no `show()` to forget.
- **`curve(xs, ys)` gives a [`Picture`](#one-function-animates-a-simulation),** the same as in an animation. It only looks at the lists, so they can be used again.
- **It asks for something new in the language,** in every function and not for `plot` alone: [any number of arguments](arguments.md). Until then `plot` isn't built; the animations come first (the user's choice, the same day).

**Why:** nobody should have to know about `overlay`, or about lists, to see a curve or two (the user's reason); a list is met only by someone who made one, as in a loop over starting values. Weighed ([research](../research/PLOTS.md)):

- **`plot(times, angles)`, once a line, then `show()`,** the sketch of Dec 1 2026, whose feel the user liked. But a forgotten `show()` shows nothing, with no message, and the lines have to gather in a hidden plot, while [functions never see a script's variables](consts.md).
- **`graph := Plot()`, `graph.add(times, angles)`, `graph.show()`:** nothing hidden, but three lines for one curve, and a `show()` to forget.
- **`plot(overlay([…]))`** and **always a list, `plot([curve(times, angles)])`:** nothing new in the language, but more to know for the simplest plot.

**The user's choice, Dec 30 2026: `plot` may be given a settings struct too,** as `animate` is; `PlotSettings` is its working name. Not built yet:

```
settings := PlotSettings(width = 1920, height = 1080, y = -2 .. 2)
plot(curve(times, angles), curve(times, speeds), settings = settings)
```

- **It may always be left out,** as every setting has a default: the axes fit themselves, and `x` and `y` are given only to choose them. In `animate` the view must be said.
- **It is given by name,** as `print`'s `decimals` is, since every place of `plot` is a curve.
- **A struct of its own,** as `AnimationSettings` demands a view and holds a speed, which a plot has no use for.
- **It holds what is true for the whole plot:** the window's size, the axes' ranges, the background, and titles once there is text. What belongs to one curve is said in `curve(…)`.

## One function animates a simulation

**Rule (the user's, Dec 30 2026): a simulation is animated by one function of Caracal's, perhaps with some settings, and everything else is handled outside the program.** Not built yet.

**Why:** "a physicist shouldnt need to know how to make an animation to be able to do it in caracal" (the user's words). They had noticed that the ideal gas was cluttered with animation code: 32 of its 100 lines that aren't blank only draw. Weighed: the program keeps its loop and Caracal only scales and places what is drawn, 6 lines instead of 32; what happens each frame is then seen in the program, but the loop is still written in every simulation.

**The user's choice, Dec 30 2026: it needs no control while it runs, and nothing beyond 2D, for now.** A program steered by keys writes its own loop, as snake does.

**The user's choice, Dec 30 2026: it is `animate(state, step, draw, settings)`,** what it is, how it changes, and how it looks; the settings, chosen after, are further down. `step` and `draw` are functions, unnamed or with names of the program's own:

```
animate(gas, step = g => g.step(0.01), draw = g => dots(g.particles, g.size), settings = settings)

moveGas(mut g: Gas) := g.step(0.01)
drawGas(g: Gas) := dots(g.particles, g.size)
animate(gas, moveGas, drawGas, settings)
```

**Why:** it asks nothing of the simulation, which may be a struct, a list or a number, with or without a time: a drum's two lists that swap, or a formula of `t`. Weighed: a method `picture(self)` in the simulation, the shortest call, but drawing is then back inside the physics; `animate` calling `step(dt)` and reading `time` itself, which only some simulations have. Of the names, `move` says too little for a drum or a magnet's spins, and `picture` sounds as if it took a picture, not the function making one ([research](../research/PLOTS.md)).

**With it** (told to the user before the choice):

- **The starting state is drawn before the first step,** or the initial conditions are never seen.
- **The state is really moved on,** so it can be used afterwards, as the ideal gas's table does. A second `animate` goes on from there, and the state has to be a variable: `animate(Pendulum(1.2), …)` is an error.
- **`draw` only looks at the state** and gives one `Picture`, the one type for all that can be shown: dots, curves, surfaces, lines, circles and squares.
- **`overlay([rod, bob])` lays pictures over each other,** the last on top, and gives one picture. Not `+`: order matters here, and an operator only looks at its sides, so adding many one by one would copy each time.
- **The time step stays in the program's own `step`.** How many steps a picture takes is counted, not timed, so a slow computer plays slower but gives the same numbers.

**The user's choice, Dec 30 2026: the settings are a struct,** given last, with a default for everything but the view; `AnimationSettings` is its working name:

```
settings := AnimationSettings(x = 0 .. 2, y = 0 .. 1, width = 1920, height = 1080)
animate(gas, stepGas, drawGas, settings)
```

It holds what is true for the whole animation: the window's size, frames per second, the speed, the background, a default style. A shape or a curve says its own colour and label, as [in a window](window.md). **Why:** many more settings are expected; the state, `step` and `draw` stay in sight however many there are, and a set of them is named once and used again. Weighed: settings straight in the call, `stepsPerFrame = 10`, shorter for one or two, but written out again for each animation.

**The user's choice, Dec 30 2026: the program says how much of the world is shown, for now, in the settings struct;** zooming, panning and the like can come later. Not built yet. **Why:** a view fitted to each picture would change size as a pendulum swings. Weighed: a view that only grows, with nothing to say but a zoom now and then; and running the simulation once unseen to find its reach, steady, but with a wait first and an end that must be known.

**The user's choice, Dec 30 2026: the view is two intervals, from where to where in each direction:**

```
settings := AnimationSettings(x = -1.5 .. 1.5, y = -1.5 .. 0.5)
```

**When its shape isn't the window's, it is fitted in the best way possible,** "like an ultra widescreen video played on a 16:9 monitor" (the user's words): all of it is seen, as large as the window allows, one scale in both directions, and what is left of the window stays empty.

**Why:** it reads as a graph's axes do, and the edges are seen in the program. Weighed: a middle and a width, `center = (0, -0.5), across = 3`, which always has the window's shape and moves like a camera, but its edges have to be worked out ([research](../research/PLOTS.md)).

**The user's choice, Dec 30 2026: the view must be said,** so `animate` without settings is an error, and so are settings without `x` and `y`. This changes the same day's choice that the settings may be left out. **Why:** nobody gets a half-empty window and wonders why, and it can be loosened later with no old program breaking. Weighed: a standard view from -1 to 1 both ways, so the shortest call works, but half of a gas 2 wide is then out of sight, and planets altogether, with no message. Left out: fitted to the first picture, which a pendulum starting at one side swings out of.

**The user's choice, Dec 30 2026: it ends when a condition on the state is true,** given in the call as `until`. Not built yet:

```
animate(pendulum, p => p.step(0.01), swing, settings, until = p => p.time >= 20)
animate(ball, b => b.step(0.01), dot, settings, until = b => b.height <= 0)
```

**Why:** it says what is meant, and it can stop at an event, as a ball landing, with no length known beforehand. Weighed: a number of steps in the settings, `steps = 2000`, always exact and fit for a simulation without a time, but worked out by hand from the time step ([research](../research/PLOTS.md)). A sum of time steps is rounded, so a condition on time may take one step more: up to 10 by 0.01 takes 1,001.

**The user's choice, Dec 30 2026: with no `until` it goes on forever,** until the window is closed. **Why:** `animate` has the loop, so nothing else says how many steps there are, and a pendulum or planets have no end of their own. Weighed: an error, as for the view, so that every calculation has a length; but a missing end only means that it keeps moving.

**The user's choice, Dec 30 2026, "a good place to start": several simulations are animated by describing one,** and Caracal moves, draws and places them all. Not built yet; `animateAll` is its working name:

```
show(gas: Gas) := dots(gas.particles, gas.size)
settings := AnimationSettings(x = 0 .. 2, y = 0 .. 1)
animateAll(gases, g => g.step(0.01), show, settings)
```

- **Caracal picks the number of columns that makes the places largest,** filled in the list's order, left to right, then down, with equal gaps, the whole in the window's middle. It goes by the view, the window and the number of simulations, never by what moves, so the places stay put.
- **All have the same view,** so sizes can be compared: a place is as large as the view, and a gas half as wide fills half of it.
- **An `until` counts for each one:** each stops at its own end, and the animation ends when the last one stops.
- **A name of its own,** as a function has one version, and a single simulation may itself be a list, as a drum is.

**Why:** Caracal should "handle as much of the complexity as possible so the guy trying to look at his physics doesnt have to know about it" (the user's words). Weighed, both with `animate` and a list as its state: `column([row([…]), row([…])])`, laid out like the window, which the user found overly complex; and each picture moved by hand in one world, exact, but the places and gaps are worked out by the program ([research](../research/PLOTS.md)).

**The user's choice, Dec 30 2026: how fast it plays is said by `time` and `speed`, and both may be left out.** Not built yet:

```
stepPendulum(mut p: Pendulum) := p.step(0.001)

settings := AnimationSettings(x = -1.2 .. 1.2, y = -1.2 .. 0.2, speed = 2)
animate(pendulum, stepPendulum, drawPendulum, settings, time = p => p.time)
```

| Written | What is seen |
|---|---|
| neither | 60 steps a second |
| `time` | real time |
| `time` and `speed = 2` | twice real time |
| `speed = 2` | 120 steps a second |

- **`time`, in the call, shows where the simulation keeps its clock.** Before each picture Caracal takes steps until the clock has caught up with the screen, so no one works out steps per picture. It may be any number that grows: `time = m => m.flips` with `speed = 200` shows 200 flips a second.
- **`speed`, in the settings, is 1 when left out.**
- **A step that doesn't move the time forward stops the program with an error,** or Caracal would step for ever, waiting for the clock (found by ChatGPT, whose answer the user pasted).
- **Frames per second stays a setting,** and only decides how smooth it looks.

**Why:** the time step decides how accurate the physics is, so it stays in the program's own `step`, and changing it never changes how fast the animation looks. Weighed: the time step in the settings, handed to `step` as `dt`, so Caracal knows the time by itself, but an animation's setting would then change the physics, and a magnet's spins have none; and `stepsPerSecond`, fit for every simulation, but worked out by hand, and beside `speed` one of the two would be ignored in silence ([research](../research/PLOTS.md)).

**The user's choice, Dec 30 2026: a live plot beside the picture is asked for with `plot`, and Caracal keeps its points.** Not built yet:

```
animate(pendulum, stepPendulum, drawPendulum, settings, time = p => p.time, plot = p => (p.time, p.angle))
```

- **It gives a point,** across and up, so anything is plotted against anything: `plot = p => (p.angle, p.speed)` gives a pendulum's phase portrait.
- **Caracal asks for it at every step** (the user's choice, the same day; brought by ChatGPT, whose answer the user pasted), not only at each picture: 1,000 points a second with steps of 0.001, so no peak between two pictures is missed, and the curve is the same at any `speed`. A long run has more points than the plot has room for, so what is drawn is thinned out, never what is kept.
- **Caracal keeps the points,** places the plot beside the picture, and fits its axes.
- **A line is drawn from each point to the next, in the order they came,** so it may turn back on itself. Only dots, for values that jump, are a choice to come.

**Why:** the program says what to see and keeps no lists for it, and a graph is just the points `(t, f(t))`. Weighed: only what goes up, `plot = p => p.angle`, always against the time, shorter, but with no phase portrait ([research](../research/PLOTS.md)).

**The user's choice, Dec 30 2026: several lines in the live plot are a list of points,** one for each line. Not built yet:

```
plot = p => (p.time, p.angle)                                      # one line
plot = p => [(p.time, p.kinetic()), (p.time, p.potential())]       # several lines
```

**Why:** `( )` is one point and `[ ]` several of the same thing, as `plot` takes a list of curves; a loop can make one point for each pendulum, however many there are; and each line has its own value across, so two pendulums' phase portraits fit in one plot. One line stays as it was. Weighed: a tuple of points, `((…), (…))`, written down first, until the user asked why it wasn't a list, but its length has to stand in the program; more numbers in one row, `(p.time, p.kinetic(), p.potential())`, shorter, but it reads as a point in 3D and all lines share what goes across; and `[point(p.time, p.kinetic(), red), …]`, each colour beside its line, but one line then needs the list too ([research](../research/PLOTS.md)).

**The user's choice, Dec 30 2026: the live plot's settings are a `PlotSettings` inside the animation's,** and may be left out (ChatGPT's idea, pasted by the user):

```
settings := AnimationSettings(x = -1.2 .. 1.2, y = -1.2 .. 0.2, plot = PlotSettings(colors = [red, blue]))
```

**Why:** `animate` still has one settings struct, and what is added to plots later works in both. Weighed: `plotColors = […]` in `AnimationSettings`, which would repeat every plot setting there. A setting with no meaning beside an animation, as the window's width, is to be an error, not ignored (told to the user before the choice).

**One line in one colour is built first** (the user's choice, the same day); several wait until a function given may give back one thing or a list of them.

**The user's choice, Dec 30 2026: a shape's size is in the same units as its position,** and each shape says its size and colour in its own call, in the order of [the window's](window.md): `line(start, end, thickness, color)`, `circle(center, radius, color)`. Not built yet:

```
drawPendulum(p: Pendulum) :=
    bob := (p.length * sin(p.angle), -p.length * cos(p.angle))
    return overlay([line((0, 0), bob, 0.02, grey), circle(bob, 0.08, red)])
```

- **In metres, the rod is 2 cm thick;** shown from twice as far, it looks half as thick, as everything else does.
- **What is too small to see is drawn larger by the program,** as planets are: with a view 3 AU high in a window 1080 dots high, the Earth's radius is 0.015 dots.
- **A curve in a plot is the exception, its thickness in dots of the screen** (told to the user before the choice): its two axes may be seconds and radians.

**Why:** it is geometry, a circle at `(1, 0)` with radius 0.5 reaching from 0.5 to 1.5 whatever the 1 stands for. Weighed: always SI, the user's first thought, but the planets are in AU, a magnet's spins have no metres, and until [units](numbers.md#units-of-measure) are built nothing could check it. Once they are, a position and a size could be checked to be both lengths.

**Still open:** what happens when the number of points changes while it runs, as one pendulum taken out would join the next one's line to another's (ChatGPT's question; its proposal is an error); several live plots beside one animation; line or dots, here and in a plot alone; the colour of one curve in a plot alone.

## The program keeps a live plot's points

**The user's choice, Dec 30 2026, for a program with its own loop: it keeps the points in lists of its own, and hands the lists over each frame.** In `animate`, chosen later that day, [Caracal keeps them](#one-function-animates-a-simulation). Not built yet; the names, and how the plot is placed, are not decided:

```
times.append(time)
angles.append(angle)
window.plot(times, angles, corner, size, blue)
window.show()
```

**Why:** the same kind of call draws a finished calculation and a live one, the lists stay the program's, to measure or print, and it fits a program that has the loop and [says everything in each call](window.md). Weighed: a plot that keeps the points, given one at a time, `graph.add(time, angle)`, as in VPython: no lists to look after, and `x` and `y` always arrive together, but lists already filled need a second way in. It can be written on top of this one later ([research](../research/PLOTS.md)).
