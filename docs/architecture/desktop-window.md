# The window on the screen

Covers: `src/runtime/desktop_window.cpp`, `src/runtime/picture.cpp`, `src/runtime/window.car`, `src/pipeline/joined_files.cpp`, `src/check/desktop_window.cpp`, `src/lower/desktop_window.cpp`, `src/program/window_functions.h`, `tests/desktop_window_test.cpp`, `tools/photo.py`, `tools/test_photo.py`

How a program gets `Window(480, 480)` ([what was decided](../design/window.md), [research](../research/GAME_WINDOW.md)). The compiler also calls slices windows ([windows.md](windows.md)); this one is called the desktop window throughout.

## Three layers

- **`window.car`, in Caracal:** the struct `Window` with all its methods. In a file of its own, to move to a library once there is `import` (phase 9).
- **Seventeen functions of the runtime,** which `window.car` and [`animate.car`](animate.md) call by name: `caracalWindowOpen`, `IsOpen`, `Fill`, `Stroke`, `Clip`, `AddToCurve`, `DrawCurve`, `HasCurves`, `ClearCurves`, `AddToTrail`, `DrawTrail`, `StartGrid`, `AddToGrid`, `DrawGrid`, `Pressed`, `Show` and `Close`. The table in `window_functions.h` gives each one's types, and the checker and lowering both read it, as one instruction, `windowFunction`.
- **The runtime's C++** (`desktop_window.cpp`): the pictures, the keys, the beat, and the calls to Windows, which the program passes in as `DesktopCalls`, so they are all listed by `windows_calls.cpp`.

## Joining `window.car`

- **When:** the program names `Window` anywhere and no line of it defines one. A program with a `Window` of its own, a struct or a variable, keeps it. So does one with a function, but there `window.car` is joined all the same, unseen: `Window(panes: i64) := …` starts as a call does.
- **How:** its tokens are added after the program's before parsing, so one tree holds both. Its lines keep positions of their own, so a message or a call stack names `window.car`, and by them each name is kept with its file ([checker.md](checker.md), "Names"): neither file sees the other's but for `Window`.
- **Cost:** a program without the name pays one lookup. The names `window.car` calls are found only where written, and are never suggested in a message.

## A frame

- **Two pictures,** 32 bits a dot: the one being drawn and the last finished one, which Windows is given whenever it asks for the window again. `show` swaps them and makes the new one black.
- **Places:** `window.car` adds the program's origin and turns `y` over, as the runtime counts its rows from the top. It hands over a square's four edges, not its size: `corner.x + side` is added first, as a program does for the next square, so two side by side share an edge to the last digit.
- **Units:** the program's are those of a 100% screen. An edge is multiplied by the screen's scale and then rounded, so squares sharing one meet with no gap. Moved to another screen, the window gets new pictures at that scale, black until the next frame.
- **The clip** (`caracalWindowClip`, only `animate.car`'s so far): what is drawn after it stays within a box, until the frame is shown. Its edges are kept in the program's units and fall on dots as a square's do, so two clips sharing an edge share no dot. A shape is cut before its dots are worked out, so what lies outside costs nothing.
- **The beat:** each frame is due one step after the last was due, not after it came, so lateness doesn't add up. A frame late by a whole step starts the beat anew, as catching up would run a game too fast. The wait is on an exact timer (Windows 10 version 1803), else in whole milliseconds, and wakes for messages.
- **Keys:** a press is kept from the moment its message is read, in one `show`, to the next `show`. A held key repeats in Windows, and only its first message counts.
- **Closed,** by its button or Alt+F4: the pictures are freed, `isOpen` is false, and drawing on goes nowhere.

## Lines and circles

`drawStroke` (`picture.cpp`) draws both: every place within a radius of the line between two points, a circle being a line of no length. `window.car` hands it half the thickness.

- **A dot's cover** comes from its middle's distance to the line between the points: the radius plus half a dot, less that distance, from 0 to 1. Never more than the thickness, so a line thinner than a dot fades and doesn't break up. The colour is mixed with what is under it by that much.
- **Only the dots it touches:** for each row, the shape's outline, two circles and two sides, tells where it starts and ends (`spanAt`), so a long slanted line never pays for the empty box around it. The dots well inside, found the same way half a dot in from the edge, are filled without a distance.
- **Not on whole dots, unlike a square:** a line 1 thick between two rows of dots is shared by both at half strength. So something moving slowly glides.

## Curves kept

For [the live plot](../design/live-plot.md), whose lines are too long to draw anew each frame ([measured](../research/LONG_LIVE_PLOT.md)); [`animate.car`](animate.md#the-live-plot) calls it.

- **A window has any number of curves,** counted from 0, each a `Cover`: for each dot, how much of it the curve covers, 0 to 255. `caracalWindowAddToCurve` adds a stroke to one, `DrawCurve` mixes a colour into the frame by its cover, `ClearCurves` forgets them all. The one drawn last lies above.
- **A stroke has a strength,** 0 to 1, that its cover is multiplied by, so an old part of the curve fades and never hides a newer one it crosses.
- **The most any stroke covered of a dot is kept,** not all of them mixed. Mixed again and again, as by a pendulum going round the same loop, a smooth edge would turn hard.
- **Drawn as any stroke is:** `coverStroke` and `drawStroke` share the walk over a stroke's dots (`eachDotOf`), so one stroke looks the same either way, to a step or two of 255.
- **Lost when the window moves to a screen of another scale,** as its dots are others. `caracalWindowHasCurves` says so, and every curve has to be added again.
- **Cost:** adding grows with the stroke's dots, drawing with the clip's, however long the curve is. The memory, a byte a dot, is taken at each curve's first stroke, so give two lines of one colour the same curve.

## Trails

A second `Cover`, for [an animation's trails](animate.md#trails), so they never disturb the curve kept beside them. `caracalWindowAddToTrail` adds a stroke; `DrawTrail` mixes a colour into the frame by the cover, then forgets it, so the next trail may have another colour.

- **Only the box its strokes lie in is drawn and cleared** (`trailsBox`), so many small trails in a large window cost what they fill.
- **Lost with a new scale,** as the curve is, but nothing has to ask: it is empty after every draw.

## A grid of numbers

For [an animation's surfaces](animate.md#surfaces). `caracalWindowStartGrid` begins one, `AddToGrid` adds its numbers row by row from the bottom, `DrawGrid` colours a box by them. In the code it is a grid, as Windows calls what it paints on a surface.

- **Every dot of the box is coloured** (`drawGrid`, `picture.cpp`) by the number where its middle lies, blended from the four points around it, or the nearest one's. The box is rounded to dots as a square is, the points are not, so nothing shifts.
- **What is the same for many dots is worked out once:** how far a dot is from the next, counted in points, for the whole grid; the two rows blended, for each pair of columns. A colour's three parts are mixed in one multiplication (`spread`), not by `mixed`, which is for a shape's few edge dots.
- **The numbers' memory is kept** from picture to picture, and grows when a larger grid comes. A grid short of numbers isn't drawn.

## Limits

- 16 windows a program, counting those the user closed, but not `animate`'s, which gives its place back; 16384 units a side. `Window`'s own checks say so.
- Windows 10 version 1703 at least, for `SetProcessDpiAwarenessContext`: on an older one a program with a window doesn't start.
- Windows makes no window narrower than its title bar needs, about 130 units; the rest of the inside is then black.
- A slanted line with an end 10^16 dots away is drawn up to 2 dots beside its place, as an `f64` has no digits left for it; at 10^15, a tenth of a dot.
- The window answers only during `show` ([why](../design/window.md)).

## Photographed unseen

`python -I tools/photo.py <program.car> <seconds> [seconds ...]` writes what a program's window shows at those moments to `build/photos/`, with nothing seen on the screen: Claude's windows popped up over the user's game (their ask, Jan 1 2027).

- **Made hidden, then shown outside:** Windows gives only black for a hidden window. So the tool builds with `showWindows` off, moves the window to -30,000 by -30,000 and shows it there, as a tool's window, which has no button in the taskbar, and as one never active, so it takes no keys.
- **Only its own program's window,** found by its process, never the user's copy.
- **The program is always stopped,** after the last picture, on any error, and by a timer if it hangs.
- **The seconds are real ones,** from the program's start, so a slow moment gives an earlier picture.
- **Weighed:** saving the picture from inside the program, as GameEngine's `screenshot` command does, exact to the frame, but the runtime would then need a way to write files for this alone.

## Tests

- **Nothing is shown:** the setting `showWindows`, off in the tests, leaves a window made and drawn in but hidden, and `windowFrames` closes it after so many frames. `everyExampleRunsCleanly` (`tests/lessons_test.cpp`) runs the games in `examples/` with both. The runtime's tests read its picture in memory and post keys to it. Lines and circles are held dot by dot to the distance rule worked out plainly, on 3,000 drawn at random. Where `window.car` puts a shape is tested by making its text the program's own struct, over functions that print what they are told.
- **Not tested:** what Windows puts on the glass, two screens of different scales, and the beat's exactness, as tests use no real time.
