# Plotting

Part of [Caracal's design](../DESIGN.md). Every decision here is the user's, made on Dec 1 2026 unless a section says otherwise. A simulation shown moving, and the live plot beside it: [animations](animations.md).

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
- **`curve(xs, ys)` gives a [`Picture`](animations.md),** the same as in an animation. It only looks at the lists, so they can be used again.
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

## The program keeps a live plot's points

**The user's choice, Dec 30 2026, for a program with its own loop: it keeps the points in lists of its own, and hands the lists over each frame.** In `animate`, chosen later that day, [Caracal keeps them](animations.md). Not built yet; the names, and how the plot is placed, are not decided:

```
times.append(time)
angles.append(angle)
window.plot(times, angles, corner, size, blue)
window.show()
```

**Why:** the same kind of call draws a finished calculation and a live one, the lists stay the program's, to measure or print, and it fits a program that has the loop and [says everything in each call](window.md). Weighed: a plot that keeps the points, given one at a time, `graph.add(time, angle)`, as in VPython: no lists to look after, and `x` and `y` always arrive together, but lists already filled need a second way in. It can be written on top of this one later ([research](../research/PLOTS.md)).
