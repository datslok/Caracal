# A window to draw in

Part of [Caracal's design](../DESIGN.md). Every decision here is the user's, made on Dec 28 2026 unless a section says otherwise. Built the same day, the first program for it [a game of snake](../../examples/snake.car) (the user's ask); how it works: [desktop-window.md](../architecture/desktop-window.md).

## The program has the loop

**Rule (the user's): a program that draws writes its own loop; Caracal gives it the window, not the loop.** The names are not decided:

```
window := Window(480, 480)
while window.isOpen() do
    if window.pressedLeft() then game.turn(-1, 0)
    game.move()
    for part in game.snake do
        window.square((part.x * 40, part.y * 40), 38, green)
    window.show(framesPerSecond = 10)
```

**Why:** everything that happens stands in the program, read from top to bottom, and a simulation that draws as it goes looks the same as a game. Weighed: `play(game)`, where Caracal runs the loop and calls the program's `update` and `draw`, as LÖVE and Pygame Zero do ([research](../research/GAME_WINDOW.md)): no loop to write, but what runs when is hidden. It can be written on top of the window, in Caracal.

**A simulation is the exception, the user's choice, Dec 30 2026:** it is animated by one function of Caracal's, perhaps with some settings, and everything else is handled outside the program ([animations](animations.md)). A program may still write its own loop.

**Rule (the user's): no feature made only for games is built into Caracal;** if there is to be one, it goes in a library for games.

## A place is a point

**The user's choice, Dec 30 2026: a shape's place is given as a point, `(x: f64, y: f64)`,** a line's as its two ends:

```
pivot := (240, 440)
bob := (240 + 200 * sin(angle), 440 - 200 * cos(angle))
window.line(pivot, bob, 3, red)
window.circle(bob, 12, red)
window.circle((240, 440), 12, red)
```

**Why:** a line connects two points, as in maths, and four numbers in a row lose that: `line(240, bobX, 40, bobY, …)` draws another line in silence. Weighed: plain numbers, as `window.square` first took, with the fewest brackets; and anything having an `x` and a `y`, which takes a struct of the program's own but not a bare `(240, 40)` ([research](../research/WINDOW_SHAPES.md)).

A struct of the program's own with just an `x` and a `y` passes as a point, `window.circle(p.position, 3, red)` ([a struct as a tuple](struct-as-tuple.md)).

## The program places the origin, and y grows up

**The user's choice, Dec 30 2026: `x` grows to the right and `y` upwards, as in a graph, and the program says where `(0, 0)` is.** It is given when the window is made, counted from the bottom left corner, which is where it sits when none is given:

```
window := Window(480, 480)                         # (0, 0) is the bottom left corner
window := Window(480, 480, origin = (240, 240))    # (0, 0) is the middle: 240 right, 240 up
```

A pendulum hangs from the origin:

```
window := Window(480, 480, origin = (240, 440))
bob := (200 * sin(angle), -200 * cos(angle))
```

**Why:** an animation and a graph then agree, "so you can easily plot them together or swap between them later" (the user's reason), and maths goes in as written: `y` is a height, and `vy -= g * dt` falls. Weighed: `y` growing down from the top left corner, as in most tools ([research](../research/WINDOW_SHAPES.md)). There a grid's row 0 is at the top by itself, but every height is turned over by hand, and one forgotten falls upwards with no error. The origin was the user's own idea.

**What follows** (told to the user before the go):

- **It may change while running:** `window.origin = (100, 240)` moves what is drawn after it, so a game can follow its player. A function does it only through a `mut window`.
- **A square's place is its bottom left corner.**
- **A grid with row 0 at the top needs a minus sign:** with `origin = (0, 480)`, row `row` of 40 is at `(0, -(row + 1) * 40)`.

## Each shape says its colour and thickness

**The user's choice, Dec 30 2026: a shape is given its colour, and a line its thickness, in the call that draws it,** as `window.square` takes its colour:

```
window.line(pivot, bob, 3, grey)
window.circle(bob, 12, red)
window.circle(pivot, 4, grey)
```

**Why:** each line says everything about its shape, so it can be moved or deleted and no other shape changes. Weighed: `window.color = grey`, kept until changed, shorter for many shapes alike. But a function that sets the colour to red leaves it red for its caller's next circle, with no error. Shapes that look alike are drawn in a loop or a small function, which says the colour once. raylib, pygame and macroquad give it in the call, Processing and Luxor set it before ([research](../research/WINDOW_SHAPES.md)).

## A line's ends are round

**The user's choice, Dec 30 2026:** a line ends in half a circle as wide as the line, so lines drawn from point to point join smoothly:

```
for i in 1 ..< points.len() do
    window.line(points[i - 1], points[i], 20, grey)
```

**Why:** a curve is many short lines, and flat ends leave a notch at each corner of a thick one. Weighed: flat ends, exact for a thick bar or a wall, where a round one reaches half its thickness past each point.

**With it** (told to the user before the go):

- **The order:** `line(start, end, thickness, color)` and `circle(center, radius, color)`, a circle always filled.
- **In the window's units:** a thickness and a radius grow with the screen's scale, as a square's side does.
- **A thickness or a radius of 0 or less draws nothing,** with no error, as a square's side does.
- **What is drawn later covers what was drawn before.**
- **Left out until something needs them:** a circle's outline, see-through colours, and one call for many points.

## A simulation is watched while it is measured

**The user's choice, Dec 30 2026: the ideal gas is shown while it is measured,** its four gases side by side, and its table is printed after:

```
while window.isOpen() and gases[0].time < measuredFor do
    for i in 0 ..< gases.len() do
        gases[i].step(0.01)
        draw(window, gases[i], corners[i])
    window.show()
```

**Why:** the picture shows what the table says. That the numbers come last is no loss: "if you just want the numbers at once you just dont ask for an animation" (the user's reason). Weighed: the table first, at once, then a gas of its own to look at, which isn't one of those measured.

**What is measured never depends on the window** (brought by the user the same day), in a program with its own loop, as this one: the simulation says when it is done, and the window then closes by itself. Closed early, it only ends the watching: the rest is calculated at once, and the table is the same. In `animate`, chosen later that day, [closing early stops the program](animations.md), so the ideal gas rewritten with it prints no table then.

## A command window only for a program that prints

**Rule (the user's, Dec 30 2026): a program that prints something opens a command window, and one that doesn't opens none. Once open, it stays until the user closes it.** Not built yet: until then every program started by a double click gets one, gone when the program ends.

**Why:** a game shows only its own window, and what a program prints can be read. The ideal gas prints its table last, and started by a double click its command window closed with it, the table unseen.

**What follows** (told to the user before the go):

- **It opens at the first print, not at the start:** snake shows only the game until its score is printed.
- **An error that stops a program counts as printing,** or the program would vanish without a word.
- **Started from a terminal, nothing changes:** the text is printed there, and the program ends as it does now.

Weighed: it closes with the program, which leaves nothing on the screen but loses what is printed last; and it closes at any key, which a player pressing the arrow keys would hit at once. How: [research](../research/GAME_WINDOW.md).

## For now, something playable

**The user's choice, Dec 28 2026:** something to play with first; the window is designed much more carefully with the plots (phase 13), so nothing here binds them. Until then:

- **The window answers when the program reaches `show`,** with no thread of its own: dragged, it holds the program until let go, and a frame of several seconds looks frozen. Left for the plots to settle: a second thread, whose window always answers ([research](../research/GAME_WINDOW.md)).
- **The names are the sketch's,** picked by Claude and easy to change: a colour is a tuple, `(40, 200, 80)`, and each key a method, `pressedLeft()`, true for the frame after the key goes down.

## Still open

- **How it is written:** the names, how a colour itself is written, and keys, asked one at a time with the plots' window. Phase 5's quick shapes and plots ([plotting](plotting.md)) ask first how they are written themselves; they bind phase 13 no more than snake does.
- **Where the window lives:** plots need the same one ([plotting](plotting.md)), so it isn't only for games. Until there is `import` (phase 9) it can only be built in; whether it then moves to the standard library is not decided.
- **A title and a written score** wait for text, phase 8.
