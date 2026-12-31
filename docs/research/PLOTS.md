# How a plot is written

Research for phase 5's basic plot, Dec 30 2026. What is decided: [plotting.md](../design/plotting.md), [animations.md](../design/animations.md), [live-plot.md](../design/live-plot.md) and [window.md](../design/window.md). Round numbers on an axis and smooth lines: [GAME_WINDOW.md](GAME_WINDOW.md). A fact marked *(summary)* was seen only through a search's summary or a tool's, not read.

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

## Several lines on the same axes

Tried Dec 30 2026 with stand-in functions: `plot(times, [angles, speeds])` and `plot([Line(times, angles, blue)])` both **move** the lists into the new list or struct, so the program can't append to them on the next frame without `.copy()` on each. A plain argument is only lent. So each line is an argument of its own, or a call of its own, which must then share its axes with the others; not tried.

## A plot alone in its window

Tried Dec 30 2026 with stand-ins that print the curves they are given (`build/kept/plot/`, which git doesn't have). Other tools *(summary)*:

- **matplotlib:** `show()` holds the program until every window is closed, unless in interactive mode ([docs](https://matplotlib.org/3.10.9/api/_as_gen/matplotlib.pyplot.show.html)).
- **Plots.jl:** `plot!` adds to the current plot, and a script shows nothing until asked, by `display` or `gui()` ([forum](https://discourse.julialang.org/t/plotting-fails-silently/49406.md)).
- **Mathematica:** several lists go in one plotting call, or `Show` lays finished plots over each other ([docs](https://reference.wolfram.com/language/workflow/CombineGraphics.html)).

**One function for one curve and for a list isn't possible today:** where a `List[Picture]` is asked for, a `Picture` is refused, and a list can't implement an interface asking for a method of the program's own. Taking any number, in others *(summary)*:

- **Java** takes an array in place of the arguments one by one; Kotlin's users find it unclear whether the array is one thing or its elements ([forum](https://discuss.kotlinlang.org/t/vararg-vs-array-parameter/4068)).
- **Kotlin** asks for a mark, `*curves` ([Baeldung](https://www.baeldung.com/kotlin/varargs-spread-operator)).
- **Swift** can't be given an array there, according to a proposal to allow it ([text](https://gist.github.com/owenv/34ddc5034980bef6521ce9ca85701717)); whether it was taken up wasn't checked.

## One function that animates

After the user's rule of the same day ([animations.md](../design/animations.md)). From search results, the pages not read in full:

| Tool | The call | How it learns what to show |
|---|---|---|
| Mathematica ([Animate](https://reference.wolfram.com/language/ref/Animate.html)) | `Animate[expr, {u, umin, umax}]` | An expression, worked out again for each `u`; up to `Infinity`, `u` grows by one a second |
| Agents.jl, Julia ([abmplot, abmvideo](https://juliadynamics.github.io/InteractiveDynamics.jl/stable/agents/)) | `abmvideo("daisyworld.mp4", model; frames = 60, …)`; `abmplot(model; …)` is interactive once given a step function | The model; its agents' places *(from memory)*, with settings for colour and size *(from memory)* |
| Mesa, Python ([visualization](https://mesa.readthedocs.io/stable/apis/visualization.html)) | `SolaraViz(model, renderer, components=[...])`, with buttons to step and run *(run: from memory)* | A function given each agent, giving back how it looks |
| Plots.jl, Julia ([a copy of its docs](https://engee.com/helpcenter/stable/en/julia/juliaplots/index.html)) | `@gif for i in 1:1500 … end every 10` | The program's own loop, one frame a round |

**Tried in Caracal** (Dec 30 2026, laptop, window hidden, 60 frames), the library's part written in Caracal too. The two gas programs print the same table as `examples/ideal_gas.car`.

- **What to show, given in the call:** `animate(gases, g => dots(g.particles, g.size), 20, 0.01)`. `dots` gives back a picture, a value, so an unnamed function, whose body is one value, is enough.
- **What to show, a method of the simulation:** `picture(self) := dots(self.particles, self.size)` inside `Gas`, then `animate(gases, 20, 0.01)`.
- **The pendulum beside its live plot,** the first way: `animate(pendulum, p => [swing(p), curve(p.times, p.angles)], 10, 1 / 600)`, the two pictures side by side. The program keeps `times` and `angles` in its struct, and writes `swing`, the rod and the bob.
- **Told by the caller here, to be settled:** the trial has one `animate` for a list of simulations and another for a single one, as a function has one version; both call `step(dt)` and read `time`.
- **The step given too, for any simulation:** `step(dt)` and `time` fit the gas and the planets, but not the drum (two lists that swap), the two slits (`advance(duration)`) or a formula of `t`. One `animate[T](mut state: T, step: mut T -> nothing, show: T -> …)` ran with a falling ball, `b => b.step(0.01)`, a wave on a line, `w => w.advance()`, a formula, its step a named function adding to `t`, and a list of two balls. The picture was a stand-in, a list of numbers.
- **One type for every picture:** a list can't hold a `Line` and a `Circle`, "a list's elements share one type". With one struct `Picture`, a list of strokes, a circle being a line of no length as in the window, one `animate` took both a pendulum and a gas. Moving 5,000 particles, making their picture and reading it back took about 0.02 ms a frame, nothing drawn. A surface would need a grid in it; not tried.
- **Combining pictures, by `+` or in place:** `picture = picture + circle(…)` copies the picture so far each time, and `(keep a: Picture) + …` is refused, as an operator only looks at its sides. Whole runs, the start counted: 10,000 circles 22 ms by `+` and 9 ms by `picture.add(…)`; 20,000, 60 and 12; 40,000, 1,198 and 12. A list of 40,000 pictures put together in one call took 13 ms.
- **The view:** fitted to each frame's own picture, it would change as the pendulum's bob swings; reasoned, not tried.
- **The view said by the program** (Dec 30 2026, stand-ins, nothing drawn): `AnimationSettings(x = -1.5 .. 1.5, y = -1.5 .. 0.5)`, two `Interval[f64]`, and `AnimationSettings(center = (0, -0.5), across = 3)` both compile and reach `animate`. Makie sets the ranges, `xlims!` and `ylims!`, and its `DataAspect()` shrinks the axes so both directions keep one scale ([forum](https://discourse.julialang.org/t/optimal-layouting-with-dataaspect/75121.md) *(summary)*); Manim has a camera frame with a centre and a width ([docs](https://docs.manim.community/en/stable/_modules/manim/camera/moving_camera.html) *(summary)*).
- **When it ends** (Dec 30 2026, stand-ins, nothing drawn): `until = p => p.time >= 20`, an argument of `animate`, `until: T -> bool`, also with the default `s => false`, ran a pendulum for 2,000 steps of 0.01, and `until = b => b.height <= 0` a falling ball until it landed. In the settings struct it is refused so far: a field can't hold a function. `steps = 2000` in the settings ran the same pendulum to the same place. Agents.jl takes either, a number of steps or a function of the model and the steps taken ([docs](https://juliadynamics.github.io/Agents.jl/v3.0/tutorial) *(summary)*); matplotlib's `frames` a number, an iterable or a generator ([docs](https://matplotlib.org/3.9.0/api/_as_gen/matplotlib.animation.FuncAnimation.html) *(summary)*).
- **Closed early** (Dec 30 2026, a stand-in with no window, "closed" after 50 steps of 0.01): a ball thrown up at 10 m/s, `until = b => b.height <= 0`. Stopping gave no result; calculating the rest gave its landing at 2.03 s; with an `until` never true the rest ran until a limit of 5 s ended it. matplotlib's `show()` returns when the last window is closed, so a script can go on ([mailing list](https://www.python.org/pipermail/tutor/2010-February/074790.html) *(summary)*); nothing was found on a run closed before its end.
- **Four gases at once** (Dec 30 2026, stand-ins; the places calculated in Caracal, drawn with PIL): the state is a list, `stepAll(mut gases: List[Gas])` moves each, and `animate` needs nothing new. Placed two ways, both ran: `overlay([show(gases[0]).moved(0, 1.2), …])` with one view for all, and `column([row([…]), row([…])])`, each picture in a place of its own with the view 0 to 2 by 0 to 1. For R's plots, patchwork writes `p1 | (p2 / p3)`, beside and over ([docs](https://cran.r-project.org/web/packages/patchwork/refman/patchwork.html) *(summary)*); Vega-Lite's `hconcat` and `vconcat` give each chart its own scale of place unless asked ([docs](https://vega.github.io/vega-lite/docs/resolve.html) *(summary)*).
- **How fast it plays** (Dec 30 2026, stand-ins, nothing drawn, 600 pictures at 60 a second, twice real time): before each picture the state is stepped until it has caught up, `steps * timeStep < speed * picture / 60`, counted, not timed. Three ways to know the time step each took the pendulum 2,000 steps, to 20: handed to the program's function, `(p, dt) => p.step(dt)`; the simulation's own time read, `time = p => p.time`; the step written in the settings and again in the call. In the last, 0.001 in the call beside 0.01 in the settings played ten times too slowly, with no message. VPython's `rate(n)` only caps how often the program's loop runs, so the speed is worked out by hand ([docs](https://glowscript.org/docs/VPythonDocs/rate.html) *(summary)*).
- **The clock read, tried further:** a pendulum whose `step` forgot its time hung until stopped; with each step checked to move the time, it stopped at the first. `time = m => m.flips`, a whole number, ran as the clock of a magnet's spins. With no `time`, 60 steps a second times `speed`, 10 seconds took 1,200 steps at 2 and 6,000 at 10.
- **The pendulum beside its live plot, the points kept by Caracal** (Dec 30 2026, stand-ins; calculated in Caracal, drawn with PIL): an argument of `animate`, `plot`, asked for a value at each picture, which `animate` appends to its own lists. `plot = p => (p.time, p.angle)`, a point, and `plot = p => p.angle`, against `time`, both ran and gave the same 500 points; `plot = p => (p.angle, p.speed)` gave the closed loop of the pendulum's angle and speed. Not settled: several lines or plots. The trial kept a point at each picture; the user then chose each step. At 1,000 steps a second that is 100,000 points after 100 seconds, which filled a whole frame when all were drawn (above), so the drawing has to be thinned.
- **Several lines in the live plot** (Dec 30 2026, stand-ins that print): a list of points ran, for two energies and for three pendulums in a loop; two points in a tuple and three numbers in one ran too, but only with their length written in `animate`'s own line; a loop through a tuple of any length is refused so far, and so are a list of functions and a struct holding one. `PlotSettings` as a field of `AnimationSettings`, with a default, ran too. VPython gives each curve its own `color` and `label` on one graph ([docs](https://glowscript.org/docs/VPythonDocs/graph.html) *(summary)*); Mesa's plot takes one measure, a list of them, or a dictionary with a colour for each ([source](https://mesa.readthedocs.io/latest/_modules/mesa/visualization/components/matplotlib_components.html) *(summary)*).
- **A crash found on the way,** fixed the same day (`given-beside-a-mistake`, Dec 30 2026): a mistake in one argument of a call, beside a function whose body wasn't checked yet, ended the compiler instead of giving its message. `animate(…, time = p => p.time)` has just that shape:

```
P := struct
    angle: f64
    step(mut self) :=
        self.angle = 1 / self.angle * 2
stepP(mut p: P) := p.step()
run[T](mut state: T, g: mut T -> nothing, d: T -> f64) -> nothing := g(state)
p := P(1.2)
run(p, stepP, q => q.angle)
```

- **Caracal can't guess what to show yet:** a function can't ask what fields a struct has. For the gas or the planets, things with a `position`, it could be the default later; a pendulum has only an angle.

- **The background when none is said** (Dec 31 2026): black in VPython ([docs](https://glowscript.org/docs/VPythonDocs/canvas.html)), white in Makie ([a summary, not its own docs](https://deepwiki.com/MakieOrg/Makie.jl/2.4-theming-system)), black in Manim *(from memory)*. The pendulum was drawn on black, dark grey (24, 24, 28) and white with `animate.car`'s own drawing.

- **A shape's colour when none is given** (Dec 31 2026): in Makie each new `scatter!` takes the palette's next colour, and `set_theme!` changes the defaults for all ([scatter](https://docs.makie.org/stable/reference/plots/scatter), [themes](https://docs.makie.org/stable/explanations/theming/themes)). matplotlib's settings give every patch the cycle's first colour, `patch.facecolor: C0` ([customizing](https://matplotlib.org/stable/users/explain/customizing.html)). Manim's circle has a red of its own, and `set_default` changes a class's defaults ([circle](https://docs.manim.community/en/stable/reference/manim.mobject.geometry.arc.Circle.html), [Mobject](https://docs.manim.community/en/stable/reference/manim.mobject.mobject.Mobject.html) *(summaries)*). VPython's sphere is white by its list, cyan by its first line ([docs](https://glowscript.org/docs/VPythonDocs/sphere.html)). One colour and colours in turn were drawn, for a pendulum, one with a dot at its pivot, and 40 dots (stand-ins in Caracal, drawn with PIL).

- **A line's thickness when none is given** (Dec 31 2026): 1.5 points in matplotlib, "line width in points" ([customizing](https://matplotlib.org/stable/users/explain/customizing.html)); in Makie from the theme, "in screen units" ([lines](https://docs.makie.org/stable/reference/plots/lines)); VPython's curve has radius 0, "a very thin curve" ([docs](https://glowscript.org/docs/VPythonDocs/curve.html)). Stand-ins in a window 960 by 540: 0.02 of the simulation's units was 7.7 pixels for a pendulum, 5e-11 for the Earth's orbit in metres, and 8e10 for a molecule in metres.

- **Many things as dots** (Dec 31 2026, stand-ins shown by `animate`): by a function saying where, by a field called `position`, and by a loop making circles, all ran for a gas. By name, a list of points is refused, having no named parts.

## How `animate` can be built

Tried Dec 30 2026 (laptop, window hidden): `animate`, `Picture`, `line`, `circle` and `overlay` written in Caracal over today's `Window`, with `x` and `y` as pairs.

- **The core needs nothing new in the compiler.** The pendulum had the same time and angle at 1 and 2 seconds as its bare loop, and a second call went on from the first.
- **No clock given** can be a default that gives `nan`: 60 steps a second then. A clock that forgets to move ran until the step count overflowed, so it needs its own stop.
- **Four gases, 5,000 particles, 2,000 pictures** as fast as they come: 11 s, the start counted, so about 5 ms a picture.
- **An interval's ends couldn't be read then** (built the same day, `x.start` and `x.end`), nor an interval printed. Swift has `lowerBound` and `upperBound` ([docs](https://developer.apple.com/documentation/swift/closedrange.md) *(summary)*).
- **A crash in the way,** fixed the same day (`default-function-crash`): a function given beside a parameter whose default, an unnamed function, was left out ended the compiler:

```
twice(mut x: f64) := x *= 2
go[T](mut s: T, step: mut T -> nothing, until: T -> bool = q => false) := step(s)
x := 1.0
go(x, twice)
```

**The plan** (the user's go, Dec 30 2026):

- **Its own Caracal file** beside `window.car`, joined only to a program naming `animate` or `animateAll`. `line`, `circle` and the like exist only there, and a program's own thing of the same name wins, a parameter or a variable too.
- **Stopping the program,** closed early or a clock standing still, asks the runtime, as Caracal has no way to say it yet.
- **Its cost** grows with the steps taken and the shapes drawn; a program without it pays one lookup.

## Drawing a long live plot

- **Lowest and highest per column** (above) suits only a curve that never turns back: a closed loop would be filled in solid. It also reads every point again for each picture. Reasoned, not tried.
- **Keeping the picture and drawing only the new pieces** costs what is new, but everything is drawn again when the axes change. Against the time they grow at every picture, unless they grow in jumps. Reasoned, not tried.

## Still to look at

Each is a decision of its own: several live plots, line or dots, and how a function taking any number of arguments is written (none does: [one or several](../design/one-or-many.md)).
