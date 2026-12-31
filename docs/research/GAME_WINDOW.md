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
- **The window and its keys:** `RegisterClassW`, `CreateWindowExW` and `PeekMessageW`, from `user32.dll`, and the time by `QueryPerformanceCounter`: all called in the trial below.
- **A held key repeats:** Windows sends its message again and again; bit 30 tells a first press from a repeat ([Microsoft](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-keydown)).
- **A quick press can be missed:** a key pressed and let go between two looks is gone, if the program only asks whether it is down now ([GLFW](https://www.glfw.org/docs/latest/input_guide.html)). So presses are gathered from the messages until the program has seen them.

## Tried on the laptop

Dec 28 2026, `build/kept/snake/window_trial.cpp` and `window_cost.py` (laptop only), no window shown. The trial is C++ to see how Windows behaves; none of it goes into Caracal.

| Asked | Found |
|---|---|
| A 10 ms wait by `Sleep` | 15.4 ms in the middle, 16.5 at worst of 100 |
| The same by the high resolution timer | 10.2 ms in the middle, 11.7 at worst |
| Making a window, never shown | 6.6 ms |
| A program doing nothing, no C library | 2,048 bytes, 12.0 ms from start to end |
| The same with a window made and drawn in, never shown | 3,072 bytes, 23.5 ms |

- **What a window costs** is mostly the 11 ms more to start. A program without one need carry nothing: a Windows call is listed as an import only when lowering uses it (`src/lower/windows_calls.cpp`).
- **The waits came late,** so each frame should wait for a moment on a fixed beat, not for a length of time; the lateness then doesn't add up.

## Scaled screens

- **Said nothing, Windows stretches the window:** a program that doesn't say it scales itself draws as for a 100% screen, and at 150% its picture is enlarged and blurry ([Microsoft](https://learn.microsoft.com/en-us/windows/win32/hidpi/high-dpi-desktop-application-development-on-windows)).
- **Saying so:** `SetProcessDpiAwarenessContext`, before anything else to do with windows, from Windows 10 version 1703. Microsoft recommends a manifest, a text inside the `.exe`, over the call ([Microsoft](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setprocessdpiawarenesscontext)). The call worked in the trial.
- **From then on the program resizes itself** when moved to a screen of another scale: `WM_DPICHANGED` suggests the new rectangle (the first page above).
- **The plan:** Caracal says so and scales by itself. The program's `Window(480, 480)` and its squares are in units of a 100% screen, drawn in the screen's own dots, so a square is sharp at 150% too. The laptop's screen is at 100%, so other scales are not tried yet.

## A test with no window popping up

- **SDL** has a dummy driver and an offscreen one, for programs run where no screen is ([its forum](https://discourse.libsdl.org/t/possible-to-run-sdl2-headless/25665)).
- **A hidden window works as one, except for reading it back** (the trial): it is made, takes a posted left key, and draws into a picture in memory when sent `WM_PRINTCLIENT`. Reading the window itself gives nothing, and `PrintWindow` said it had worked but gave black.
- **The plan:** the squares go into our own pixels in memory, so what is drawn is tested there, with no window at all. Windows' part (made, a key read, pixels copied, closed) is tested on a hidden window.

## While the program is busy

Windows talks to a window only when its program asks for messages, in `window.show()`. Two things follow:

- **A slow frame:** after several seconds without asking, Windows calls the window not responding and puts a ghost in its place ([Microsoft](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-peekmessagew)).
- **Dragging the window stops the program:** Windows runs a loop of its own until the window is let go ([Microsoft](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-entersizemove)). For games the known ways round it are a timer that goes on drawing, or a thread of its own, called the smoothest ([one developer's report](https://gamedev.net/forums/topic/287698/)).

**To decide before the window is built:** the window on the program's own thread, simplest, where both happen; or on a second thread of Caracal's own, where the window always answers and the simulation goes on, for a lock around the pixels and keys, and a thread before phase 8. Neither was tried.

## Simulations drawn with snake's window

Tried Dec 29 2026 (laptop) for the basic plots, phase 5, with the window hidden, 120 frames asked for at 60 a second. Each took 2.3 to 2.4 s in all, its compiling counted, so all three kept about that pace:

- the ideal gas, 1,000 particles as squares;
- the drum, 129 by 129 points, a coloured square each;
- a pendulum's angle against time, up to 121 points, by a plot of 14 lines written in Caracal: dots, no axes.

**How others do it,** from search results, the pages not read in full:

- **VPython**, for physics teaching: a curve is made once, then given a point a step, `a.plot(x, sin(x))` in a loop beside `rate(30)`; its graph opens by itself ([docs](https://glowscript.org/docs/VPythonDocs/graph.html)).
- **Round numbers on an axis:** Heckbert's method, steps of 1, 2 or 5 times a power of ten ([1990](https://www.ri.cmu.edu/publications/nice-numbers-for-graph-labels)). With few numbers its axis can reach far past the data ([Talbot and others, 2010](https://www.tableau.com/sites/default/files/2023-01/infovis2010-talbot-tickmarks.pdf)).
- **Large and small numbers on an axis** (Dec 31 2026, all *(summary)*): matplotlib turns to powers outside its `axes.formatter.limits`, -5 to 6 ([docs](https://matplotlib.org/3.6.3/api/_as_gen/matplotlib.pyplot.ticklabel_format.html)), and writes the power once, at the axis's end *(from memory)*. Makie's users meet powers in each number, `1.0x10^4` ([its Zulip](https://juliacommunity.github.io/zulip-archive/stream/274208-helpdesk-.28published.29/topic/.E2.9C.94.20Makie.2Ejl.20axis.20ticks.20scientific.20notation.html)), and one asked for the power once ([forum](https://discourse.julialang.org/t/only-show-significand-as-tick-label/98308.md)). Not found: gnuplot's way.
- **Digits as lines:** the Hershey fonts, made for plotters, are lists of joined points, "Simplex" with one line a stroke ([Wikipedia](https://en.wikipedia.org/wiki/Hershey_fonts) *(summary)*). Ours are drawn anew, not taken from them.
- **Smooth lines:** Wu's method shades the two dots nearest the line, for lines one dot wide; thicker ones need more ([Wikipedia](https://en.wikipedia.org/wiki/Xiaolin_Wu%27s_line_algorithm)).

## A console only when something is printed

What the user decided on Dec 30 2026 ([window.md](../design/window.md)); read the same day, nothing tried yet. Programs are linked for the console today (`src/codegen/link.cpp`), so Windows opens one at a double click.

- **Windows 11 24H2 (build 26100) and later:** a console program whose manifest sets `consoleAllocationPolicy` to `detached` tells Windows "to skip allocating a console", yet a shell still waits for it to end ([console allocation policy](https://learn.microsoft.com/en-us/windows/console/console-allocation-policy)). In a shell it seems to use the console there; the page only implies it.
- **Opening one later:** `AllocConsole` makes a console and sets the three standard streams to it, and fails if the program has one ([AllocConsole](https://learn.microsoft.com/en-us/windows/console/allocconsole)). `AllocConsoleWithOptions`, also from 24H2, doesn't fail then ([its page](https://learn.microsoft.com/en-us/windows/console/allocconsolewithoptions)).
- **Older Windows:** programs should act as they always have, by their kind ([the design's discussion](https://github.com/microsoft/terminal/pull/7337/checks), a search result's summary), so a console opens at the start.
- **Not linked as a graphical program instead:** a shell doesn't wait for one, nor does it get the shell's console (the policy page), so `print` from a terminal would show nothing.
- **To try first:** a small program with the manifest, by a double click and in a terminal, printing and not.
