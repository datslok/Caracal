# A coloured surface in an animation

How a grid of numbers, a drum's heights or a wave's density, is shown as colours, looked up and tried Jan 1 2027 (laptop). Every source here was seen through a search's summary, the pages not read.

## Others

| Tool | What it is given | Where it lies | Its first row |
|---|---|---|---|
| Makie ([heatmap](https://engee.com/helpcenter/stable/en/julia/Makie/reference/plots/heatmap.html), [issue](https://github.com/MakieOrg/Makie.jl/issues/748)) | A matrix, or a function of two numbers worked out over the grid | `x` and `y`: the cells' middles, or their edges when there is one more of them; its `image` takes two ends each way | The first index is `x`, so users often turn their data over ([forum](https://discourse.julialang.org/t/makie-matrix-image-display-issue/123281)) |
| matplotlib ([pcolormesh](https://matplotlib.org/stable/api/_as_gen/matplotlib.pyplot.pcolormesh)) | A matrix of numbers | The cells' corners | `imshow` at the top, `pcolormesh` at the bottom ([tutorial](https://sungchullee.github.io/python_book_writing/ch09/heatmap/pcolormesh_heatmap)) |
| Mathematica ([ArrayPlot](https://reference.wolfram.com/language/ref/ArrayPlot), [DataRange](https://reference.wolfram.com/language/ref/DataRange.html)) | A matrix; one function for separate cells, another, `ListDensityPlot`, for something continuous | `DataRange`, two ends each way | `ArrayPlot` at the top, `DataReversed` turns it over |
| Taichi ([GUI](https://docs.taichi-lang.org/docs/gui_system), [FAQ](https://docs.taichi-lang.org/docs/faq)) | A field of colours; numbers go through matplotlib's colours first | The whole window | - |

- **Which number gets which colour:** matplotlib's colours cover all the values given, unless `vmin` and `vmax` say otherwise.
- **Between the points:** Makie's `heatmap` shows each cell as a block, its `image` blends them.
- **Colours for what has a sign:** two colours meeting at zero. matplotlib has three that are darkest in the middle, for dark backgrounds: berlin, managua and vanimo, by F. Crameri ([docs' source](https://sources.debian.org/src/matplotlib/3.10.1%2Bdfsg1-6/galleries/users_explain/colors/colormaps.py)).

## Tried in Caracal

Stand-ins, each cell a circle, in `build/kept/plot/surface/` (git doesn't have it): the drum, 257 by 257 points, and the two slits, 256 by 241, moved by `animate` with the examples' own physics.

- **The grid and a function giving each element's number ran for both,** `surface(d.now, h => h)` and `surface(t.wave, z => z.density())`. With `value: T -> f64 = v => v` the drum needs no function. Left out for the wave, the compiler says that `value` gives a `Complex`, not an `f64`.
- **A function of the place, or of the column and row, can't be written yet:** "keeping a struct holding a list in an unnamed function isn't built yet", a step of phase 6. Both ran with the state handed over beside it, `(d, x, y) => …`.
- **One fixed scale for the slits** leaves what passed them faint: the wave left of the wall is many times stronger.

## What it costs

As built, processor time a picture in milliseconds, of the 16.7 there are at 60 a second. The window hidden, one surface filling it, a step that does next to nothing; the middle of three runs (`cost_surface.py`, laptop, Jan 1 2027):

| Points | 771 by 771 dots | 1300 by 1300 dots |
|---|---|---|
| no surface, one circle | 0.6 | 1.3 |
| 20 by 20 | 5.3 | 13.3 |
| 257 by 257 | 5.8 | 14.1 |
| 257 by 257, blocks | 5.2 | 14.2 |
| 1000 by 1000 | 14.4 | 23.8 |

- **About 7.5 ns a dot, and some 9 ns a point.** So a surface over a window of 1300 by 1300 leaves little of a picture's time for the simulation.
- **First built, each dot by itself, it took 11.2 and 30.8 ms** for 257 by 257 points. Working out a cell's numbers once brought 7.8 and 20.6, mixing a colour's parts together the rest.
