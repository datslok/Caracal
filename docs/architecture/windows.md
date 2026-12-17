# Windows into a list

Covers: `src/check/windows.cpp`, `tests/window_test.cpp`

How `u[1 .. 3]` is read ([the rules](../design/intervals.md), [memory](../design/memory.md)). Changing through a window, giving one to a function and getting one back are on `ROADMAP.md`.

- **Parsed** as any index: `u[1 .. 3]` holds an interval. An end left out is a leaf on the `..` (`noStart`, `noEnd`, [parser.md](parser.md)), taken only beside `..`, `..<` with no start and `<..` with no end; `u[2 ..<]` and `u[<.. 3]` are `window-open-end`.
- **Checked** in `index`: `[ ]` holding an interval is a window (`isWindowEnds`), its ends of any whole type. `noStart` is a written 0, `noEnd` is `last`. A range there (`by`) and a change through one are `not-built-yet`.
- **A look at its list,** as a call's result is one at an argument ([returned-lists.md](returned-lists.md)): `window` emits a `listWindow`, then `lookAtGiven` with the list as the one place it may be (`GivenLook::isWindow`, for its messages). So the list can't change size, be replaced or moved while the window is used, told as `looked-into`, and a list with no name, `made()[1 ..]`, is kept until the window's last use (`keepForResult`, and `listWindow` in `lyingIn`, [last-uses.md](last-uses.md)).
- **Lowered** (`BodyLowerer::listWindow`): the interval's ends, widened with their own sign to 128 bits so no end of any whole type wraps, give the first position and one past the last, each open end moving it by one. Two unsigned comparisons with the length stop the program unless 0 ≤ start ≤ length and 0 ≤ one past the last ≤ length: an empty window may start one past the end, or end at -1. `caracal.windowOutOfRange` writes "slice 7 .. 6 is out of range for a list of length 5", the ends as written and the form picked while running (`Runtime::intervalForm`, shared with the clamp's message).
- **The window** is the list's three numbers with the pointer moved to its first element, the count, and no room, so freeing it does nothing, as for a look given back. Its cost never grows with the window.
