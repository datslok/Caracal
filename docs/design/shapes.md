# An animation's shapes

Part of [Caracal's design](../DESIGN.md): what `draw` gives when [a simulation is shown moving](animations.md). Every decision here is the user's. How each was built: [animate.md](../architecture/animate.md).

## A shape's size is in the simulation's units

**The user's choice, Dec 30 2026: a shape's size is in the same units as its position,** and each shape says its size and colour in its own call (the colour [may be left out](#a-shape-without-a-colour) since Dec 31), in the order of [the window's](window.md): `line(start, end, thickness, color)`, `circle(center, radius, color)`:

```
drawPendulum(p: Pendulum) :=
    bob := (p.length * sin(p.angle), -p.length * cos(p.angle))
    return [line((0, 0), bob, 0.02, grey), circle(bob, 0.08, red)]
```

- **In metres, the bob's radius is 8 cm;** shown from twice as far, it looks half as large.
- **A line's thickness is the exception since Dec 31,** [in pixels](#a-lines-thickness-is-in-pixels); the `0.02` here is how it was first chosen, now `line((0, 0), bob, color = grey)`.
- **What is too small to see is drawn larger by the program,** as planets are: with a view 3 AU high in a window 1080 dots high, the Earth's radius is 0.015 dots.
- **A curve in a plot is the exception, its thickness in dots of the screen** (told to the user before the choice): its two axes may be seconds and radians.

**Why:** it is geometry, a circle at `(1, 0)` with radius 0.5 reaching from 0.5 to 1.5 whatever the 1 stands for. Weighed: always SI, the user's first thought, but the planets are in AU, a magnet's spins have no metres, and until [units](numbers.md#units-of-measure) are built nothing could check it. Once they are, a position and a size could be checked to be both lengths.

## A shape without a colour

**The user's choice, Dec 31 2026: a shape's colour may be left out, and all such shapes then have one colour,** white on the black background:

```
line((0, 0), bob)             # white
circle(bob, 0.08, red)        # its own colour, as before
```

- **On a light background it is black,** or a white one would hide everything (told to the user before the choice, as the next).
- **`color` in the settings changes it for the whole animation:** `AnimationSettings(x = -1.2 .. 1.2, y = -1.2 .. 0.2, color = (90, 170, 240))`. A shape's own colour still wins.

**Why:** adding or taking away a shape never changes another's colour, and a gas has one. Weighed, both drawn: the next colour of a list for each shape in turn, so the parts are told apart with nothing written, but a dot added at the pivot changed the rod's and the bob's colours, and a gas is a mix of them ([research](../research/PLOTS.md)). It is set once for the whole animation, so no function can change it halfway, which is why [a window](window.md#each-shape-says-its-colour-and-thickness) has none.

## A line's thickness is in pixels

**The user's choice, Dec 31 2026: a line's thickness is in pixels, and 2 when left out,** whatever the scale of the simulation:

```
line((0, 0), bob)                     # 2 pixels
line((0, 0), bob, color = red)        # 2 pixels, red
line((0, 0), bob, 3, red)             # 3 pixels
```

- **2 pixels for lines and 3 for dots, whatever the window's size** (the user's choice, the same day): size is relative to what a display can show, and making things look larger can come later, with a zoom. Weighed: growing with the window, the same picture only larger, but 3 is then 6. Where Windows enlarges everything, the whole window is, as before (told to the user).
- **Rule (the user's, Dec 31 2026): 2 pixels is the default thickness of every geometric shape that isn't a dot,** those still to come too. A circle is filled today, so it has no thickness.
- **A circle's radius stays in the simulation's units,** and is always written, as its size usually means something (told to the user before the choice).

**Why:** a simulation is there to be seen, whatever its scale, and a game draws in its own way anyway (the user's reason). A line looks the same for a molecule, a pendulum or an orbit, as a curve's in a plot does. The user saw 2 and 4 pixels side by side in a window, and found 4 overly thick. This changes the choice of Dec 30, the simulation's units for a thickness too. Weighed: keeping those, so a rod 2 cm thick is to scale with its bob, but beside a default in pixels `line((0, 0), bob, 3)` is then 3 metres, wider than the picture; and always written, but a line from the Sun to the Earth in metres then needs some 500 million. Left out: a default of 0.02 in the simulation's units, which fits a pendulum, but that line isn't seen and a molecule's fills the window ([research](../research/PLOTS.md)).

## Many things as dots

**The user's choice, Dec 31 2026: `dots` is given a list and a function saying where each one's dot is:**

```
drawGas(g: Gas) := dots(g.particles, p => p.position)
drawPendulums(angles: List[f64]) := dots(angles, a => (sin(a), -cos(a)))
```

**Why:** what is animated may not be a position (the user's reason), and it reads as `time = p => p.time` does. A list of points needs `p => p`. Weighed: `dots(g.particles)`, looking for a field called `position`, the shortest, but an error for points or angles; and no `dots`, a loop making a list of circles, which works today and gives each its own size and colour, but takes four lines in every simulation ([research](../research/PLOTS.md)).

**The user's choice, Dec 31 2026: a dot is 3 pixels across when its size isn't said,** seen beside 5 and 8 in a window. `size = 8` changes it. True sizes, as of balls that hit each other, are `circle`'s.

**As built,** told to the user, not reviewed: `dots(things, at, size, color)`, one size and one colour for all of them.

## A box

**The user's choice, Dec 31 2026: `box` draws the outline of a rectangle, given two opposite corners,** so the program says where a gas's walls are:

```
drawGas(g: Gas) := [box((0, 0), g.size), dots(g.particles, p => p.position)]
```

Its thickness and colour are a line's, 2 pixels and the shapes' colour when left out (told to the user before the choice).

**Why:** nearly every simulation can use a box, so making its lines by hand each time is silly (the user's reason). Weighed: four `line`s, nothing new and a wall can be left out, which they still do, but eight corners to write. Left out: a frame round the whole view, as a gas half as wide as its view would miss a wall.

**As built,** told to the user, not reviewed:

- **`box(corner, opposite, thickness, color)`,** any two opposite corners, in either order.
- **Its lines have their middle on the box's sides,** as every line on its ends, so a box as large as the view shows only the inner half of them: a view a little larger shows them whole.

**Rule (the user's, Jan 1 2027): an example draws a box, or a line, wherever its simulation has a boundary,** as the gas's walls and the drum's fixed edge. **Why:** one then sees exactly where it happens (the user's reason). A drum's edge is at zero, so black on black without it.

## A coloured surface

**The user's choice, Jan 1 2027: a surface is given as a grid, and a function giving each point's number;** `surface` is its working name. Built the same day:

```
surface(d.now)                          # a drum's heights, numbers already
surface(t.wave, z => z.density())       # a wave of complex numbers
```

**Why:** a simulation on a surface has a grid already, each point worked out from its neighbours (the user's reason). Weighed: a function of the place, `(x, y) => …`, but on a screen of so many pixels that only makes such a grid; and the numbers of columns and rows with a function of both, for a grid stored in another way, but the size is then written by hand ([research](../research/COLOURED_SURFACES.md)).

**A formula gets no way of its own, later either** (the user's choice, the same day): the program fills a grid from it and hands that over.

**The user's choice, the same day: where it lies may be left out, and it then fills the view:**

```
surface(d.now)                            # from edge to edge of the view
surface(d.now, x = 0 .. 1, y = 0 .. 1)    # where it is said to lie
```

- **In a view larger than the surface it is stretched, with no message,** until `x` and `y` are said.
- **`x` and `y` are written as in the settings,** the first and the last points lie exactly on the edges, and the first row is at the bottom, as `y` grows upwards (told to the user before the choice).

**Why:** the whole surface is usually what is looked at, and the settings say the same numbers already. Weighed: always said, so it never lies in the wrong place by accident, but the same numbers are then written twice. Left out: a point for each 1 of the simulation's units, which fits the slits, but of a drum 1 wide only a corner is then seen.

**The user's choice, the same day, from pictures: its colours are fire and ice when none are said.** Zero is black; above it dark red, orange, then pale yellow, below it dark blue, light blue, then nearly white:

| Part of the strongest | Above zero | Below zero |
|---|---|---|
| 0 | (0, 0, 0) | (0, 0, 0) |
| a third | (150, 25, 10) | (15, 50, 150) |
| two thirds | (255, 130, 20) | (60, 170, 255) |
| all | (255, 245, 190) | (235, 250, 255) |

**Why:** it looks cool (the user's reason), and the colour changes along with the brightness, so what is weak is seen and the peaks keep their shape. Weighed, all drawn with the drum and the slits: red and blue, the calmest, but what passes the slits is hard to see; and white and blue, like the white dots and lines, but white looks much stronger than blue.

**The user's choice, the same day: which numbers the colours cover is said as a third axis, `z`,** their own idea, from where to where as `x` and `y` are:

```
surface(d.now)                                         # z grows to fit what has been shown
surface(d.now, z = -1.2 .. 1.2)
surface(t.wave, w => w.density(), z = 0 .. 0.0003)     # brighter, so the stripes behind the slits are seen
```

- **Left out, it grows to fit all the numbers shown so far,** and never shrinks.
- **Black is zero where `z` holds zero,** else the end nearest to it: with `z = 280 .. 300`, 280 is black and 300 the brightest.
- **A number outside `z` gets the colour of the nearest end.** This and the line above were told to the user before the choice.

**Why:** it is essentially a third axis (the user's reason), so there is nothing new to learn, and it fits numbers far from zero. Weighed: `strongest = 0.0003`, one number, but 280 and 300 then look almost the same. For when it is left out, all drawn: each picture's own strongest number, always bright, but a drum almost flat then looks as strong as at its start; and always said, so a colour means one number through the whole run, but it has to be known before anything is seen. What was chosen has its price: one strong moment dims all that comes after.

**The user's choice, the same day, from pictures: it is smooth between the points, with a setting for blocks,** `smooth = false` as a working name:

```
surface(d.now)                       # the numbers blend from one point to the next
surface(s.spins, smooth = false)     # each pixel has the nearest point's number
```

With blocks, those along the edges are cut in half, as the first and the last points lie on the edges (told to the user before the choice).

**Why:** most of what is drawn so is continuous, a drum, a wave, heat, and looks it with few points too. Weighed: blocks when nothing is said, showing only what was calculated, as a magnet's spins need, where smooth puts black lines between up and down; but a coarse drum is then a mosaic.

As built, told to the user, not reviewed:

- **Rows of different lengths stop the program,** and so do bounds that run backwards. A grid with no points draws nothing.
- **A point that is `nan` leaves a gap,** what lies under it seen; where it is smooth, all the way to the points around it. One that is `inf` is as strong as `z` lets it be, and doesn't stretch `z`.
- **Only what is shown stretches `z`,** not the steps between two pictures. Each surface has its own, known by the surfaces' order, and keeps it when it isn't drawn for a while; a second `animate` starts anew.
- **Where all numbers are one and the same, all is black.**
- **A trail lies over the surfaces that are under every other shape,** else a surface filling the view would hide it. Under all other shapes, as before.
- **More points than pixels:** each pixel asks the points nearest to it, so what is finer than a pixel may be missed.

**The user's choice, Jan 1 2027: its speed is fine for now,** one processor core colouring every dot, as only the basics are wanted here ([measured](../research/COLOURED_SURFACES.md#what-it-costs)). Several dots at a time, all the cores or the graphics card wait.

**Still open:** choosing other colours, and what zero looks like on a light background.

## Trails

**The user's choice, Dec 31 2026: Caracal remembers where something has been,** and draws it as a trail; built in phase 5, before the planets move on screen, where it had waited for phase 13. Built the same day.

- **It looks as in the trial the user saw and liked:** a thin line, 1 pixel, grey behind a white dot, equally strong all along, showing the newest year of the planets' run. Mercury, Venus and Earth draw whole circles, Mars about half, Jupiter a twelfth.

**Why:** a physicist shouldn't need to know how to make an animation ([the rule](animations.md#one-function-animates-a-simulation)), and every later simulation gets trails. Weighed: kept by the program, nothing new in Caracal, but nine more lines, three of them inside the physics; and no trails until phase 13, the shortest, but the planets are then six dots with no orbits seen ([research](../research/TRAILS.md)).

**The user's choice, Dec 31 2026: a trail is asked for on the shape that leaves it, `trail = 1`,** as long as the last 1 of the simulation's own time, as `follow` counts it: a year of the planets', a second of a pendulum's:

```
drawSystem(s: System) := dots(s.bodies, b => b.position, 5, trail = 1)
circle(bob, 0.08, red, trail = 1)      # the pendulum's bob; its rod leaves none
```

**Why:** which shapes leave one, and how long, is said where they are drawn, beside their size and colour, as VPython does. Weighed: a function in the call, `trail = s => s.bodies[5].position`, which can follow what isn't drawn, as the barycenter, but needs a loop for all six bodies, and its length said elsewhere; and one setting for the whole animation, on and off in one place, but all or nothing.

Told to the user before the go:

- **It is 1 pixel thick,** where other lines are 2, in the shape's own colour, dimmed: grey behind white. It doesn't fade towards its end.
- **It is as smooth however fast it plays:** where there is a trail, Caracal asks `draw` after every step, so a `print` in `draw` prints more often.
- **`trail = inf` is the whole run;** left out there is none.
- **`line` and `box` have none,** as they have no single point to follow.
- **Whose trail is whose is known by the shapes' order,** so when their number changes all trails start anew.

As built, told to the user, not reviewed:

- **All trails of a simulation lie below all its shapes,** but [over a surface](#a-coloured-surface) under them all.
- **Where a trail crosses itself it is no brighter,** nor where it crosses the next one of the same colour. One of another colour lies on top.
- **Without a `time`,** 60 steps are 1, as in `animate`.
- **A shape whose place is `nan` leaves a gap,** and one that jumps leaves a straight line.
- **A second `animate` starts with no trails,** and one of a negative length stops the program.

## One shape or a list of them

**The user's choice, Dec 31 2026: `draw` gives one shape or a list of them,** and `animate` lays a list over each other itself, the last on top:

```
drawBall(b: Ball) := circle((0, b.height), 0.1, red)
drawPendulum(p: Pendulum) :=
    bob := (p.length * sin(p.angle), -p.length * cos(p.angle))
    return [line((0, 0), bob, color = grey), circle(bob, 0.08, red)]
```

**Why:** the one coding knows which parts they want, makes them and hands them over, and `animate` does the rest (the user's reason); it is also the live plot's rule, one point or a list. This changes the choice of Dec 30, one `Picture` always. Weighed: always a list, `[circle(…)]`, nothing new in the language, but brackets round a single shape.

**Rule (the user's go, Dec 31 2026, on ChatGPT's idea): what takes something to draw takes one or a list of them,** wherever both make sense.

**It is written `draw: T -> Picture*`** (the user's choice, the same day): [one or several](one-or-many.md).

**Still open:** whether `overlay` stays, for several shapes used as one, as a list inside a list is an error.
