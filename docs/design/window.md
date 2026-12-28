# A window to draw in

Part of [Caracal's design](../DESIGN.md). Every decision here is the user's, made on Dec 28 2026. Nothing here is built yet; the plan is on `ROADMAP.md`, the first program for it a game of snake (the user's ask).

## The program has the loop

**Rule (the user's): a program that draws writes its own loop; Caracal gives it the window, not the loop.** The names below are a sketch, not decided:

```
window := Window(480, 480)
while window.isOpen() do
    if window.pressed(left) then game.turn(-1, 0)
    game.move()
    for part in game.snake do
        window.square(part.x * 40, part.y * 40, 38, green)
    window.show(framesPerSecond = 10)
```

**Why:** everything that happens stands in the program, read from top to bottom, and a simulation that draws as it goes looks the same as a game. Weighed: `play(game)`, where Caracal runs the loop and calls the program's `update` and `draw`, as LÖVE and Pygame Zero do ([research](../research/GAME_WINDOW.md)): no loop to write, but what runs when is hidden. It can be written on top of the window, in Caracal.

**Rule (the user's): no feature made only for games is built into Caracal;** if there is to be one, it goes in a library for games.

## Still open

- **How it is written:** the names, colours and keys, asked one at a time before each is built.
- **Whether the window has a thread of its own,** so it answers while the program is busy; before it is built ([research](../research/GAME_WINDOW.md)).
- **Where the window lives:** plots need the same one ([plotting](plotting.md)), so it isn't only for games. Until there is `import` (phase 8) it can only be built in; whether it then moves to the standard library is not decided.
- **A title and a written score** wait for text, phase 7.
