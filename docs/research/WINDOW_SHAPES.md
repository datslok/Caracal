# Lines and circles in a window

Research for phase 5's shapes, Dec 30 2026. The window itself: [GAME_WINDOW.md](GAME_WINDOW.md); what is decided: [window.md](../design/window.md). A page marked *(summary)* was seen only through a search's summary, not read.

## How others write them

| Tool | A filled circle | A thick line | Colour and thickness |
|---|---|---|---|
| raylib ([header](https://raw.githubusercontent.com/raysan5/raylib/master/src/raylib.h) *(summary)*) | `DrawCircle(x, y, radius, color)`, `DrawCircleV(center, radius, color)` | `DrawLineEx(start, end, thick, color)` | In the call |
| pygame-ce ([docs](https://pyga.me/docs/ref/draw.html)) | `circle(surface, color, center, radius, width=0)` | `line(surface, color, start_pos, end_pos, width=1)` | In the call; a circle's width of 0 means filled |
| macroquad ([docs](https://docs.rs/macroquad/0.3.25/macroquad/shapes/index.html) *(summary)*) | a centre, a radius, a colour | two ends, a thickness, a colour | In the call |
| Processing ([circle](https://processing.org/reference/circle_.html), [strokeWeight](https://processing.org/reference/strokeWeight_.html)) | `circle(x, y, extent)`, the extent its whole width | `line` after `strokeWeight(4)` | Set before, kept until changed *(summary)* |
| Luxor, Julia ([docs](https://juliagraphics.github.io/Luxor.jl/dev/howto/simplegraphics) *(summary)*) | `circle(Point(0, 0), 20, action = :fill)` | after `setline(10)` | Set before |
| nannou, Rust ([guide](https://guide.nannou.cc/tutorials/basics/drawing-2d-shapes)) | `draw.ellipse().w(300.0).h(200.0).x_y(200.0, -100.0)` | `draw.line().start(a).end(b).weight(4.0)` | Chained onto the shape |
| VPython ([curve](https://glowscript.org/docs/VPythonDocs/curve.html)) | an object of its own | `curve(pos=[a, b], color=color.yellow)` | Given to the object |

- **A place** is a point in all of them for a line with a thickness, but for macroquad and Processing, which take four numbers *(from memory)*. raylib has both kinds for a circle.
- **Many points in one line:** raylib's `DrawLineStrip` has no thickness; pygame's `lines(surface, color, closed, points, width=1)` has one, its smooth `aalines` none; nannou has `polyline().weight(3.0)`.
- **Which way y grows:** down from the top left corner in most; nannou puts (0, 0) in the middle, "like a graph".
- **LÖVE's pages** refused to be read, so it isn't here.

## Smooth edges

- **How far a dot is from the shape** is enough for both ([Quilez](https://iquilezles.org/articles/distfunctions2d/)): from a circle, the distance to its centre less the radius; from a line, the distance to the nearest place on it, less half its thickness, which also rounds its ends.
- **The shade** goes from full to none over about one dot at the edge *(from memory)*. One method for both shapes and every thickness, where Wu's draws only thin lines.
- **Its cost** should grow with the dots a shape's box covers; a long slanted line's box is mostly empty, so each row should start where the line is. Built so and measured (`docs/BUILDLOG.md`, `window-lines-circles`).
- **pygame's thick lines** have squared ends, so lines joined at a corner leave a gap; round ends fill it.

## A place, tried in Caracal

Dec 30 2026, with a stand-in window that prints what it is given.

| Parameters | `(240, 40)` | A struct of the program's, `p.position` | A tuple with names, `x` and `y` |
|---|---|---|---|
| Numbers, `x: f64, y: f64` | written `240, 40` | written `p.position.x, p.position.y` | written `q.x, q.y` |
| A tuple, `center: (x: f64, y: f64)` | works | an error; `(p.position.x, p.position.y)` works | works; `(y := 1.0, x := 2.0)` is an error, "`x` and `y` are swapped" |
| No type, reading `center.x` | an error told inside `window.car` | works | works |
| An interface asking for `x: f64` and `y: f64` | an error, it has no field `x` | works | works; `(x := 240, y := 40)` is an error, its parts being i64s |

- **Four numbers in the wrong order,** `line(240, bobX, 40, bobY, …)`, run in silence and draw another line.
- **Letting an interface name a bare `(240, 40)`'s parts** would give the order of its lines a meaning, where today it goes by names alone.
- **A struct's field may be such a tuple:** with `position: (x: f64, y: f64)`, `p.position.x += 0.5` and `circle(p.position, …)` both work, but tuples have no `+`.
