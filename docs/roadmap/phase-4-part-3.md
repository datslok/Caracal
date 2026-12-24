# Phase 4: finished steps, part 3

Moved here from `ROADMAP.md` by `tools/roadmap.py`, each under the steps it belongs to.

**Lists, windows and `last` > Slices, `part := u[1 .. 3]`, a window into a list (intervals.md, memory.md); decided, had no step**

- [x] Decide: `part = [7, 8, 9]` and `u[1 .. 3] = [7, 8, 9]`, a window's elements replaced at once
    - [x] Decided: `u[1 .. 3] = [7, 8, 9]` overwrites, same length, no resizing (intervals.md): `decide-window-writes`
    - [x] Decided: `part = [7, 8, 9]` with `part := mut u[1 .. 3]` writes into `u` (intervals.md): `decide-window-writes-2`
    - [x] Decided: `u[1 .. 3] = 0` fills the window (intervals.md): `decide-window-fill`
    - [x] Decided: `u[0 .. 2] = u[1 .. 3]` may overlap, as if copied first (intervals.md): `plan-window-writes`
- [x] Writing into a window: `u[1 .. 3] = [7, 8, 9]`, `part = [7, 8, 9]`, `u[1 .. 3] = 0`; lengths checked: `window-writes`
    - [x] Tests: each form, a list moved in, overlapping windows, wrong lengths written or while running
    - [x] The checker's two instructions, write and fill; lowering's `memmove` and loop; the length check
- [x] every_use_test: elements read by position, numbers and rows, and a window of rows (the user's fix at 6)
    - [x] The slowest tables split in three by the first place, each under 10 s: `every-use-split`
    - [x] Places `grid[i]`, `grid[0 .. 1]`, `other[1]`, `other[j]`; numbers a type of the table: `every-use-elements`
        - [x] Found by it: `bump(y[1], keptLength(y))`, a `mut` number written after its list was freed
- [x] A read, then a change later on the line, by position as in a call: `outer(grid[0], grow(grid[i]))`: `read-then-change-by-position`
    - [x] Tests: rows read, looked up or written beside a row changed; a window beside an element; each meeting stops
    - [x] Where only positions keep them apart, compared before the inner call instead of refused
    - [x] Found by the random programs: an earlier `a, b = ...` line's targets compared by a later call
- [x] The every-use table changes windows in place, `a[0] += 1.0` (the user's choice A): `every-use-window-writes`
    - [x] The table: a write for each window; `part` beside its list's parts told while running, left out
    - [x] Found by it: a window named before a later call on its line growing its list crashed; refused
    - [x] Found by it: a window given to `mut` said to change size, refusing looks beside it; lifted
    - [x] The tables split in four, each part under 10 s
- [x] The every-use table stays whole as it grows; a fast tier when a part passes 10 s (the user's choice A): `every-use-growth`
- [x] A step held after a refusal no longer starts the hook's 5 s window again: `hook-hold-no-refresh`
    - [x] Tests: held within 5 s of the first hold; the repo's real mark left as it was
    - [x] The hook keeps the first hold's time
- [x] Bug: `f(xs, grow(xs))` through a function value accepted, read freed memory: `function-value-overlap`
    - [x] Tests: a list, window and struct refused, as in a direct call; numbers, copies and rows apart still run
    - [x] The checker asks before an argument of a function value is replaced, as in a direct call
- [x] A window written beside other changes on one line, `u[1 ..], n = [7, 8], 5`; large_values must see it
    - [x] Decided: any number of places may trade on one line, lists in a list and windows (tuples.md)
    - [x] A window beside other changes, no trades: `window-beside-changes`
        - [x] Tests: lists, fills, `mut` windows, picked ones, tuple parts, large structs, freed lists, meetings
        - [x] The checker's changes hold window writes; lowering's large values see them; the every-use table
    - [x] every_use_test: large structs of numbers in a list (the user's fix at 10): `every-use-number-structs`
    - [x] Lists inside a list trade in a circle, `grid[0], grid[1], grid[2] = grid[1], grid[2], grid[0]`
        - [x] Decided: `i == k` found while running stops, where numbers would differ (tuples.md): `decide-trade-meeting`
        - [x] Tests: rows, variables, looks, parameters, structs and fields; two places found to be one
        - [x] The checker finds which place each takes; lowering reads all, then writes all; the stop: `trade-in-circle`
    - [x] A new list given where a trade lands later on the line stops: `grid[k], grid[i], grid[j] = [5], grid[j], grid[i]`
        - [x] Tests: before, between and after the places that trade, rows, fields and structs
        - [x] The two places compared before anything changes, only where they may meet: `new-list-beside-trade`
    - [x] Windows trade, two or N, one loop; timed against the same by hand: `windows-trade`
        - [x] Tests: two, circles, ends while running, rows, other changes beside; overlap, length, one window twice
        - [x] One loop, every check before it; a window's range checked in 64 bits, as 128 made small trades slower
- [x] Changing through a window an `if` picked, `part := if c then mut u[0 .. 1] else mut u[2 .. 3]`: `if-picked-windows`
    - [x] Decided: `=` on a window and a whole list picked is an error, `part[0 ..] =` offered (intervals.md)
    - [x] Elements changed, `part[0] = 99`, a function changing numbers, never grown; each side's list changed
        - [x] Tests: one line and a long `if`, two lists, a loop, a check; a lone window used after `double(w)`
    - [x] `part = [7, 8]` and `part = 0` written in on windows only, refused on a mix
        - [x] Tests: two lists, a long `if`, rows, lengths told or checked, a holder's check; a mix's `[0 ..]`
    - [x] Beside another argument, compared while running; nothing a side lies in resized while used
        - [x] Tests: an element changed or read beside it, a row read beside a window of rows (crashed)
- [x] Windows given to functions: one that grows refused, two windows of a list apart by position
    - [x] Given: `double(u[0 .. 2])`; a grower refused, calls deep too, each line named: `windows-to-functions`
        - [x] Tests: a window changed by a function, handed on, recursive, a filler; refusals' messages
        - [x] The checker: what each body does to a `mut` list's size, settled once all are checked
    - [x] Two windows of a list apart by position: while compiling when the ends are written, else while running: `windows-apart`
        - [x] Tests: apart, overlapping, a window beside its whole list, two `mut` windows, ends left out
        - [x] The checker compares written ends; else a run-time check of where the two windows' elements lie
    - [x] An element beside a window of its list, `f(u[0 .. 2], u[4])`: by position too: `element-beside-window`
        - [x] Tests: apart and inside, written or while running, a named look at the element, looked-at windows
        - [x] The checker compares a written position with the ends; else the run checks where the element lies

**Lists, windows and `last` > Slices, `part := u[1 .. 3]`, a window into a list (intervals.md, memory.md); decided, had no step > Windows given back: `middle(u)[0] = 99`, `-> mut List[i64]`**

- [x] Decided: `u` may be used beside `m := mut middle(u)`, as beside `u[1 .. 3]` (returned-lists.md)
- [x] Windows, no type written: in place, named with `mut`, looped, given on: `windows-given-back`
    - [x] Tests: each form, picked, nested calls, rows, structs' checks, overlaps; only looks told why
    - [x] The checker: a window given back is one into its argument, or over what the call gave
- [x] Bug: `start(fleet, 1)[0] = 99` skips the `check` of the ship it changes: `checks-through-given-windows`
    - [x] Tests: a ship in a fleet, one of two fields, through two functions, a call of itself, a default
    - [x] The function tells its caller which structs with checks lie around the window, as it runs
    - [x] Found by it: `fill(ship.points[0 .. 0], 3)` skipped the check; a window not picked was reached
- [x] Bug: `shrink(mut s: Scene) := s.ball.radius = -1` never checks `s.ball`: `checks-inside-mut`
    - [x] Tests: each way a function reaches a struct inside its parameter; the inner one checked first
    - [x] Each function notes which structs with checks it changes inside; its caller checks those
- [x] A table test: a struct with a `check` changed in every way there is (the user's choice): `every-change-checked`
    - [x] Tests: 16 places, 42 changes, in the script and in a function; the checks print what they see
    - [x] Found by it: in a function, what an `if` picked isn't checked: windows, and the struct around one
- [x] Structs holding lists, `pick(fleet, 1).fuel = 9`, given back by where they lie: `structs-given-back`
    - [x] Tests: a field, its list, whole, named with `mut`, picked, through two calls; checks around it
    - [x] The checker: a struct given back changes as the arguments it may lie in do
- [x] Rows' elements, `row(grid, 1)[0] = 99`: `rows-given-back`
    - [x] Tests: in place, named, looped, picked, through two calls; checks; growing one told
    - [x] Found by it: a struct given back, a default left out, crashed the debug compiler
    - [x] The checker: a whole list given back is a window over all of it, its size not to change yet
- [x] The C++ library's checks in the release build too (the user's choice A at 3): `release-library-checks`
    - [x] Test: an empty value read stops the program, in every build
    - [x] One flag for every build, in CMakeLists.txt; the compiler's front end 4% slower
- [x] Numbers and small structs, `cell(u, 1) = 99`, by where they lie only for a call that changes one: `numbers-given-back`
    - [x] Tests: in place, by a function, named with `mut`, parts, picked, through calls; checks; the list kept
    - [x] The checker: a call that is changed calls a second copy, giving back where its value lies
- [x] Rows that grow or are replaced, `row(grid, 1).append(5)`, no return type written: `rows-that-grow`
    - [x] Tests: in place, by a function, named, picked, through calls; checks; rows apart; a window given on
    - [x] The checker: a call whose row changes size calls the copy giving back where it lies

**Lists, windows and `last` > Slices, `part := u[1 .. 3]`, a window into a list (intervals.md, memory.md); decided, had no step**

- [x] every_use_test: places as targets, `a, b = x, y`, and windows among the places (a fix approved at 3)
    - [x] Every two places changed on one line, `a, b = x, y`: `every-use-targets`
    - [x] Windows among the places: `other[0 .. 1]`, a row's window, a named `mut` one: `every-use-windows`
        - [x] The places added; one case refused wrongly, `outer(grid[0][3 .. 4], grow(grid[1]))`
        - [x] A window read before a change on its line compared by the list it lies in, as in a call

**Lists, windows and `last`**

- [x] `xs := []` then `xs.append(typo)` tells the typo alone, not "never given anything" too: `one-mistake-one-message`
    - [x] Tests: a list or struct still waiting given a mistake, by each line that gives; given nothing, told as before
    - [x] The checker: what is given a mistake while its type waits keeps the cause, and says nothing of its own
    - [x] Its cousins, found by the same tester: `one-message-cousins`
        - [x] Tests: a misspelled call given a waiting list, `aligned` beside one, `a = 5` with no `a`
        - [x] `xs.appendd(1.0)`, `fil(xs)` tell the name alone
        - [x] `aligned` is quiet while nothing says what the list holds; it refused a right program too
        - [x] `a = 5` with no `a` is told once, with the help `a := 5`
    - [x] A line that couldn't be read says nothing untrue of what it may have done: `unread-lines`
        - [x] Tests: a `return`, a list's type and an `if`'s names lost with the line; other mistakes told as before
        - [x] The checker: the line's function, and what the line names, keep the mistake's cause
    - [x] Each line of every example broken in turn gives one message (the user's choice, Dec 20 2026): `broken-lines-test`
        - [x] Tests: the examples' lines; a field that couldn't be read; `[]` where the type written is a mistake
        - [x] The checker: both told once

**Phase 4**

- [x] An example of the phase's features, `examples/planets.car`: structs, lists, `mut`, `keep`, looks, blanks: `planets-example`
- [x] Two physics programs of the user's, `membrane.car` and `interference.car`, in `examples/`: `physics-examples`

**Benchmark: the particle box in Caracal and in C++, both timed, so the speed gap is measured, not guessed**

- [x] Decided: mimalloc, fetched and pinned, may go into the benchmark, never into Caracal: `decide-mimalloc-benchmark`

**This file holds only what is ahead ([ROADMAP_SHAPE.md](../research/ROADMAP_SHAPE.md))**

- [x] A merge is refused while finished steps are left here or "Now" is out of date: `roadmap-merge-check`
    - [x] Tests: steps left, "Now" stale, however the merge is written; what passes
    - [x] The hook, reading the roadmap of the branch merged

**Phase 4**

- [x] This file holds only what is ahead ([ROADMAP_SHAPE.md](../research/ROADMAP_SHAPE.md))
    - [x] "Found, not planned yet": the bugs and gaps no step holds, gone through with the user: `found-not-planned`
- [x] Finished steps' files start at part 1, `phase-5-part-1.md` ([ROADMAP_SHAPE.md](../research/ROADMAP_SHAPE.md)): `phases-from-part-1`

**A plain name for an element means the same, small or big ([READING_THROUGH_NAMES.md](../research/READING_THROUGH_NAMES.md))**

- [x] Research: how other languages treat a name for an element that then changes: `names-keep-their-value`
- [x] Decided: a plain name keeps its value; a big one can't change while named (plain-names.md): `names-keep-their-value`
- [x] `.copy()` on every value: small structs, a `T`, tuples and numbers: `names-keep-their-value`
- [x] Decided: `ships[i]` beside `ships[j]` is checked while running, measured in a particle box: `measure-same-element`
- [x] Decided: a change counts by part, `ships[0].speed` is free while only `first.fuel` is read: `how-deep-a-change`
- [x] Decided: a loop's name, `for ship in ships do`, follows the plain name rules: `names-in-loops`
- [x] Decided: a window's name, `part := u[1 .. 3]`, follows the plain name rules: `names-for-windows`

**Phase 4**

- [x] A hook refuses a second build or other heavy run while one goes (hooks.md): `one-run-at-a-time`

**Every heavy run seen in a progress window, as in GameEngine: `progress-window` ([PROGRESS_WINDOW.md](../research/PROGRESS_WINDOW.md))**

- [x] The starter and its window, with builds showing in it
- [x] Each computer's own limit on compilers at once, a number in a file: four on the laptop
- [x] The other heavy runs tell it how far they are: `tests.exe`, planted bugs, random programs, the messages' update
- [x] The suite in it, a row for each part, in place of its own window and bars

**Phase 4**

- [x] Every heavy run seen in a progress window, as in GameEngine: `progress-window` ([PROGRESS_WINDOW.md](../research/PROGRESS_WINDOW.md))
    - [x] A hook refuses a heavy run outside it
        - [x] Tests: each heavy run outside it, however written; what passes
        - [x] The hook, its reason a line to send as it stands

**A plain name for an element means the same, small or big ([READING_THROUGH_NAMES.md](../research/READING_THROUGH_NAMES.md)) > The error: changing what a plain name still looks at ([PLAIN_NAMES_PLAN.md](../research/PLAIN_NAMES_PLAN.md))**

- [x] Told while compiling: `ships[0]` changed while `first` still reads that part: `plain-name-error`

**A plain name for an element means the same, small or big ([READING_THROUGH_NAMES.md](../research/READING_THROUGH_NAMES.md)) > The error: changing what a plain name still looks at ([PLAIN_NAMES_PLAN.md](../research/PLAIN_NAMES_PLAN.md)) > `ships[i]` beside `ships[j]`, checked while running: `same-element-check`**

- [x] Its tests, seen to fail

**A plain name for an element means the same, small or big ([READING_THROUGH_NAMES.md](../research/READING_THROUGH_NAMES.md)) > The error: changing what a plain name still looks at ([PLAIN_NAMES_PLAN.md](../research/PLAIN_NAMES_PLAN.md))**

- [x] `ships[i]` beside `ships[j]`, checked while running: `same-element-check`
    - [x] The check, before each change, only where the name is read later
    - [x] Timed again in the particle box

**A plain name for an element means the same, small or big ([READING_THROUGH_NAMES.md](../research/READING_THROUGH_NAMES.md)) > The error: changing what a plain name still looks at ([PLAIN_NAMES_PLAN.md](../research/PLAIN_NAMES_PLAN.md)) > The same for a loop's name, `for ship in ships do`: `loop-name-check`**

- [x] Its tests, seen to fail
- [x] The check, each round's position compared

**A plain name for an element means the same, small or big ([READING_THROUGH_NAMES.md](../research/READING_THROUGH_NAMES.md)) > The error: changing what a plain name still looks at ([PLAIN_NAMES_PLAN.md](../research/PLAIN_NAMES_PLAN.md))**

- [x] The same for a loop's name, `for ship in ships do`: `loop-name-check`
- [x] The same for a name an `if` picked, and for what is changed through one: `picked-name-check`
    - [x] Its tests, seen to fail
    - [x] The check, the side that ran asked beside the positions; an error where every side is met
    - [x] Timed
- [x] The same for a name a function gave back, `best := longest(a, b)` (`given-name-check`)

**Phase 4**

- [x] A hook refuses `sleep` in a loop, a wait for a run that tells its own end: `sleep-loop-hook`

**A plain name for an element means the same, small or big ([READING_THROUGH_NAMES.md](../research/READING_THROUGH_NAMES.md)) > The error: changing what a plain name still looks at ([PLAIN_NAMES_PLAN.md](../research/PLAIN_NAMES_PLAN.md)) > The same check for a window, named or changed: a position against its two ends (every_use_test's `isAround`)**

- [x] A window named straight from a list, `window-name-check`; timed in a loop
- [x] Names that come through a window: a window of one, a row of one, a loop over one, one an `if` picked
- [x] A window a function gave back, `part := middle(u)`
    - [x] Tests: each end, through a window, a row, a loop, one of two lists
    - [x] The check, by where the changed element and the window lie, `given-window-check`

**A plain name for an element means the same, small or big ([READING_THROUGH_NAMES.md](../research/READING_THROUGH_NAMES.md)) > The error: changing what a plain name still looks at ([PLAIN_NAMES_PLAN.md](../research/PLAIN_NAMES_PLAN.md))**

- [x] The same check for a window, named or changed: a position against its two ends (every_use_test's `isAround`)
    - [x] What a function gave back, changed through a window: `best := pick(ships, i)`, `ships[0 .. 1][j].fuel = 9`
        - [x] Tests: an element through windows, all of one, a loop over one, every start and end
        - [x] The check: the walk to the changed place goes through windows, `given-changed-through-window`

**Phase 4**

- [x] A plain name for an element means the same, small or big ([READING_THROUGH_NAMES.md](../research/READING_THROUGH_NAMES.md))
    - [x] The error: changing what a plain name still looks at ([PLAIN_NAMES_PLAN.md](../research/PLAIN_NAMES_PLAN.md))
        - [x] The agents' cheat sheet says it (collections.md): `plain-names-cheat-sheet`

**Lists, windows and `last` > Slices, `part := u[1 .. 3]`, a window into a list (intervals.md, memory.md); decided, had no step > Windows given back: `middle(u)[0] = 99`, `-> mut List[i64]` > Written `-> mut List[i64]`, a window's by its own word, on functions and methods, then function types and interfaces**

- [x] Decide: may `row(grid, 1).append(5)` grow a row when the first line only says `-> mut`? Yes: `list-means-list`

**Lists, windows and `last` > Slices, `part := u[1 .. 3]`, a window into a list (intervals.md, memory.md); decided, had no step > Windows given back: `middle(u)[0] = 99`, `-> mut List[i64]` > Written `-> mut List[i64]` and `-> mut slice List[i64]`, on functions and methods, then function types and interfaces**

- [x] Decide: the word for a window given back to change: `slice`, `slice-is-the-word`

**Lists, slices and `last` > Slices, `part := u[1 .. 3]`, a part of a list, not a copy (intervals.md, memory.md) > Slices given back: `middle(u)[0] = 99` > Written `-> mut List[i64]` and `-> mut slice List[i64]`, on functions and methods, then function types and interfaces > The messages and docs say "slice" where they say "window": `say-slice` (given-back-to-change.md)**

- [x] The tests expect it, seen to fail

**Lists, slices and `last` > Slices, `part := u[1 .. 3]`, a part of a list, not a copy (intervals.md, memory.md) > Slices given back: `middle(u)[0] = 99` > Written `-> mut List[i64]` and `-> mut slice List[i64]`, on functions and methods, then function types and interfaces**

- [x] The messages and docs say "slice" where they say "window": `say-slice` (given-back-to-change.md)

**Lists, slices and `last` > Functions as values, the rest of the open questions (FUNCTION_VALUES.md); another function in a variable**

- [x] Decide: a function value or interface given a slice, with no body to read: `slice` in its type, `slices-as-inputs`

**Lists, slices and `last` > Slices, `part := u[1 .. 3]`, a part of a list, not a copy (intervals.md, memory.md) > Slices given back: `middle(u)[0] = 99` > Written `-> mut List[i64]` and `-> mut slice List[i64]` ([WRITTEN_MUT_PLAN.md](../research/WRITTEN_MUT_PLAN.md))**

- [x] Lists and slices given back by functions and methods: their tests (`written-mut-lists`)
- [x] The same, built: the words read, a caller going by the first line, each `return` held to it
- [x] Structs and tuples holding lists, `-> mut Ship`

**Phase 4**

- [x] A hook: `git merge` and `git push` wait while the suite or a build runs (the user's choice, Dec 23 2026)

**Lists, slices and `last` > Slices, `part := u[1 .. 3]`, a part of a list, not a copy (intervals.md, memory.md) > Slices given back: `middle(u)[0] = 99` > Written `-> mut List[i64]` and `-> mut slice List[i64]` ([WRITTEN_MUT_PLAN.md](../research/WRITTEN_MUT_PLAN.md))**

- [x] Numbers, and structs and tuples without lists, `-> mut i64`; blanks, `-> mut T`
    - [x] Tests: numbers, small structs, blanks, and a function calling itself
- [x] An interface's line, `row(mut self, i: i64) -> mut List[i64]`
    - [x] Tests: lists, slices, numbers, structs, `ThisType`, and methods that don't fit
- [x] Function types, `f: mut List[i64] -> mut slice List[i64]`
    - [x] Tests: lists, slices, numbers, structs, blanks, and functions that don't fit
- [x] The random programs write them, in functions, methods, an interface and function types
    - [x] Tests that each is made, written and worked out

**Lists, slices and `last` > Slices, `part := u[1 .. 3]`, a part of a list, not a copy (intervals.md, memory.md)**

- [x] Slices given back: `middle(u)[0] = 99`
    - [x] Written `-> mut List[i64]` and `-> mut slice List[i64]` ([WRITTEN_MUT_PLAN.md](../research/WRITTEN_MUT_PLAN.md))
        - [x] Docs and cheat sheets

**Lists, slices and `last` > Slices, `part := u[1 .. 3]`, a part of a list, not a copy (intervals.md, memory.md) > Two lessons, moved up here from the phase's end (the user agreed, Dec 23 2026); each page shown first**

- [x] Lists, lesson 9: making one, `xs[0]`, `xs[last]`, `append`, a loop; two messages point to it
    - [x] A test that both messages name it: `lists-lesson`

**Lists, slices and `last` > Slices, `part := u[1 .. 3]`, a part of a list, not a copy (intervals.md, memory.md) > Two lessons, moved up here from the phase's end (the user agreed, Dec 23 2026); each page shown first > Names, `.copy()` and `mut`**

- [x] Decided: the ship of Theseus carries it, a ship a row of planks: `names-lesson` ([SHIP_OF_THESEUS.md](../research/SHIP_OF_THESEUS.md))

**Lists, slices and `last` > Slices, `part := u[1 .. 3]`, a part of a list, not a copy (intervals.md, memory.md)**

- [x] Two lessons, moved up here from the phase's end (the user agreed, Dec 23 2026); each page shown first
    - [x] Names, `.copy()` and `mut`
        - [x] Decided: titled "The same ship", shown by `caracal learn copies`
        - [x] A test that two messages name it

**Lists, slices and `last` > Slices, `part := u[1 .. 3]`, a part of a list, not a copy (intervals.md, memory.md) > Written `mut xs: slice List[i64]`, on functions and methods, then function types and interfaces (slices-as-inputs.md)**

- [x] On functions and methods: inside, `xs` is a slice of what was given
- [x] In a function's type, `f: mut slice List[i64] -> nothing`
    - [x] Its tests
    - [x] Built: the first line decides which functions fit, or the body where it says nothing
- [x] In an interface's line
    - [x] Its tests
    - [x] Built: a method's first line decides whether it fits, or its body where it says nothing

**Lists, slices and `last` > Slices, `part := u[1 .. 3]`, a part of a list, not a copy (intervals.md, memory.md)**

- [x] Written `mut xs: slice List[i64]`, on functions and methods, then function types and interfaces (slices-as-inputs.md)
    - [x] A written `mut xs: List[i64]` refuses a slice; tests, examples and cheat sheets say `slice` where they give one
        - [x] Its tests, and the word in the older ones
        - [x] Built: told by the first line, or by where a function with nothing written hands its list
- [x] A lesson on slices, `u[1 .. 3]`: `slices-lesson`
    - [x] A test that two messages name it

**Lists, slices and `last` > Slices, `part := u[1 .. 3]`, a part of a list, not a copy (intervals.md, memory.md) > A name's written type says `look`: `row: look List[i64] = grid[0]`, structs too; researched first (plain-names.md)**

- [x] A type beside `mut`: `row: List[i64] = mut grid[0]`, `n: i64 = mut xs[0]` (`typed-mut-names`)
- [x] A slice's written type says `slice`: `part: slice List[i64] = mut u[1 .. 3]` (`typed-slice-names`)
    - [x] Its tests
    - [x] Built: a whole list named so is a slice over all of it; a plain type on a slice is an error

**Lists, slices and `last` > Slices, `part := u[1 .. 3]`, a part of a list, not a copy (intervals.md, memory.md) > A name's written type says `look`: `row: look List[i64] = grid[0]`, structs too; researched first (plain-names.md) > `look` before the type of a name that only looks; a plain type there an error with a fix (`typed-looks`)**

- [x] Its tests

**Lists, slices and `last` > Slices, `part := u[1 .. 3]`, a part of a list, not a copy (intervals.md, memory.md)**

- [x] A name's written type says `look`: `row: look List[i64] = grid[0]`, structs too; researched first (plain-names.md)
    - [x] `look` before the type of a name that only looks; a plain type there an error with a fix (`typed-looks`)
        - [x] Built: also where a fix writes `mut` or `.copy()` on a line whose type says `look`

**Lists, slices and `last` > Slices, `part := u[1 .. 3]`, a part of a list, not a copy (intervals.md, memory.md) > The random programs write slices**

- [x] Of rows and ships: written into, traded, looped over with `mut`, copied and grown
    - [x] Tests: each way is made
- [x] Of numbers: read, filled, overwritten, overlapping, every way to write the ends
    - [x] Tests: each use is made, and each way to write the ends
- [x] `plant.py` rebuilds `caracal.exe` after its plants, so none stays in it
    - [x] Tests: the build after the plants names each program that may hold one

**Lists, slices and `last`**

- [x] Slices, `part := u[1 .. 3]`, a part of a list, not a copy (intervals.md, memory.md)
    - [x] The random programs write slices
        - [x] Named, picked by an `if`, and given to functions, two of one list in a call
            - [x] Their tests, not built yet

**Lists, slices and `last` > Lists compared, `xs == ys`, searched, `x in xs`, and sorted; had no step**

- [x] Decided: `xs == ys` is one true or false for the whole list (comparisons.md)
- [x] Decided: `each xs > 0` tests each element, and where it needs brackets (comparisons.md)
- [x] `each` a keyword; the function so named is `callOnAll` in lesson 12 and the docs (names.md)

**Lists, slices and `last` > Lists compared, `xs == ys`, searched, `x in xs`, and sorted; had no step > `xs == ys` and `!=` built, for slices and lists inside structs and tuples too (comparisons.md)**

- [x] A bug first: `(x, 1) == (0.1, 1)` false with `x: f32 = 0.1`; a written part is compared as alone
    - [x] Its tests
- [x] Lists and slices of numbers and bools, written ones and `[]` too, with the errors; `list-equality` (COMPARING_LISTS.md)
- [x] Lists of lists, tuples and structs, an `==` by hand too; lists inside those; interfaces and `[T]`; `list-equality-inside`
- [x] Operators by hand in the every-use tables, `a == change(b)`; `every-use-operators` (every-use.md)
- [x] Fix: `s += t` after `r := s`, and `s += eat(s)`, add to an emptied `s`; `plus-equal-kept`
    - [x] `-=` by hand in the every-use tables, as `+=` (every-use.md)
- [x] Lists of one number type compared a block at a time, `list-equality-blocks` (COMPARING_LISTS.md)
- [x] The random programs compare lists, and structs and tuples holding them (`random-list-equality`)

**Lists, slices and `last` > Lists compared, `xs == ys`, searched, `x in xs`, and sorted; had no step**

- [x] `xs == ys` and `!=` built, for slices and lists inside structs and tuples too (comparisons.md)
    - [x] The lesson, cheat sheet and README
- [x] Decide first: whether `b.values()` reaches tuples in a list inside the tuple (tuples.md)

**Lists, slices and `last` > Lists compared, `xs == ys`, searched, `x in xs`, and sorted; had no step > `b.values()` built on tuples (`tuple-values`, tuples.md)**

- [x] Its tests

**Lists, slices and `last` > Lists compared, `xs == ys`, searched, `x in xs`, and sorted; had no step**

- [x] `b.values()` built on tuples (`tuple-values`, tuples.md)
    - [x] The method, and its docs

**Lists, slices and `last` > Lists compared, `xs == ys`, searched, `x in xs`, and sorted; had no step > The error for `p == b` with other part names tells of `b.values()`; `values-help` (tuples.md)**

- [x] Its tests

**Lists, slices and `last` > Lists compared, `xs == ys`, searched, `x in xs`, and sorted; had no step**

- [x] The error for `p == b` with other part names tells of `b.values()`; `values-help` (tuples.md)
- [x] Decided: `<` between two empty lists stops the program (comparisons.md)

**Lists, slices and `last` > Lists compared, `xs == ys`, searched, `x in xs`, and sorted; had no step > `<`, `<=`, `>` and `>=` built on tuples and lists, every part; different lengths and empty lists stop (comparisons.md) > Tuples, chains among them; `tuple-order` (COMPARING_LISTS.md)**

- [x] Its tests
