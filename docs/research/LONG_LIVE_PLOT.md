# Drawing a long live plot

How a curve of very many points, which may turn back on itself, is drawn beside an animation at every picture. For [the live plot](../design/live-plot.md); who keeps the points and how a plot is written: [PLOTS.md](PLOTS.md). Tried Dec 31 2026 on the laptop; a fact marked *(summary)* was seen only through a search's summary.

## What others do

- **matplotlib** joins pieces of a line into one until the next is further than a threshold from it, across, in pixels; the threshold is 1/9 unless set ([performance](https://matplotlib.org/3.5.0/users/explain/performance.html) *(summary)*).
- **GlyphX's M4,** a way of keeping a few points for each column, needs the values across to grow, and sorts them with a warning when they don't ([source](https://glyphx.readthedocs.io/en/latest/_modules/glyphx/downsample.html) *(summary)*). A phase portrait sorted that way is another curve.
- Not found: what PlotJuggler, ImPlot and pyqtgraph do with a curve that turns back.

## Ways, tried

A pendulum with steps of 0.001, a plot 440 by 440 pixels, a line of 2 pixels, 200 pictures in a hidden window. "Loop": angle and speed, no friction. "Spiral": a little friction. "Driven": pushed and slowed, the sine of the angle across. "Time": the angle's speed against the time.

**Straight parts joined:** from the last point kept, a point is left out while one straight line still passes within a quarter of a pixel of every point since. Order doesn't matter to it, so a curve may turn back. The furthest any point ended from the line drawn was measured: 0.25 pixels at most.

| Curve | Points | Points left |
|---|---|---|
| Loop | 100,000 | 3,022 |
| Loop | 1,000,000 | 30,207 |
| Spiral | 1,000,000 | 3,250 |
| Driven | 1,000,000 | 46,406 |
| Time | 1,000,000 | 910 |

**What a picture costs,** the whole run less one drawing nothing, divided by 200; a picture has 16.7 ms at 60 a second:

| Curve | Every point, 100,000 | Joined, 100,000 | Joined, 1,000,000 | Only the 17 newest pieces, 1,000,000 |
|---|---|---|---|---|
| Loop | 33 ms | 7 ms | 66 ms | under 1 ms |
| Spiral | 30 ms | 5 ms | 13 ms | under 1 ms |
| Driven | 35 ms | 8 ms | 75 ms | under 1 ms |
| Time | 30 ms | 6 ms | 33 ms | under 1 ms |

- **Joining alone isn't enough:** a pendulum without friction goes round for ever, so its pieces grow with the time, and every point is read again at each picture.
- **The curve's picture kept, only what is new drawn on it,** costs the same however long it has run. It is drawn whole again only when an axis changes; then joining makes that a short stop, about 66 ms for a million points of the loop.
- **Lowest and highest for each column** suits only a curve that never turns back: a closed loop would be filled in solid. Reasoned, not tried.
- **A soft edge drawn over many times turns hard,** as each time mixes more colour in (`mixed`, `src/runtime/picture.cpp`): an edge covered by 0.3 is at 0.97 after ten rounds. Keeping how much of each pixel the curve covers, the most so far, avoids it. Reasoned, not tried.

## How an axis grows

Against the time the axis grows for as long as it runs, so how it grows decides how often everything is drawn again. Both ways ran side by side in one window (`axes_grow.car`, a stand-in):

- **In jumps, to the next round number:** a second to 126 seconds took 22 jumps, about ten for each tenfold. They get rarer as it goes, so all the drawing again together grows with the points, not with the points times the pictures.
- **Always ending at the newest point:** everything is drawn again at every picture, and the marks slide to the left.

## Following

The newest 10 seconds alone, `follow = 10`, 10,000 points at steps of 0.001, drawn again at every picture (Dec 31 2026, the laptop, window hidden, the pendulum of `examples/pendulum.car`). Whole runs, the start counted, each run twice:

| Run | Pictures | No plot | Against the time | Angle and speed |
|---|---|---|---|---|
| 60 seconds | 3,600 | 5.5 and 5.0 s | 5.3 and 5.1 s | 5.0 and 5.2 s |
| 600 seconds | 36,000 | 35.6 and 46.6 s | not run | 48.0 and 46.8 s |

The plot's cost is within the noise: at most 0.4 ms a picture, and no more in a run ten times as long.
