# A window, keys and squares, for a first game

Research for the snake step (ROADMAP.md), Dec 28 2026. What was decided: [window.md](../design/window.md). Searched, the pages below not all read in full.

## Who has the loop

- **The program:** raylib's first example opens a window, then `while (!WindowShouldClose())` draws a frame between `BeginDrawing()` and its end, with `SetTargetFPS(60)` before ([example](https://hackage.haskell.org/package/h-raylib-5.5.3.1/src/raylib/examples/core/core_basic_window.c)).
- **The tool:** LÖVE's `love.run` holds the loop and calls the program's `love.update` and `love.draw` ([wiki](https://www.love2d.org/wiki/love.run)). Pygame Zero handles input, then calls `update()`, about 60 times a second, and `draw()` when the window needs it ([hooks](https://pygame-zero.readthedocs.io/en/latest/hooks.html)).
- **The second can be made from the first:** tried in today's Caracal with a stand-in window that prints its squares, an interface with `update` and `draw` and a `play` of seven lines gave the same squares as the plain loop (`build/kept/snake/shapes.car`, laptop only).

## What snake needs

- **Its rules run today** (`build/kept/snake/snake_logic.car`, laptop only): a list of cells, `append` for the head and `remove(0)` for the tail, food placed by the decimals of i√2 and i√3, as there are no random numbers yet. Steering itself on a 12 by 12 board, it ate 16 times in 167 steps.
- **Missing:** a window, whether a key was pressed, squares filled with a colour, and a steady time between frames.

## Asked of Windows directly

As decided on Dec 14 2026 ([plotting.md](../design/plotting.md)), with no library:

- **Pixels:** our own code fills them in memory and `StretchDIBits` copies them to the window, stretched if its size differs. A negative height puts the first row at the top ([Microsoft](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-stretchdibits)).
- **Waiting between frames:** a timer made with `CREATE_WAITABLE_TIMER_HIGH_RESOLUTION`, for waits where a few milliseconds matter, from Windows 10 version 1803 ([Microsoft](https://learn.microsoft.com/windows/win32/api/synchapi/nf-synchapi-createwaitabletimerexw)). Where making one fails, an ordinary timer ([Python's bug 45429](https://bugs.python.org/msg403703)).
- **The window and its keys:** `RegisterClassExW`, `CreateWindowExW` and `PeekMessageW`, from `user32.dll` *(from memory)*; the time by `QueryPerformanceCounter` *(from memory)*. Not looked up yet.

## Not looked at yet

- Screens scaled to 125% or 150%, where Windows may stretch the window by itself.
- How a test sees that a square was drawn, without a window popping up over the user's work.
- What a window costs a program's size, and that one without a window carries none of it.
