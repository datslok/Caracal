# The live plot beside an animation

Part of [Caracal's design](../DESIGN.md): what `animate` plots while [a simulation is shown moving](animations.md). Every decision here is the user's, made on Dec 30 2026. A plot alone: [plotting](plotting.md).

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

**One line in one colour is built first** (the user's choice, the same day).

## How its axes grow

**The user's choice, Dec 31 2026: the plot shows the whole run, and an axis grows in jumps, to a round number with a little room beyond the curve.** Not built yet:

- **The curve stands still between two jumps** and grows into the empty part.
- **A little room is always left** (the user's wish), so the curve never touches the plot's edge.
- **An axis never shrinks.**
- **What is drawn stays drawn:** a picture costs what is new in it, however long the run. Only when an axis jumps is the whole curve drawn again, thinned: points on a nearly straight stretch become one line, a quarter of a pixel off at most, which suits a curve that turns back too. Every point is still kept.

**Why:** a million points then cost a picture under 1 ms instead of 33 to 66 ([measured](../research/LONG_LIVE_PLOT.md)). Weighed: an axis that always ends at the newest point, so the plot is always full, but the whole curve squeezes together all the time and is drawn again at each picture.

**The user's choice, Dec 31 2026, their own idea: the plot may instead follow the newest part of the run,** with room ahead of it, the oldest part fading away. A setting; `follow` is its working name. Not built yet:

```
settings := AnimationSettings(x = -1.2 .. 1.2, y = -1.2 .. 0.2, plot = PlotSettings(follow = 10))    # the newest 10 seconds
```

- **The room ahead** is a tenth of the time shown, chosen by Caracal; a plot that isn't against the time needs none, as nothing slides.
- **Only the oldest quarter fades,** the rest keeps its full colour.
- **The axis upwards grows in jumps** and never shrinks, as above.

**Why:** in a long simulation, watched for 30 minutes, one may only care about the last 10 seconds (the user's reason). It draws only the part shown, and a swing keeps its width. A phase portrait becomes a trail that shows which way it goes.

**Still open:** what happens when the number of points changes while it runs, as one pendulum taken out would join the next one's line to another's (ChatGPT's question; its proposal is an error); several live plots beside one animation; line or dots, here and in a plot alone; the colour of one curve in a plot alone.
