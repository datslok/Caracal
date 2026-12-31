# Trails in an animation

How a thing moving on screen leaves a trail, looked up and tried Dec 31 2026 (laptop). What was decided: [shapes.md](../design/shapes.md#trails).

## Others

| Tool | Who keeps the trail | How it is asked for |
|---|---|---|
| VPython ([trails](https://www.glowscript.org/docs/VPythonDocs/trail.html)) | The library, a point each time it draws | On the object, `make_trail=True`; `retain` keeps only the newest points, "Default is to retain all" |
| Manim ([TracedPath](https://docs.manim.community/en/stable/reference/manim.animation.changing.TracedPath.html)) *(summary)* | The library | A thing of its own, given a function that gives the point; `dissipating_time` lets it fade, off when left out |
| matplotlib ([double pendulum](https://matplotlib.org/stable/gallery/animation/double_pendulum.html)) *(summary)* | The program, a slice of its own arrays for each picture | - |
| Makie ([animations](https://docs.makie.org/stable/explanations/animation)) | The program, an observable list of points it adds to | - |

## Tried on `examples/planets.car`

Steps of 0.0005 years, half a year a second, in a window of 960 by 540; the programs are in `build/kept/plot/planets/`.

- **Kept by the program, every step, the whole run:** each picture draws all of it again. After 20 seconds it was at about year 8, the same program without trails near year 10.
- **Kept by the program, 100 points a year, the newest year:** kept pace. Nine lines more than no trails, three of them in the physics.
- **One point a picture is too few when it plays fast:** at 5 years a second Mercury gets three points a lap, and its trail is a star, Venus's a ragged polygon. At half a year a second it gets 29, and the circle is off by a tenth of a pixel. So a trail needs points from between the pictures too.
- **A function giving the points to follow,** `s => s.bodies[5].position` or a list of them, runs already under the type of a live plot's lines, `T -> (x: f64, y: f64)*`. For all the bodies it takes a loop, four lines.

## What it costs

As built, processor time a picture in milliseconds, of the 16.7 there are at 60 a second. A window of 1300 by 1300, hidden, the middle of three runs (`cost_trails.py`, laptop):

| Trail | Planets, 6 circles, 33 steps a picture | Gas, 1,000 dots, a step a picture |
|---|---|---|
| none | 1.1 | 1.3 |
| 0.25 | 1.2 | 6.0 |
| 1 | 1.5 | 14.5 |
| `inf`, the whole run of 12 years | 2.6 | - |
