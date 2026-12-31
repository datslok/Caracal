# Animations

Part of [Caracal's design](../DESIGN.md): a simulation shown moving. Every decision here is the user's, made on Dec 30 2026 unless it says otherwise. The plot beside it: [the live plot](live-plot.md). A plot alone: [plotting](plotting.md).

## One function animates a simulation

**Rule (the user's, Dec 30 2026): a simulation is animated by one function of Caracal's, perhaps with some settings, and everything else is handled outside the program.** Built Dec 31 2026 for one simulation, without a live plot; what isn't built says so below.

**Why:** "a physicist shouldnt need to know how to make an animation to be able to do it in caracal" (the user's words). They had noticed that the ideal gas was cluttered with animation code: 32 of its 100 lines that aren't blank only draw. Weighed: the program keeps its loop and Caracal only scales and places what is drawn, 6 lines instead of 32; what happens each frame is then seen in the program, but the loop is still written in every simulation.

**The user's choice, Dec 30 2026: it needs no control while it runs, and nothing beyond 2D, for now.** A program steered by keys writes its own loop, as snake does.

**The user's choice, Dec 30 2026: it is `animate(state, step, draw, settings)`,** what it is, how it changes, and how it looks; the settings, chosen after, are further down. `step` and `draw` are functions, unnamed or with names of the program's own:

```
animate(gas, step = g => g.step(0.01), draw = g => dots(g.particles, p => p.position), settings = settings)

moveGas(mut g: Gas) := g.step(0.01)
drawGas(g: Gas) := dots(g.particles, p => p.position)
animate(gas, moveGas, drawGas, settings)
```

**Why:** it asks nothing of the simulation, which may be a struct, a list or a number, with or without a time: a drum's two lists that swap, or a formula of `t`. Weighed: a method `picture(self)` in the simulation, the shortest call, but drawing is then back inside the physics; `animate` calling `step(dt)` and reading `time` itself, which only some simulations have. Of the names, `move` says too little for a drum or a magnet's spins, and `picture` sounds as if it took a picture, not the function making one ([research](../research/PLOTS.md)).

**With it** (told to the user before the choice):

- **The starting state is drawn before the first step,** or the initial conditions are never seen.
- **The state is really moved on,** so it can be used afterwards, as the ideal gas's table does. A second `animate` goes on from there, and the state has to be a variable: `animate(Pendulum(1.2), …)` is an error.
- **`draw` only looks at the state** and gives a `Picture`, the one type for all that can be shown: dots, curves, surfaces, lines, circles and squares; [or a list of them](#one-shape-or-a-list-of-them).
- **`overlay([rod, bob])` lays pictures over each other,** the last on top, and gives one picture. Not `+`: order matters here, and an operator only looks at its sides, so adding many one by one would copy each time.
- **The time step stays in the program's own `step`.** How many steps a picture takes is counted, not timed, so a slow computer plays slower but gives the same numbers.

**The user's choice, Dec 30 2026: the settings are a struct,** given last, with a default for everything but the view; `AnimationSettings` is its working name:

```
settings := AnimationSettings(x = 0 .. 2, y = 0 .. 1, width = 1920, height = 1080)
animate(gas, stepGas, drawGas, settings)
```

It holds what is true for the whole animation: the window's size, frames per second, the speed, the background, and [the colour of shapes given none](#a-shape-without-a-colour). A shape or a curve says its own colour and label, as [in a window](window.md). **Why:** many more settings are expected; the state, `step` and `draw` stay in sight however many there are, and a set of them is named once and used again. Weighed: settings straight in the call, `stepsPerFrame = 10`, shorter for one or two, but written out again for each animation.

**The user's choice, Dec 31 2026: the background is black when the settings don't say one,** and `background` changes it:

```
settings := AnimationSettings(x = 0 .. 2, y = 0 .. 1, background = (255, 255, 255))
```

It fills the whole window, what the view leaves of it too (told to the user before the choice). **Why:** what moves is mostly bright, and stands out most on black. Weighed, all three drawn: dark grey, softer to look at for long; and white, which fits a report, but pale colours fade on it ([research](../research/PLOTS.md)).

**The user's choice, Dec 30 2026: the program says how much of the world is shown, for now, in the settings struct;** zooming, panning and the like can come later. **Why:** a view fitted to each picture would change size as a pendulum swings. Weighed: a view that only grows, with nothing to say but a zoom now and then; and running the simulation once unseen to find its reach, steady, but with a wait first and an end that must be known.

**The user's choice, Dec 30 2026: the view is two intervals, from where to where in each direction:**

```
settings := AnimationSettings(x = -1.5 .. 1.5, y = -1.5 .. 0.5)
```

**When its shape isn't the window's, it is fitted in the best way possible,** "like an ultra widescreen video played on a 16:9 monitor" (the user's words): all of it is seen, as large as the window allows, one scale in both directions, and what is left of the window stays empty.

**Why:** it reads as a graph's axes do, and the edges are seen in the program. Weighed: a middle and a width, `center = (0, -0.5), across = 3`, which always has the window's shape and moves like a camera, but its edges have to be worked out ([research](../research/PLOTS.md)).

**The user's choice, Dec 30 2026: the view must be said,** so `animate` without settings is an error, and so are settings without `x` and `y`. This changes the same day's choice that the settings may be left out. **Why:** nobody gets a half-empty window and wonders why, and it can be loosened later with no old program breaking. Weighed: a standard view from -1 to 1 both ways, so the shortest call works, but half of a gas 2 wide is then out of sight, and planets altogether, with no message. Left out: fitted to the first picture, which a pendulum starting at one side swings out of.

**The user's choice, Dec 30 2026: it ends when a condition on the state is true,** given in the call as `until`:

```
animate(pendulum, p => p.step(0.01), swing, settings, until = p => p.time >= 20)
animate(ball, b => b.step(0.01), dot, settings, until = b => b.height <= 0)
```

**Why:** it says what is meant, and it can stop at an event, as a ball landing, with no length known beforehand. Weighed: a number of steps in the settings, `steps = 2000`, always exact and fit for a simulation without a time, but worked out by hand from the time step ([research](../research/PLOTS.md)). A sum of time steps is rounded, so a condition on time may take one step more: up to 10 by 0.01 takes 1,001.

**The user's choice, Dec 30 2026: `until` is checked after each step,** never before the first:

```
ball := Ball(0.0, 10.0)      # on the ground, thrown upwards
animate(ball, b => b.step(0.01), dot, settings, until = b => b.height <= 0)
```

**Why:** the ball flies, and lands at 2.03 s. A state already at its end still takes one step, which rarely matters. Weighed: before each step too, as a `while` does, so a run already done takes none, but this ball then ends at time 0, never having moved. Left out: only at each picture, as the result would depend on the frame rate.

**The user's choice, Dec 30 2026: with no `until` it goes on forever,** until the window is closed. **Why:** `animate` has the loop, so nothing else says how many steps there are, and a pendulum or planets have no end of their own. Weighed: an error, as for the view, so that every calculation has a length; but a missing end only means that it keeps moving.

**The user's choice, Dec 30 2026: closed before its `until` is true, the program stops,** and nothing after `animate` runs:

```
animate(ball, b => b.step(0.01), dot, settings, until = b => b.height <= 0)
print(ball.time)            # printed only if the ball landed
```

- **With no `until`, closing is the end,** and the program goes on (told to the user before the choice).
- **It says why in one line, but only where a terminal or a command window is already open** (told to the user before the choice), as a print would open [a command window](window.md#a-command-window-only-for-a-program-that-prints) just after the user closed one.
- **A program with its own loop** decides for itself, as before.

**Why:** closing early then always ends the program (the user's idea), and who only wants the numbers leaves out the animation. It changes the same day's choice, made for the ideal gas, that the rest is calculated at once. Weighed: keeping that, so one can stop watching and still get the answer, but an `until` that never comes true then runs on unseen, for ever ([research](../research/PLOTS.md)). Left out: going on with a run half done, whose numbers would be wrong with no message; and stopping without an `until` too, as nothing after `animate` could ever run.

**The user's choice, Dec 30 2026, "a good place to start": several simulations are animated by describing one,** and Caracal moves, draws and places them all. Not built yet; `animateAll` is its working name:

```
show(gas: Gas) := dots(gas.particles, p => p.position)
settings := AnimationSettings(x = 0 .. 2, y = 0 .. 1)
animateAll(gases, g => g.step(0.01), show, settings)
```

- **Caracal picks the number of columns that makes the places largest,** filled in the list's order, left to right, then down, with equal gaps, the whole in the window's middle. It goes by the view, the window and the number of simulations, never by what moves, so the places stay put.
- **All have the same view,** so sizes can be compared: a place is as large as the view, and a gas half as wide fills half of it.
- **An `until` counts for each one:** each stops at its own end, and the animation ends when the last one stops.
- **A name of its own,** as a function has one version, and a single simulation may itself be a list, as a drum is.

**Why:** Caracal should "handle as much of the complexity as possible so the guy trying to look at his physics doesnt have to know about it" (the user's words). Weighed, both with `animate` and a list as its state: `column([row([…]), row([…])])`, laid out like the window, which the user found overly complex; and each picture moved by hand in one world, exact, but the places and gaps are worked out by the program ([research](../research/PLOTS.md)).

**The user's choice, Dec 30 2026: how fast it plays is said by `time` and `speed`, and both may be left out:**

```
stepPendulum(mut p: Pendulum) := p.step(0.001)

settings := AnimationSettings(x = -1.2 .. 1.2, y = -1.2 .. 0.2, speed = 2)
animate(pendulum, stepPendulum, drawPendulum, settings, time = p => p.time)
```

| Written | What is seen |
|---|---|
| neither | 60 steps a second |
| `time` | real time |
| `time` and `speed = 2` | twice real time |
| `speed = 2` | 120 steps a second |

- **`time`, in the call, shows where the simulation keeps its clock.** Before each picture Caracal takes steps until the clock has caught up with the screen, so no one works out steps per picture. It may be any number that grows: `time = m => m.flips` with `speed = 200` shows 200 flips a second.
- **`speed`, in the settings, is 1 when left out.**
- **A step that doesn't move the time forward stops the program with an error,** or Caracal would step for ever, waiting for the clock (found by ChatGPT, whose answer the user pasted).
- **Frames per second stays a setting,** and only decides how smooth it looks.

**Why:** the time step decides how accurate the physics is, so it stays in the program's own `step`, and changing it never changes how fast the animation looks. Weighed: the time step in the settings, handed to `step` as `dt`, so Caracal knows the time by itself, but an animation's setting would then change the physics, and a magnet's spins have none; and `stepsPerSecond`, fit for every simulation, but worked out by hand, and beside `speed` one of the two would be ignored in silence ([research](../research/PLOTS.md)).

**A live plot beside the picture,** asked for with `plot`, not built yet: [the live plot](live-plot.md).

**The user's choice, Dec 30 2026: a shape's size is in the same units as its position,** and each shape says its size and colour in its own call (the colour [may be left out](#a-shape-without-a-colour) since Dec 31), in the order of [the window's](window.md): `line(start, end, thickness, color)`, `circle(center, radius, color)`:

```
drawPendulum(p: Pendulum) :=
    bob := (p.length * sin(p.angle), -p.length * cos(p.angle))
    return [line((0, 0), bob, 0.02, grey), circle(bob, 0.08, red)]
```

- **In metres, the bob's radius is 8 cm;** shown from twice as far, it looks half as large.
- **A line's thickness is the exception since Dec 31,** [in pixels](#a-lines-thickness-is-in-pixels); the `0.02` here is how it was first chosen, and still built.
- **What is too small to see is drawn larger by the program,** as planets are: with a view 3 AU high in a window 1080 dots high, the Earth's radius is 0.015 dots.
- **A curve in a plot is the exception, its thickness in dots of the screen** (told to the user before the choice): its two axes may be seconds and radians.

**Why:** it is geometry, a circle at `(1, 0)` with radius 0.5 reaching from 0.5 to 1.5 whatever the 1 stands for. Weighed: always SI, the user's first thought, but the planets are in AU, a magnet's spins have no metres, and until [units](numbers.md#units-of-measure) are built nothing could check it. Once they are, a position and a size could be checked to be both lengths.

### A shape without a colour

**The user's choice, Dec 31 2026: a shape's colour may be left out, and all such shapes then have one colour,** white on the black background:

```
line((0, 0), bob, 0.02)       # white
circle(bob, 0.08, red)        # its own colour, as before
```

- **On a light background it is black,** or a white one would hide everything (told to the user before the choice, as the next).
- **`color` in the settings changes it for the whole animation:** `AnimationSettings(x = -1.2 .. 1.2, y = -1.2 .. 0.2, color = (90, 170, 240))`. A shape's own colour still wins.

**Why:** adding or taking away a shape never changes another's colour, and a gas has one. Weighed, both drawn: the next colour of a list for each shape in turn, so the parts are told apart with nothing written, but a dot added at the pivot changed the rod's and the bob's colours, and a gas is a mix of them ([research](../research/PLOTS.md)). It is set once for the whole animation, so no function can change it halfway, which is why [a window](window.md#each-shape-says-its-colour-and-thickness) has none.

### A line's thickness is in pixels

**The user's choice, Dec 31 2026: a line's thickness is in pixels, and 2 when left out,** whatever the scale of the simulation. Not built yet, until then it is in the simulation's units and has to be written:

```
line((0, 0), bob)                     # 2 pixels
line((0, 0), bob, color = red)        # 2 pixels, red
line((0, 0), bob, 3, red)             # 3 pixels
```

- **Still open:** whether 2 stay 2 in a larger window, or grow with it (the user's question).
- **A circle's radius stays in the simulation's units,** and is always written, as its size usually means something (told to the user before the choice).

**Why:** a simulation is there to be seen, whatever its scale, and a game draws in its own way anyway (the user's reason). A line looks the same for a molecule, a pendulum or an orbit, as a curve's in a plot does. The user saw 2 and 4 pixels side by side in a window, and found 4 overly thick. This changes the choice of Dec 30, the simulation's units for a thickness too. Weighed: keeping those, so a rod 2 cm thick is to scale with its bob, but beside a default in pixels `line((0, 0), bob, 3)` is then 3 metres, wider than the picture; and always written, but a line from the Sun to the Earth in metres then needs some 500 million. Left out: a default of 0.02 in the simulation's units, which fits a pendulum, but that line isn't seen and a molecule's fills the window ([research](../research/PLOTS.md)).

### Many things as dots

**The user's choice, Dec 31 2026: `dots` is given a list and a function saying where each one's dot is.** Not built yet:

```
drawGas(g: Gas) := dots(g.particles, p => p.position)
drawPendulums(angles: List[f64]) := dots(angles, a => (sin(a), -cos(a)))
```

**Why:** what is animated may not be a position (the user's reason), and it reads as `time = p => p.time` does. A list of points needs `p => p`. Weighed: `dots(g.particles)`, looking for a field called `position`, the shortest, but an error for points or angles; and no `dots`, a loop making a list of circles, which works today and gives each its own size and colour, but takes four lines in every simulation ([research](../research/PLOTS.md)).

**The user's choice, Dec 31 2026: a dot is 3 pixels across when its size isn't said,** seen beside 5 and 8 in a window. `size = 8` changes it. True sizes, as of balls that hit each other, are `circle`'s.

### A box

**The user's choice, Dec 31 2026: `box` draws the outline of a rectangle, given two opposite corners,** so the program says where a gas's walls are. Not built yet:

```
drawGas(g: Gas) := [box((0, 0), g.size), dots(g.particles, p => p.position)]
```

Its thickness and colour are a line's, 2 pixels and the shapes' colour when left out (told to the user before the choice).

**Why:** nearly every simulation can use a box, so making its lines by hand each time is silly (the user's reason). Weighed: four `line`s, nothing new and a wall can be left out, which they still do, but eight corners to write. Left out: a frame round the whole view, as a gas half as wide as its view would miss a wall.

### One shape or a list of them

**The user's choice, Dec 31 2026: `draw` gives one shape or a list of them,** and `animate` lays a list over each other itself, the last on top:

```
drawBall(b: Ball) := circle((0, b.height), 0.1, red)
drawPendulum(p: Pendulum) :=
    bob := (p.length * sin(p.angle), -p.length * cos(p.angle))
    return [line((0, 0), bob, 0.02, grey), circle(bob, 0.08, red)]
```

**Why:** the one coding knows which parts they want, makes them and hands them over, and `animate` does the rest (the user's reason); it is also the live plot's rule, one point or a list. This changes the choice of Dec 30, one `Picture` always. Weighed: always a list, `[circle(…)]`, nothing new in the language, but brackets round a single shape.

**Rule (the user's go, Dec 31 2026, on ChatGPT's idea): what takes something to draw takes one or a list of them,** wherever both make sense.

**It is written `draw: T -> Picture*`** (the user's choice, the same day): [one or several](one-or-many.md).

**Still open:** whether `overlay` stays, for several shapes used as one, as a list inside a list is an error.

**As built,** told to the user, not reviewed:

- **The window is 960 by 540, `framesPerSecond` 60,** when the settings don't say.
- **An empty or endless view, a `speed` or a `framesPerSecond` of 0 or less** stops the program where the settings are made.
- **A background is light when it looks as bright as a grey of 128 or more:** pure green is, pure red and blue aren't.
- **What reaches out of the view isn't seen,** also where the window is larger than the view.
- **The state `until` was true for is drawn** before the window closes.
- **The clock is checked before `until` is asked,** so a last step that leaves it standing is an error too.
- **The state may be a part of a variable,** a field or an element, but no slice.
- **A step that gives a new state back and changes nothing,** `next(k: i64) := k + 1`, is taken: its answer is dropped and the picture stands still, with no message.
- **Closed early, the program ends with exit code 0,** as closing a window is no error, and says "the window was closed before the animation's `until` was true, so the program stops".
