# The live plot beside an animation

Part of [Caracal's design](../DESIGN.md): what `animate` plots while [a simulation is shown moving](animations.md). Every decision here is the user's, made on Dec 30 2026 unless it says otherwise. A plot alone: [plotting](plotting.md).

**The user's choice, Dec 30 2026: a live plot beside the picture is asked for with `plot`, and Caracal keeps its points.** Built Dec 31 2026, for one simulation:

```
animate(pendulum, stepPendulum, drawPendulum, settings, time = p => p.time, plot = p => (p.time, p.angle))
```

- **It gives a point,** across and up, so anything is plotted against anything: `plot = p => (p.angle, p.speed)` gives a pendulum's phase portrait.
- **Caracal asks for it at every step** (the user's choice, the same day; brought by ChatGPT, whose answer the user pasted), not only at each picture: 1,000 points a second with steps of 0.001, so no peak between two pictures is missed, and the curve is the same at any `speed`. A long run has more points than the plot has room for, so what is drawn is thinned out, never what is kept.
- **Caracal keeps the points,** places the plot beside the picture, and fits its axes.
- **A line is drawn from each point to the next, in the order they came,** so it may turn back on itself. Only dots, for values that jump, are a choice to come.

**Why:** the program says what to see and keeps no lists for it, and a graph is just the points `(t, f(t))`. Weighed: only what goes up, `plot = p => p.angle`, always against the time, shorter, but with no phase portrait ([research](../research/PLOTS.md)).

**The user's choice, Dec 30 2026: several lines in the live plot are a list of points,** one for each line. Built Jan 1 2027:

```
plot = p => (p.time, p.angle)                                      # one line
plot = p => [(p.time, p.kinetic()), (p.time, p.potential())]       # several lines
```

**Why:** `( )` is one point and `[ ]` several of the same thing, as `plot` takes a list of curves; a loop can make one point for each pendulum, however many there are; and each line has its own value across, so two pendulums' phase portraits fit in one plot. One line stays as it was. Weighed: a tuple of points, `((…), (…))`, written down first, until the user asked why it wasn't a list, but its length has to stand in the program; more numbers in one row, `(p.time, p.kinetic(), p.potential())`, shorter, but it reads as a point in 3D and all lines share what goes across; and `[point(p.time, p.kinetic(), red), …]`, each colour beside its line, but one line then needs the list too ([research](../research/PLOTS.md)).

**The user's choice, Jan 1 2027: the number of points stays the same for the whole run.** A step giving fewer or more stops the program, which says how many there were and are. A line that ends gives `nan` from then on, and the others go on:

```
for p in r.pendulums do points.append((r.time, if p.isGone then nan else p.angle))
```

**Why:** a line is then the same thing in the same colour all the way, and a plot that quietly shows the wrong pendulum is worse than one that stops. Allowing more later breaks no program. Weighed: every line broken at the change and new ones begun, so things come and go freely, but the third pendulum goes on in the second's colour and nothing says so. Left out: joining them by their place in the list, with a false jump as well ([research](../research/CHANGING_LINES.md)).

**The user's choice, Jan 1 2027, from pictures: where no colours are said, each line takes the next of a list:** blue, orange, green, yellow, pink, a brighter green, violet and red, then from the first again. One line is blue as before. **Why:** several lines are mostly asked for to be compared, and the three energies of a pendulum are told apart with nothing written. Weighed: all in one blue, as shapes have one colour, so a hundred pendulums look like one group, but the energies can't be told apart; and shades of one blue from light to dark, which show the order of any number of lines, but neighbours look alike and the last are hard to see on black. Any two neighbours differ for the colour-blind too (checked by a script); three of the eight are pale on white.

Told to the user before the choice:

- **Fewer `colors` than lines start over too,** so `colors = [red]` makes every line red.
- **An empty list** is as leaving it out.

As built, told to the user, not reviewed:

- **The lines share both axes,** which fit them all, and a later colour lies above an earlier one.
- **A list of points needs decimals:** `[(m.time, m.hits), …]` with a whole number `hits` is refused, `m.hits * 1.0` is taken, though one line takes either (phase 7).
- **The settings hold a list now,** so they are lent and moved, not copied: a function that puts a `PlotSettings` it was given into an `AnimationSettings` says `keep`, which the message tells.

**The user's choice, Dec 30 2026: the live plot's settings are a `PlotSettings` inside the animation's,** and may be left out (ChatGPT's idea, pasted by the user):

```
settings := AnimationSettings(x = -1.2 .. 1.2, y = -1.2 .. 0.2, plot = PlotSettings(colors = [red, blue]))
```

**Why:** `animate` still has one settings struct, and what is added to plots later works in both. Weighed: `plotColors = […]` in `AnimationSettings`, which would repeat every plot setting there. A setting with no meaning beside an animation, as the window's width, is to be an error, not ignored (told to the user before the choice).

**One line in one colour was built first** (the user's choice, the same day).

## How the window is shared

**The user's choice, Dec 31 2026: the picture and the plot get half of the window each, the plot as tall as the window,** seen beside the two others in a real window. The plot stands to the right. Two settings change it, the user's idea:

```
settings := AnimationSettings(x = -1.2 .. 1.2, y = -1.2 .. 0.2, plot = PlotSettings(portion = 0.6, aspect = 1.5))
```

- **`portion` is the plot's part of the window's width,** 0.5 when left out. It is exact: a narrow picture leaves its place partly empty, and gives nothing to the plot.
- **`aspect` is how many times wider than high the plot is.** Left out, the plot fills its part. Said, it is as large as fits, in the middle of its part.
- **A `portion` outside 0 to 1, or a negative or endless `aspect`,** stops the program where the settings are made (told to the user before the choice).

| Written, in a window of 960 by 540 | Width for the picture | The plot |
|---|---|---|
| nothing | 480 | 396 by 468 |
| `aspect = 1.5` | 480 | 396 by 264 |
| `aspect = 1` | 480 | 396 by 396 |
| `portion = 0.6` | 384 | 492 by 468 |
| `portion = 0.6, aspect = 1.5` | 384 | 492 by 328 |

**Why:** half each works for a view of any shape, and `aspect` calms steep waves, or makes a phase portrait square. Weighed: a plot as tall as the picture, the two in one row, but a flat view then gives a flat plot; and two thirds for the picture, larger, but the waves crowd together soonest. The name `aspect` is ChatGPT's, pasted by the user, over `ratio`: "ratio of what?" (the user's words). In matplotlib, [`set_aspect`](https://matplotlib.org/stable/api/_as_gen/matplotlib.axes.Axes.set_aspect.html) is the scale of the axes instead, and [`set_box_aspect`](https://matplotlib.org/stable/api/_as_gen/matplotlib.axes.Axes.set_box_aspect.html) the height over the width.

**A square plot doesn't make the units equal:** each axis fits itself, so a circle may look like an ellipse. One scale for both axes is still open (ChatGPT's point).

## Its bounds

**The user's ask, Dec 31 2026: a plot's bounds may be set, for both axes or for either one,** "since very often you know them", or to see one feature along an axis. Written as the picture's own view. Built the same day:

```
plot = PlotSettings(x = 0 .. 20, y = -1.5 .. 1.5)    # both set
plot = PlotSettings(y = -1.5 .. 1.5)                 # only up; the time grows by itself
plot = PlotSettings(x = 10 .. 12)                    # only across; upwards it fits what is seen there
```

**The user's choice, the same day: the bounds hold.** What reaches past them isn't seen. **Why:** what is written is what is seen, one part can be looked at closely, and two runs get the same axes. Weighed: bounds the axes only start from, growing as others do, so nothing of the curve is lost, but then no part can be looked at closely, and one wild value stretches an axis that was set.

- **An axis left free fits only what the bounds of the other let through** (told to the user, not reviewed), or a peak outside would squash the feature looked for. One showing the time shows the whole run.
- **No empty first second where no axis has to guess** (told to the user before the choice): both set, or up set and the time across. Else the second starts when the curve first comes within the bounds.
- **Bounds that are empty, turned round or endless** stop the program where the settings are made, as the picture's do.
- **A curve that leaves them is no error and gives no message** (told to the user before the choice).

## How its axes grow

**The user's choice, Dec 31 2026: the plot shows the whole run, and an axis grows in jumps, to a round number with a little room beyond the curve:**

- **The curve stands still between two jumps** and grows into the empty part.
- **A little room is always left** (the user's wish), so the curve never touches the plot's edge.
- **An axis never shrinks.**
- **What is drawn stays drawn:** a picture costs what is new in it, however long the run. Only when an axis jumps is the whole curve drawn again, thinned: points on a nearly straight stretch become one line, a quarter of a pixel off at most, which suits a curve that turns back too. Every point is still kept.

**Why:** a million points then cost a picture under 1 ms instead of 33 to 66 ([measured](../research/LONG_LIVE_PLOT.md)). Weighed: an axis that always ends at the newest point, so the plot is always full, but the whole curve squeezes together all the time and is drawn again at each picture.

**The user's choice, Dec 31 2026: the plot is an empty frame for its first second,** unless [its bounds](#its-bounds) leave nothing to guess, then appears with the curve so far (the user had seen it: "it jumps up in size several time in under a second, so it needs a larger minimum size"). An animation that ends sooner shows its curve at the end. With it (told to the user before the choice):

- **An axis at least doubles when it jumps,** so one showing the time jumps after about 5, 10 and 20 seconds.
- **An axis showing the time starts 5 seconds of watching long,** which is `5 * speed` in the simulation's own time: 0 to 2.5 for planets in years at `speed = 0.5`. Caracal knows it by `time` giving the same numbers as the plot's across.

**Why:** a pendulum's two axes jumped 19 and 21 times in the first second. Weighed: a hidden copy run 5 seconds ahead, with a curve from the start and no jump in it, but a heavy simulation opens its window later, and a `print` in `step` is seen twice. Left out: one smallest size for every axis, as 1 suits radians, but a vibration of a nanometre would be a flat line.

## Following the newest part

**The user's choice, Dec 31 2026, their own idea: the plot may instead follow the newest part of the run,** with room ahead of it, the oldest part fading away. Built the same day:

```
settings := AnimationSettings(x = -1.2 .. 1.2, y = -1.2 .. 0.2, plot = PlotSettings(follow = 10))    # the newest 10 seconds
```

**The user's choice, the same day: `follow` counts the simulation's own time,** as the axis and `x` do. Planets in years with `speed = 0.5` and `follow = 10` show 10 years, 20 seconds of watching. **Why:** the number written is the length the axis shows, at any speed. Weighed: seconds of watching, sliding equally fast on the screen for every simulation, but the axis then shows 5 years where 10 was written, and `speed` changes how much is seen.

- **The room ahead** is a tenth of the time shown, chosen by Caracal; a plot that isn't against the time needs none, as nothing slides.
- **Only the oldest quarter fades,** the rest keeps its full colour.
- **The axis upwards grows in jumps** and never shrinks, as above.

**Why:** in a long simulation, watched for 30 minutes, one may only care about the last 10 seconds (the user's reason). It draws only the part shown, and a swing keeps its width. A phase portrait becomes a trail that shows which way it goes.

Told to the user before the go:

- **The axis has its full length from the start,** 11 for `follow = 10`: the curve grows into it, and slides from 10 on.
- **It fades by age:** at `follow = 10` from 7.5 on, gone at 10. Where the curve crosses itself the stronger part is seen, so an old trail never covers a new one.
- **Bounds hold beside it:** against the time, `x = 0 .. 20` leaves the plot empty after 30, with no message.
- **Without a `time`** 60 steps are a second, as in `animate`. A plot against the time can't be told from others then, so its axis grows and doesn't slide.
- **Left out it is `inf`,** the whole run; 0 or less stops the program where the settings are made.
- **Every point is still kept,** with its time.

As built, told to the user, not reviewed: with [no bounds upwards](#its-bounds) the first second is empty here too, and a piece of the curve is as strong as its newer end, so the newest is always seen whole.

## Numbers along its axes

**The user's choice, Dec 31 2026: a very large or very small axis has its power of ten once, at its end,** seen beside the other way in a real window. Built the same day:

```
·10¹¹
  2 ┤
  1 ┤
  0 ┤
```

**Why:** the numbers stay short, so the curve keeps its room and they don't crowd along the bottom. Weighed: the power at every number, `2·10¹¹`, each read on its own, but wider and repeated. Left out: `1.5e11`, as `print` writes it, since only digits, minus and dot are drawn [for now](plotting.md).

**The user's choice, the same day: only linear axes for now;** logarithmic ones, and more of what plots can do, come with the full plotting phase, 13. They had asked what happens when an axis goes through several orders of magnitude: its numbers and its power change together as it jumps, but on one curve covering many of them the small values lie flat at zero, which no way of writing numbers helps.

Told to the user before the go:

- **The numbers stand below and left of the frame,** each at a short tick, at the axis's round steps: 1, 2 or 5 times a power of ten, at most seven of them.
- **A power is used only where a number would take more than five characters** and is shorter without it: `10000`, `0.001` and `100002` are written out.
- **As many decimals all along an axis,** `0.5`, `1.0`, `1.5`, but zero is `0`. They come from whole steps, so `0.30000000000000004` can't appear.
- **Where numbers would touch, there are fewer,** still evenly apart, in a small plot down to none.
- **Following the newest part, they slide with the curve.**
- **No setting turns them off** yet, and no lines cross the plot at them, as those compete with the curve.

As built, told to the user, not reviewed:

- **The digits are 10 pixels high,** in the frame's colour, and shrink with the margin in a small window.
- **The power is the largest number's,** so an axis up to 1.5 times 10¹¹ has `0.5`, `1.0`, `1.5`, but a 10 stays: `2` to `10` with `·10⁵`.
- **Numbers too wide for their room,** as with `y = 1000.001 .. 1000.002`, move the plot's left side, by at most half its width.
- **The minus isn't counted** among the five characters.
- **An empty first second has no numbers** either.

## As built

Told to the user, not reviewed, but for the first two, told before the choice:

- **The room beyond the curve is at least a twentieth of the axis,** but none beyond zero, so a time from 0 doesn't start below it.
- **It is a frame, a thin line at zero in each direction, and the curve,** 2 pixels thick, blue where it is one. The frame and the lines are the background's colour drawn towards white, or black on a light one. [Its numbers](#numbers-along-its-axes) have the frame's colour.
- **24 pixels stay empty around it and its numbers,** less in a small window. The numbers have 36 more at its left and 24 below.
- **A value that is `nan` or endless leaves a gap in the curve,** and a point alone between two gaps is a dot.
- **A value that stands still is a flat line in the middle,** also when it changes in its last digits only, by less than a part in 10^9, as an energy does.
- **`PlotSettings` without a `plot` changes nothing,** and `animateAll` has no `plot` yet.

**Still open:** several live plots beside one animation; one scale for both axes; line or dots, here and in a plot alone; the colour of one curve in a plot alone.
