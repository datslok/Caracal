# Lists

Part of [Caracal's design](../DESIGN.md). A list, `[1.0, 2.0, 3.0]` of type `List[f64]`, is also the maths array ([arrays](arrays.md)); who owns it, windows and looks are in [memory](memory.md). Research: [LISTS.md](../research/LISTS.md).

- **Rule (the user's, Dec 11 2026): an empty `[]` takes its type from later use.** `results := []` waits; the first use that says what it holds settles it, here `List[f64]`:

  ```
  results := []
  for t in times:
      results.append(height(t))    # settles results as List[f64]
  ```

  **A written number waits (the user's choice, Dec 12 2026),** as inside `[0, 0.5]`: `heights.append(0)` leaves it open, and the first typed value or decimal settles it, `heights.append(h)` with `h` an `f64` making it a `List[f64]`; if nothing does, it is a `List[i64]`. A typed `n`, an `i64`, settles it at once, as a variable does. **Why:** the list literal's rule, "a written number takes the type it meets", spread over lines, so the common start at 0 keeps working. Weighed: settling at once, as `x := 0` does (Rust's way *(from memory)*), one rule with variables but that line an error.

  **Written rows and tuples wait too (the user's choice, Dec 13 2026; not built yet):** after `grid.append([0, 0])`, a `grid.append([1.5, 2])` makes it a `List[List[f64]]`; the same for `points.append((0, 0))`. **Why:** one rule everywhere. Against it: the type may show only further down.

  A later use that disagrees is an error naming both lines. A `[]` nothing ever settles is an error: "`results` is never given anything, so its type is unknown". Where the type is known already, `results: List[f64] = []`, `f([])` or `return []`, it is taken from there.

  **A read settles it too (the user's choice, Dec 12 2026):** reading an element, `y := heights[0]` after only `heights.append(0)`, makes `heights` a `List[i64]` there, so `y` is an `i64` on its own line, and a later `heights.append(2.5)` is "`heights` became a `List[i64]` on line 3, but this is a decimal". **Why:** the first thing that settles a type wins, as `apply(x => x / 2, 3)`'s `3` settles `T` and `fact`'s `return 1` its type, never a second guess; only the empty list waits, having nothing to go on. Weighed: the read waiting too, `y` then decided by a later line, more programs working but types spreading open from variable to variable.

  **A list of written whole numbers waits too (the user's choice, Dec 12 2026):** `v := [0, 0]` then `v.append(2.5)` makes `v` a `List[f64]`, as the same list built by `append(0)` twice would; if nothing settles it, it is a `List[i64]`. **Why:** the two spellings of one list behave alike, and Python's `v := [0, 0]` keeps working; a written number takes the type it meets, over lines as inside `[0, 0.5]`. Weighed: a `List[i64]` at once, as `count := 3` is an `i64`, its type readable on its own line but `[0.0, 0.0]` needed.

  **Why:** starting empty and appending in a loop is how many simulation scripts begin, and Python's line works unchanged. Caracal already settles things from where they're used: `const g := 9.81` takes the type it meets, a function's `T` its later arguments. Weighed: Swift's rule, the type known on `[]`'s own line, which keeps each type readable there but makes this common line write a type ([research](../research/LISTS.md), section 5).
- **Rule (the user's, Dec 11 2026): a list variable holds three numbers, where its elements are, how many, and room for how many** (24 bytes, as Rust, Zig, Mojo and C++). The elements live in one block elsewhere. A window `xs[1 .. 3]` is the first two.

  **Why:** `xs[i]` and `len(xs)` read the variable itself, kept in a register in a loop, never memory first; a window and a list look alike to code reading them. Weighed: Swift's one pointer to a block starting with the counts, 8 bytes, keeping a struct of several lists small, but every length and index check reading memory first, an empty list needing a shared block, and a window its own form ([research](../research/LISTS.md), section 1).
- **Rule (the user's, Dec 11 2026): a full list doubles its room** (×2, as Rust, Swift, Mojo, GCC's and Clang's C++, Odin). `reserve` gives a list its room in advance when the final size is known. **Its first room is one cache line's worth** (the user's choice, Dec 11 2026; Zig's), 64 bytes, at least one element: 8 `f64`s, 64 `u8`s, one 2 KB struct; the 64 is one named tuning value. **Why:** small elements skip early regrowths almost for free and big ones never get room for 8; memory is fetched 64 bytes at a time. Weighed: a fixed count (Odin 8, Nim 4), simpler to state.

  **Why:** the fewest copies, about 17 regrowths over a million appends against ×1.5's 29, and the simplest code. Its waste, up to half the room, is for big lists mostly pages never written, which Windows and Linux don't back with memory until touched *(from memory)*. Weighed: ×1.5 (Microsoft's C++, Zig, folly, Nim for big lists), about 25% unused against 36–48%, and freed blocks reusable after a few growths ([research](../research/LISTS.md), section 2).
- **Rule (the user's, Dec 12 2026): every non-empty list gets a block;** none keeps its elements inside the variable. A separate `SmallList[T, 8]`, its first 8 inside, comes only if the benchmark shows tiny lists costing time. **Why:** `List` keeps one quick step per index, with no "here or elsewhere?" check that could stop a loop vectorising; Rust, Swift and C++'s `std::vector` refuse it too, and Mojo's attempt was closed. A block costs about 10–50 ns made and freed *(from memory)*, which only adds up for lists made afresh by the million, and reused lists (`clear()` keeps the room) avoid it. C++ projects built their own short-list types (LLVM, Boost, Abseil, folly) and `std::string` keeps short text inside *(from memory)*: a thought for text ([research](../research/LISTS.md), section 1).
- **Rule (the user's, Dec 12 2026): `List[bool]` keeps one byte a value,** so `c := mut alive[5]` works as on any list. A packed `Bits` type, 8 to a byte, comes only if a program needs it. **Why:** packing saves 8× memory and lets whole-list work (counting, `a and b`) take 64 at once, paying only for huge lists worked on whole; a single element then is part of a byte, slower to reach and impossible to name with `mut`. Packing `List[bool]` itself is left out: C++'s `vector<bool>`, whose elements aren't real bools, is widely regretted (Julia keeps `BitVector` apart; [research](../research/LISTS.md), section 10).
- **`xs.reserve(n)` asks for room for `n` in all (the user's choice, Dec 12 2026):** a list holding 200, `xs.reserve(1000)`, has room for 800 more; asking for less than its room does nothing. **Why:** it reads as "room for 1000", as in C++, Swift, Mojo, Odin, Julia and Zig's `ensureTotalCapacity`, and before filling an empty list, the common case, a total and a count of more agree. Weighed: Rust's count of more, `xs.reserve(300)` for a batch of 300, but the same line then meaning more on a fuller list ([research](../research/LIST_ROOM.md)).

  **The room is the one asked for (the user's choice, Dec 12 2026),** up to the heap's block, a quarter step: a list with room for 600, `xs.reserve(1000)`, gets about 1000, not a doubled 1200. **Why:** `reserve` says the final size, so it is taken at its word, and a 1.6 GB list reserved to 1.7 GB takes 1.7, not 3.2; Mojo, Odin and Zig's `Precise` calls do so. Its one slow use, `xs.reserve(len(xs) + 1)` before each `append`, copies the list each time, and leaving that line out makes it fast. Weighed: at least doubling when it grows (Rust's `reserve`, Zig's), that loop as cheap as `append` but up to twice the room asked for, and Rust then needing `reserve_exact` too.
- **Rule (the user's, Dec 12 2026): a list never gives back room on its own;** `xs.shrinkToFit()` does when asked. `hits.clear()` keeps the room, so a list emptied and refilled every frame never asks for memory again. **Why:** no hidden copies in loops that empty and refill, the commonest pattern in simulations and games; a big list no longer used is freed after its last use anyway. Weighed: halving when under a quarter full, memory back unasked but a list near the threshold copying back and forth (Rust and C++ never shrink; [research](../research/LISTS.md), section 2).
- **Rule (the user's, Dec 11 2026): a big list's elements start on a 64-byte boundary;** smaller ones on 16. The threshold, about 2 KB as Julia's, is one named tuning value. **Why:** a cache line and an AVX-512 load are 64 bytes, so no vector load in a loop straddles two lines, and timings stay steady from run to run; at most 63 bytes are lost a big list. Weighed: 16 everywhere (numpy), one rule, but about half the vector loads crossing a line, which modern CPUs mostly absorb *(from memory)* ([research](../research/LISTS.md), section 3).
- **Rule (the user's, Dec 12 2026): a list past 1000 elements prints as a summary** (past 50 for structs and tuples, below), its first and last 3 and its length; `print(xs, all = true)` prints all of it; the 1000 is one named tuning value:

  ```
  print(linspace(0, 1, 1_000_000))
  # [0.0, 1.0e-6, 2.0e-6, ..., 0.999998, 0.999999, 1.0] (1,000,000 elements)
  ```

  **Why:** a forgotten `print` in a loop would otherwise flood the terminal for seconds, and a quick look at big data stays readable, as numpy users know. Weighed: everything, as Python's lists, which can always be pasted back as code, rarely wanted at that size ([research](../research/LISTS.md), section 9).

  **The length in groups of three (the user's choice, Dec 12 2026),** `(1,000,000 elements)`. **Why:** 1000000 and 10000000 are hard to tell apart at a glance, and the leak report and the call stack write their counts so; a summary can't be pasted back anyway. Weighed: plain digits, as `print(1000000)` writes the number.
- **A list of structs or tuples prints on one line if it fits in 80 characters, otherwise one element a line (the user's choice, Dec 12 2026):**

  ```
  [
      Ball(x = 0.0, mass = 1.0),
      Ball(x = 2.5, mass = 1.0),
      Ball(x = 4.1, mass = 2.0)
  ]
  ```

  **Why:** short lists stay short, long ones read like a table, and both can be pasted back; Python's `pprint` does it at 80 too. Against it: the same `print` changes shape as the list grows. Weighed: always one line, one rule for every list but unreadable past a handful; always a line an element, a steady shape but four lines for `[(0, 0), (1, 2)]` ([research](../research/LIST_PRINTING.md)).

  **Past 50 elements it prints as a summary (the user's choice, Dec 12 2026),** its first and last 3, a line `...,` between them, and `] (100 elements)` at the end; `all = true` prints every one; the 50 is one named tuning value. **Why:** what matters is how much of the screen a list fills, and a struct takes a whole line, so 50 is about a screenful, as the 1000 is for numbers; pandas cuts past 60 rows. Against it: two limits to remember, and 100 structs need `all = true`. Weighed: 1000 for every list, one limit, but 900 structs scroll everything else away.
- **A list of lists prints as a list of structs does (the user's choice, Dec 13 2026):** on one line if it fits in 80 characters, otherwise one row a line:

  ```
  [[1, 2, 3], [4, 5, 6]]

  [
      [20.0, 80.0, 20.0, 80.0, 20.0, 80.0, 20.0],
      [30.0, 70.0, 30.0, 70.0, 30.0, 70.0, 30.0]
  ]
  ```

  **Why:** one rule for every list whose elements aren't single numbers, and short ones stay short. Against it: a 3 × 3 table fits on one line, so it doesn't look like one; but a list of lists is for rows of different lengths, and the maths grid `d[i, j]`, a type of its own, can still always print as a table, decided when it is built. Weighed: always a row a line (numpy), a steady shape, but four lines for `[[1], [2]]` and a second rule ([research](../research/LIST_PRINTING.md)).
- **A grid's rows print plain, each as it prints alone; lining up its columns is an option asked for** (the user's choice, Dec 13 2026). **Why:** a print is mostly a quick look at whether the numbers are sensible, and a closer look gets set up a bit anyway. Weighed: lined up unasked, as numpy does, easier to read down a column, but one long number widens all of its column.
- **A huge grid shows its corners: a row inside it is cut past 50 numbers, as its rows are** (the user's choice, Dec 13 2026), `[0, 1, 2, ..., 997, 998, 999] (1,000 elements)`. **Why:** it always fits a screen, with one limit both ways. Against it: 5 rows of 60 are cut too, without `all = true`. Weighed: rows whole up to 1000, as a list alone, 6000 numbers for 1000 by 1000.
- **`aligned = true` lines up a grid's columns** (the user's choice, Dec 13 2026): `print(grid, aligned = true)` finds each column's width itself and always gives a row a line, as columns only show that way; `decimals` works beside it.

  ```
  [
      [ 5, 120,    7, 1500],
      [12,   8, 1430,    2]
  ]
  ```

  **Why:** it is asked for when looking closer, and guessing a width first gets in the way. Weighed: `width = 5`, nothing new to learn and two grids lining up with each other, but a width too small pushes a row out of line; it can still be added to lists.
- **Rule (the user's, Dec 12 2026): a list can't change size inside a loop over it.** `for x in xs: xs.append(x * 2)` is an error while compiling, "`xs` can't change size while the loop runs over it"; changing an element, `xs[i] = 0`, is allowed. A queue that grows while it is worked through loops by index on purpose, `while i < len(xs)`. **Why:** the loop is a look at the whole list, so the window rule applies ([memory](memory.md)); it keeps where the elements are and how many in registers, with no check a round, so LLVM can vectorise it. Weighed: looping over the list as it was (Go, Swift), which needs a hidden copy here, and visiting the new elements (Python, Julia), Python's behaviour but the length read every round and a loop that always appends never ending ([research](../research/LIST_LOOPS.md)).
- **Rule (the user's, Dec 12 2026): a loop's variable can't change without `mut`.** `for p in ps: p.x += 1` is an error, "`p` can't change here; write `for p in mut ps` to change the list"; so is `i = 2` inside `for i in 0 ..< n`, which has no list to change. A value to rework gets a name of its own, `y := x / 2`:

  ```
  for x in mut xs:
      x = x * 10        # changes the list
  ```

  **Why:** a change to a copy looks as if it changed the list, and a warning for a copy never read again would miss `x = x * 10` followed by `print(x)`. One rule for big and small elements, and the one a parameter without `mut` has. Weighed: allowed, changing only the copy, as Python does for numbers, one name fewer but that trap; Go's wiki lists it under "Gotchas", and Mojo, Odin, C# and Swift refuse it unless asked ([research](../research/LOOKS.md)).
- **Following from earlier rules,** not decided apart: `[1, 2.5]` is a `List[f64]`, as a whole number goes wherever a decimal is expected ([numbers](numbers.md)); a 2-D grid is one block with a shape, `d[i, j]`, as [arrays](arrays.md)' broadcasting and `reshape` need, its type's name decided when grids are built; a list of lists, `List[List[f64]]`, stays for ragged rows.

## As built

- **`aligned` (Dec 13 2026, told to the user, not reviewed):** the numbers end at the same place, as `width` does, so decimals line up on their points only with `decimals`. A short row ends earlier. Only the rows and numbers a summary shows count for a width. It takes any bool, as `all` does, and leaves the other values of the same `print` alone. For anything but a list of lists of numbers or bools: "`aligned` lines up a list of lists of numbers, but nothing here is one", with the help to take it out. `width` on a grid now points to it.

- **Lists of lists (Dec 13 2026, told to the user, not reviewed):** `[[1, 2], [2.5]]` is a `List[List[f64]]`, its written rows sharing a type as written numbers do; `[[], [1]]` works, and `[[]]` alone has no type. Printed, a row is always on one line however long, a summary past 50 elements; `all = true` and `decimals` reach every row. The first row given settles a waiting grid at once, so `grid.append([1, 2])` makes it a `List[List[i64]]` and a later `[1.5]` is an error. Moves, looks and copies: [memory](memory.md).
- **Lists of structs and tuples (Dec 12 2026, told to the user, not reviewed):** `ps[0].x = 3` changes the particle in the list, and so do `ps[0].move(d)` and `double(ps[0].mass)`; the struct's checks run again after it. A written tuple settles a waiting list at once, `points.append((0, 0))` making it a `List[(i64, i64)]`, where a written number alone waits; `points: List[(f64, f64)] = [(0, 0)]` takes the written type. "one call changing two elements of one list isn't built yet".
- **Printing a list of structs or tuples (Dec 12 2026, told to the user, not reviewed):** the 80 counts the list's own text, not what the same `print` writes before it; characters, not bytes, so `θ` is one. A summary that fits in 80 stays on one line, `[(0, 1), (1, 1), (2, 1), ..., (48, 1), (49, 1), (50, 1)] (51 elements)`. `decimals` reaches every decimal inside. A list of structs holding an interval says what the struct alone does, "printing an interval isn't built yet".
- **The waiting list's messages (Dec 12 2026, told to the user, not reviewed):** "`results` is never given anything, so its type is unknown" at its name and "`empty` is given nothing before this, so its type is unknown here" at a read, both `list-type-unknown`, with the help "write its type, as in `results: List[f64] = []`"; "`heights` became a List[i64] on line 3, but this is a decimal"; a written number given early that doesn't fit the type settled later, "`300` is too large for a u8", with the help "line 5 makes `small` a List[u8]". A `[]` elsewhere, `len([])`: "this empty list's type is unknown; write it, as in `xs: List[f64] = []`". How it works: [architecture](../architecture/lists.md).
- **Printing (Dec 12 2026, told to the user, not reviewed):** `print(xs, decimals = 2)` gives each element two decimals, as a tuple's parts; a whole number's list ignores it, as a whole number does. `width` is refused as on a tuple, "`width` lines up single values, but this is a List[f64]", with the help to give its elements apart. `all` takes any bool, also one known only when running; anything else is "`all` takes true or false, but this is a whole number", and `all` beside no list is "`all` is for lists, but nothing here is a list", with the help "take out `all = true`".
- **A loop over a list (Dec 12 2026, told to the user, not reviewed):** growing it inside is "`xs` can't change size while the loop on line 3 runs over it" (`resized-in-loop`), at the whole call, with two helps: "add the new elements to another list, and append them after the loop" and "to visit the new elements too, loop by position, as in `while i < len(xs)`". The same for `reserve`, `clear` and `shrinkToFit`, which can move or drop the elements too, and from a loop inside the loop. A waiting list looped over is read, so settled as a `List[i64]`, or with nothing given yet "`waiting` is given nothing before this, so its type is unknown here". Changing the loop's variable is "`x` can't change here: the loop only looks at `xs`" (`loop-variable-cant-change`), with the help "to change the list, write `for x in mut xs`" as a fix; over `0 ..< n`, "the loop gives it its next value" and "give the new value a name of its own, as in `next := i + 1`".
- **`reserve`, `clear` and `shrinkToFit` (Dec 12 2026, told to the user, not reviewed):** a count below 0 written in the code is "`reserve` takes how many elements, 0 or more, but this is -3" (`number-doesnt-fit`), and one found when the program runs stops it with the same words and the stack; a decimal is "`reserve` takes how many elements, a whole number, but this is a decimal", with the help to make it whole. A misspelt method: "a list has no method `reserv`; it has `append`, `reserve`, `clear`, `shrinkToFit` and `copy`", the closest as a fix. `shrinkToFit()` takes the smallest block holding the elements, none for an empty list. None of the three settles a waiting list.
