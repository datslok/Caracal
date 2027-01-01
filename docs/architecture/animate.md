# Animations

Covers: `src/runtime/animate.car`, `src/program/joined_files.h`, `tests/animate_test.cpp`, `tests/live_plot_test.cpp`, `tests/trails_test.cpp`, `tests/surface_test.cpp`, `tests/animation_helpers.h`, `tests/told_window.h`

How `animate(state, step, draw, settings)` and `animateAll`, for a list of states, work ([what was decided](../design/animations.md), [its shapes](../design/shapes.md), [its live plot](../design/live-plot.md), [research](../research/PLOTS.md)). It is Caracal code over the built-in window, and a file apart for the same reason as `window.car` ([desktop-window.md](desktop-window.md)).

## Joining `animate.car`

- **When:** the program names `animate` or `animateAll` anywhere, and no line of it outside every block defines that one, a function too (`definesForAll`, `src/pipeline/joined_files.cpp`). A field, a method or a variable inside a function called so keeps nothing out, and one of the program's own leaves the other built in.
- **`window.car` comes with it,** also when the program has a `Window` of its own, which `animate.car` doesn't see.
- **The names a program gets** are listed in `joined_files.h`: `animate`, `animateAll`, `overlay`, `line`, `circle`, `dots`, `box`, `surface`, `Picture`, `AnimationSettings`, `PlotSettings`. Anything else, as `Stroke`, is the file's own.
- **They yield** (`Binding::yields`): whatever the program calls so, a const, a function, a parameter or a loop's variable, hides them, as `Scopes::findTaken` gives none for such a name where one asks whether a name is taken.
- **Cost:** a program without the names pays two lookups.

## The loop

- **A `Picture` is a list of strokes,** and one of [surfaces](#surfaces): lines with round ends, a circle and a dot being one of no length, a box four. Each says whether its radius is in pixels, as a line's and a dot's are, or in the simulation's units, as a circle's (`radiusInPixels`); only the second is scaled with the view. `overlay` puts the lists after each other. What `draw` gives, one picture or a list of them ([`Picture*`](one-or-many.md)), is drawn in its order (`drawRun`).
- **Counted, not timed** (`catchUp`, the same for one and for each of several, which a `Run` holds the start, steps and end of): picture number `n` is due `n * speed / framesPerSecond` seconds into the animation. Steps are taken until the simulation's clock is there; without a clock, until 60 for each such second (`stepsPerSecond`) are. The window's own beat makes it real time.
- **The first picture comes before any step,** and the last one shows the state `until` was true for.
- **The views' places** (`layOut`), once an animation: every number of columns up to the number of simulations is tried, and the one with the largest scale kept, a single one being one column. The gap is a part of the view (`gapPart`), not of the window, so there is room however many there are. The cost grows with the number of simulations.
- **A view** (`viewOf`, `drawRun`): the whole window is filled with the `background` once a picture, then each view's shapes are drawn with the window clipped to its place (`caracalWindowClip`), so none reaches into the next view or beside it.
- **A shape given no colour** holds `noColor`, a red no calculation lands on, since a colour faded past black may be below 0. It is made before the settings are known, so `drawRun` puts in the settings' colour, or black or white by the background (`shapeColor`), asked once a picture.
- **Its window is closed at the end** (`caracalWindowClose`), and its place and number go to the next one opened, so a program may animate any number of times.

## Trails

- **Each `Run` keeps its simulation's trails,** one for each shape with a `trail`, known by the shapes' order (`addToTrails`). They start anew when that number changes.
- **`draw` is asked after every step** while there is a trail (`catchUp`), and once a picture while there is none, so a program without trails pays nothing.
- **Thinned as it is kept,** unlike the plot's points: a view never changes its scale, so a `Stretch` that takes in the points as they come, a twentieth of a pixel off at most, is final. A `Trail` is a list of straight pieces with their times, and the one being drawn out.
- **Its oldest end lies within a piece,** placed as if the piece had been flown at an even speed. So a piece lasts at most 1/32 of the trail's length (`trailPieces`), or a falling ball's trail, one straight line, would end in the wrong place. With `trail = inf` nothing is cut and nothing limits a piece.
- **Drawn right before the first stroke** (`drawTrails`), so over a surface under them all, in the window's own [cover for trails](desktop-window.md#trails), once for each colour that follows another. The colour is the shape's, 0.43 of the way from the background (`trailStrength`).
- **Cost:** a picture grows with the pieces shown and the steps it takes, `trail = inf` with the whole run ([measured](../research/TRAILS.md#what-it-costs)).

## Surfaces

- **A `Surface` holds its numbers in one list,** row by row, `value` asked once for each point where `surface` is called. `strokesBelow` says how many of its picture's strokes come before it, so the order is kept without one type for both, and a picture of a million strokes pays for no surface. `overlay` counts it on.
- **The colours are chosen when it is drawn,** not made, as `z` left out depends on what was shown before: each `Run` keeps, for each surface by its order, an `Axis` holding the lowest and highest number so far (`shown`).
- **The numbers are handed to the window one at a time** (`drawSurface`), as its functions take numbers only, and [the window](desktop-window.md#a-grid-of-numbers) colours the dots.
- **Cost:** a picture grows with the points and with the dots covered ([measured](../research/COLOURED_SURFACES.md#what-it-costs)).

## The live plot

- **A `LivePlot` keeps every point,** 16 bytes each, and 8 a step for its time where it follows: `catchUp` adds one of each line after each step, and `animate` before the first. They lie in one list, step by step, so a step makes no list of its own to keep. `animateAll` hands over one that isn't shown.
- **Several lines** are one list from `plot`, whose type is `T -> (f64, f64)*` with no names, as a list of unnamed points isn't taken for one of named points. Each is thinned and drawn by itself (`addToCurve`), on shared axes.
- **Lines of one colour share a curve of the window,** as a curve costs a byte for each of the window's dots to keep and the plot's size to draw: a hundred lines in the eight `lineColors` cost eight, not a hundred. Measured Jan 1 2027 (laptop, processor time, 17 steps a picture): 0.4 ms a picture with no plot, 0.55 with one line, 1.5 with eight, 1.9 with a hundred; following the newest 10 seconds, drawn anew each picture, 0.9 with one and 4.2 with eight. Their colour's place in the list is the curve's number, so a later colour lies above an earlier one.
- **An `Axis` holds the lowest and highest value so far** and its own two ends. `grow` moves them only when a value lacks its room: at least twice as long, at the end that ran out, then outwards to a multiple of a round step (`roundStep`: 1, 2 or 5 times a power of ten). Before two values differ it stands around the one there is, and isn't bound by it.
- **An axis with bounds** (`isSet`) never moves. A free one is given only the values the other's bounds let through (`LivePlot.add`), but the whole run when it shows the time. Left out, a bound is `inf .. inf`, which no program can mean, as there is no "nothing" value yet.
- **Empty at first** (`emptyFor`), counted in pictures, not timed, from the first one in which both axes have something to show (`knownFrom`), and not at all where neither may jump (`isSettled`). An axis showing the time starts `timeShownFirst * speed` long; `isTimeAcross` holds as long as every point's `x` is exactly what `time` gave, or `nan`, as a line that has ended may give `(nan, nan)`.
- **Only what is new is drawn** (`drawPlot`): the points since the last picture go on [the curves the window keeps](desktop-window.md#curves-kept). When an axis jumps, or the window lost the curves, they are cleared and every point added again. A picture's cost grows with the new points and the plot's size, the memory with the steps.
- **Following the newest part** (`follow`): each picture clears the curve and adds the part shown again, as it fades and slides, so a picture costs what is shown, not what has run ([measured](../research/LONG_LIVE_PLOT.md#following)). `first` is the newest step too old to be seen, where the lines come from, and only moves on (`leaveOld`). An axis showing the time is moved, not grown (`slide`). A piece is as `strength` says of its newer end, in 32 steps (`fadingSteps`), and a new one begins where that changes. Without a clock a point's time is its step over 60.
- **Its numbers** (`axisNumbers`): the round step that covers the axis in six, or in fewer until the widest number has room, counted from zero in whole steps, so a number is a whole one and a power of ten (`written`) and never rounded. `sharedPower` says which power is written apart. A number is a list of characters, 0 to 9, a minus, a point and the raised dot, each drawn by a `Pen` as straight lines, a round part as 16. Worked out anew each picture: the cost grows with the numbers shown, about a dozen.
- **Its frame** (`plotFrame`) leaves the numbers their room, in margins, so all of it shrinks with a small window (`Frame.size`). It is worked out after the axes have moved, once for the height and once more with the widest number at the left, which may need more. That changes only when the axis upwards jumps, and then the curve is drawn anew anyway.
- **In `animate.car` too,** though a thing of its own: a joined file sees no other's names but `Window`, so two can't share `Axis` before there is `import`.
- **Thinned on the way** (`addToCurve`), the new points too: a `Stretch` takes in points while one line from its start passes within a quarter of a pixel of each (`thinnedOff`), or a twentieth where the plot follows (`thinnedOffFollowing`): the pieces are others in every picture there, and a curve standing still would shimmer. It keeps the two directions such a line must lie between, so a point costs the same however long the stretch is. A point nearer the start than the end is begins a new one, as the curve turns back there.
- **No digits run out:** a point is placed at most 10^15 pixels outside the plot (`farthestOutside`), as bounds may be narrow; a value past `endlessValue` counts as endless and leaves a gap, and values within a part in 10^9 count as one.

## What Caracal has no way to say

Four rows of `windowFunctions` that aren't the runtime's:

- **`caracalStopIfClosed`** writes one line on standard error and ends the program with exit code 0, as closing a window is no error. It writes it always: every program has a terminal or a command window until [the command window's step](../design/window.md#a-command-window-only-for-a-program-that-prints), which has to leave it out where none is open.
- **`caracalClockMoved`** stops the program with a run-time error when a step didn't move the clock forward, a `nan` too.
- **`caracalSamePoints`** stops it when `plot` gives another number of points than at the start, "the animation's `plot` gave 3 points, then 2".
- **`caracalIsLeftOut`** is answered while compiling: whether the function `until`, `time` or `plot` holds is written in a joined file, so is the default. A default that says `false` for ever couldn't be told from the program's own.

## Messages

A mistake in a call stands at the program's own line, as at any function's. A help that would rewrite the called function's first line is left out when that is a joined file's (`takenBySignature`).

## Tests

Nothing is shown and nothing waits: 1,000 frames a second, with `speed` turned up to match. What is drawn when is told by `draw` printing the state. Where it is drawn is tested on `animate.car`'s own text as the program's lines, over a window that prints (`told_window.h`). There no default counts as left out, so `drawnBy` tells the text that there is no `plot`, and `plottedBy` that there is. The live plot's tests ask for one picture a second, as its first second is empty; the numbers they expect were worked out by a script, in exact fractions for those along the axes. A digit is tested by which of seven places its lines pass, as on a pocket calculator.
