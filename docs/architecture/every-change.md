# Every change to a struct with a check

Covers: `tests/every_change_test.cpp`, `tests/every_change_table.h`, `tests/case_text.h`

A part of [testing](testing.md), beside [every two uses on one line](every-use.md).

`tests/every_change_test.cpp` changes a struct with a `check` in every way there is, wherever it lies (the user's choice, Dec 20 2026, after four ways were found to skip the check): after each change, the struct's own check and that of the struct around it must have seen it as it is now ([the rules](../design/checks.md)).

- **24 places:** a variable's field, inside another struct, an element by a written or a run-time position, a struct in a list, a row's element, a tuple's part, given back by a function (two calls deep, one of two, inside a box), and named: looks, looks picked by an `if`, loops.
- **68 changes:** a number, a list, its elements and its windows, each written out, named, through functions, methods, a function calling itself, and windows, whole lists and numbers given back, `-> mut` written or not.
- **By the script and by a function** given the whole by another, as a function leaves what its parameter holds to its caller.
- **The checks print what they see and always hold,** as one that fails ends its program: one program tries hundreds of changes, each between two marks. The last thing a check saw must be what the change left; a change that left nothing new is a mistake in the table.
- **A new way to change or to reach a struct joins it in its own step:** a line in `changes` (`tests/every_change_table.h`, shared with the plain names' test, [looks](looks.md)) or `places`; one that exchanges goes in `exchanges`, left out of loops. A change naming the struct twice is left out where a call gives it, as that line is refused.
- **What it doesn't cover:** which check runs first, that a failed one stops at the right line, and checks run too often; those have tests of their own (`tests/struct_check_test.cpp`).
- **Cost:** places × changes × 2, eight tests, by how the struct is reached (`Reached`), as fewer took over 10 s in a debug build.
