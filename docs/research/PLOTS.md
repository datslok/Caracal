# How a plot is written

Research for phase 5's basic plot, Dec 30 2026. What is decided: [plotting.md](../design/plotting.md) and [window.md](../design/window.md). Round numbers on an axis and smooth lines: [GAME_WINDOW.md](GAME_WINDOW.md). A fact marked *(summary)* was seen only through a search's summary or a tool's, not read.

## Who keeps a live plot's points

| Tool | How a live plot is written | Who keeps the points | Axes that fit |
|---|---|---|---|
| VPython ([docs](https://glowscript.org/docs/VPythonDocs/graph.html)) | `a = gcurve()`, then `a.plot(x, sin(x))` in the program's loop beside `rate(30)` | The curve; it also takes a whole list, and `gc.data = [...]` replaces it | By themselves *(from memory)*; with `scroll=True` the program gives the first `xmin` and `xmax`, and old points are deleted |
| Makie ([docs](https://docs.makie.org/stable/explanations/animation)) | A list of points is watched: `points[] = push!(points[], new_point)`, then a short sleep | The program, in a wrapper the plot watches | After a change only when `autolimits!(ax)` is called ([forum](https://discourse.julialang.org/t/update-xlims-in-interactive-glmakie/93825) *(summary)*) |
| matplotlib ([example](https://matplotlib.org/stable/gallery/animation/double_pendulum.html) *(summary)*) | A function `animate(i)`, called by the library, gives each line its lists again with `set_data` | The program, and a copy in the line *(from memory)* | On request, with `relim()` and `autoscale_view()` *(summary)* |
| egui_plot, Rust ([docs](https://docs.rs/egui_plot/latest/egui_plot/struct.Plot.html)) | The whole plot is drawn again each frame: `Plot::new("my_plot").show(ui, \|plot_ui\| plot_ui.line(line))` | The program | By themselves |
| ImPlot, C++ ([page](https://github.com/epezent/implot) *(summary)*) | Drawn again each frame, between `BeginPlot` and `EndPlot` | The program *(from memory)* | On a double click *(summary)* |

- **Two families:** the program keeps the points and hands them over, or the plot keeps them and is given one at a time.
- **Tools whose program has the loop** and draws each frame anew, as Caracal's does, hand the lists over each frame. VPython's program has the loop too, but its curve is an object that stays on the screen.
- **Makie advises one list of points** over two lists, so that "the number of `x` and `y` values can not go out of sync".
- **Not read:** ImPlot's README and demo (the connection broke twice).

## Tried in Caracal

Phase 5's milestone was written both ways on Dec 30 2026 (laptop), with the plot in Caracal over `window.line`: a frame, grid lines at round steps, one line, no digits. Both ran for 120 frames with the window hidden.

- **The lists handed over,** a function `plot(window, times, angles, corner, size, color)`.
- **A plot that keeps them,** a struct `Plot` with `add(x, y)` and `draw(window)`. It is 11 lines on top of that function, so the second can be built from the first.
- **Beside or over a drawing:** either way the plot is only lines in the program's window, placed by a corner and a size, counted from the window's origin.
- **`ceil` doesn't exist yet;** `-floor(-x)` does the same.

**What it costs:** every point is drawn again each frame, since `show` starts each frame from black. 200 frames in a plot 440 units wide, the start and the lists' filling counted:

| Points | Whole run | At 60 points a second, reached after |
|---|---|---|
| 1,000 | 0.29 s | 17 seconds |
| 10,000 | 0.57 s | 3 minutes |
| 100,000 | 3.28 s, about 16 ms a frame | 28 minutes |

At 60 frames a second a frame lasts 16.7 ms, so 100,000 points fill it. Both ways cost the same here, as both draw every point. Drawing only the lowest and highest point of each column of dots would bound the drawing by the plot's width, though finding them still reads each point; not tried.

## Still to look at

Each is a decision of its own, after the first: several lines on the same axes, a plot alone in its window and whether it needs `show()`, and how a plot is placed.
