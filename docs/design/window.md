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
        window.square(part.x * 40, part.y * 40, 38, green)
    window.show(framesPerSecond = 10)
```

**Why:** everything that happens stands in the program, read from top to bottom, and a simulation that draws as it goes looks the same as a game. Weighed: `play(game)`, where Caracal runs the loop and calls the program's `update` and `draw`, as LÖVE and Pygame Zero do ([research](../research/GAME_WINDOW.md)): no loop to write, but what runs when is hidden. It can be written on top of the window, in Caracal.

**Rule (the user's): no feature made only for games is built into Caracal;** if there is to be one, it goes in a library for games.

## A place is a point

**The user's choice, Dec 30 2026: a shape's place is given as a point, `(x: f64, y: f64)`,** a line's as its two ends. Not built yet; the methods' names and the order of the rest are not decided:

```
pivot := (240, 40)
bob := (240 + 200 * sin(angle), 40 + 200 * cos(angle))
window.line(pivot, bob, 3, red)
window.circle(bob, 12, red)
window.circle((240, 40), 12, red)
```

**Why:** a line connects two points, as in maths, and four numbers in a row lose that: `line(240, bobX, 40, bobY, …)` draws another line in silence. Weighed: plain numbers, as `window.square` takes today, with the fewest brackets; and anything having an `x` and a `y`, which takes a struct of the program's own but not a bare `(240, 40)` ([research](../research/WINDOW_SHAPES.md)). `window.square` is to take a point too.

A struct of the program's own with just an `x` and a `y` passes as a point, `window.circle(p.position, 3, red)` ([a struct as a tuple](struct-as-tuple.md)).

## Each shape says its colour and thickness

**The user's choice, Dec 30 2026: a shape is given its colour, and a line its thickness, in the call that draws it,** as `window.square` takes its colour today. Not built yet:

```
window.line(pivot, bob, 3, grey)
window.circle(bob, 12, red)
window.circle(pivot, 4, grey)
```

**Why:** each line says everything about its shape, so it can be moved or deleted and no other shape changes. Weighed: `window.color = grey`, kept until changed, shorter for many shapes alike. But a function that sets the colour to red leaves it red for its caller's next circle, with no error. Shapes that look alike are drawn in a loop or a small function, which says the colour once. raylib, pygame and macroquad give it in the call, Processing and Luxor set it before ([research](../research/WINDOW_SHAPES.md)).

## For now, something playable

**The user's choice, Dec 28 2026:** something to play with first; the window is designed much more carefully with the plots (phase 13), so nothing here binds them. Until then:

- **The window answers when the program reaches `show`,** with no thread of its own: dragged, it holds the program until let go, and a frame of several seconds looks frozen. Left for the plots to settle: a second thread, whose window always answers ([research](../research/GAME_WINDOW.md)).
- **The names are the sketch's,** picked by Claude and easy to change: a colour is a tuple, `(40, 200, 80)`, and each key a method, `pressedLeft()`, true for the frame after the key goes down.

## Still open

- **How it is written:** the names, how a colour itself is written, whether y grows down or up, and keys, asked one at a time with the plots' window. Phase 5's quick shapes and plots ([plotting](plotting.md)) ask first how they are written themselves; they bind phase 13 no more than snake does.
- **Where the window lives:** plots need the same one ([plotting](plotting.md)), so it isn't only for games. Until there is `import` (phase 9) it can only be built in; whether it then moves to the standard library is not decided.
- **A title and a written score** wait for text, phase 8.
