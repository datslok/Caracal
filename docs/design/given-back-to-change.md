# Changing what a function gives back

Part of [Caracal's design](../DESIGN.md): a slice, row, struct or number a function gives back, `middle(u)[0] = 99`, and how its type is written. What is only looked at: [lists given back](returned-lists.md). Research: [RANGES.md](../research/RANGES.md), [RETURNED_LISTS.md](../research/RETURNED_LISTS.md).

- **Rule (the user's, Dec 17 2026): a part of what a function may change can be changed through what it gives back.** Given `mut u`, a slice or element of `u` it gives back is a way into `u`, not only a look:

  ```
  middle(mut u: List[i64]) := u[1 .. 3]

  u := [1, 2, 3, 4, 5]
  print(middle(u))           # [2, 3, 4]
  middle(u)[0] = 99          # u is now [1, 99, 3, 4, 5]
  ```

  Held in a name, it is named with `mut` to change, `m := mut middle(u)`, as `row := mut grid[1]` (the user's choice, Dec 17 2026, [intervals](intervals.md)); `u` may be used beside it, as beside `m := mut u[1 .. 3]`, but can't change size (the user's choice, Dec 20 2026: the same slice, so the same rules; weighed: Rust's, `u` untouched until `m`'s last use, as first written here, so `m` never changes on a line not naming it). **Why:** the formula for a part, "the inside of the grid", "row `i`", is written once and used both to read and to change; given `mut`, the first line already says the function may touch `u` (the user's reason). A slice written out, `u[1 .. 3][0] = 99`, changes `u` already, with no function. Weighed: only looks given back, nothing new to check, but the formula copied by hand wherever it changes. Rust (`-> &mut [f64]`, run) and Mojo (`-> ref[self]`) allow it ([research](../research/RANGES.md)).

  As built for slices, no type written (Dec 20 2026, told to the user, not reviewed):
  - **Everything a slice does:** `middle(u) = [7, 8, 9]`, `= 0`, `for x in mut middle(u)`, `double(middle(u))`, picked by an `if` with `mut`. It can't change size: "`middle(u)` is a slice of `u`".
  - **It changes only if every `return` gives a slice that may change:** one named in the function says `mut` there too, `part := mut u[1 .. 3]`. Else "`looked(u)` can't change: `looked` only looks at `u`", or "`orNew` may give back a new one, not `u`".
  - **Overlaps** with another slice of `u` are compared while running, as its ends don't show; beside `u` itself it is an error, as `u[1 .. 3]` is.
  - **Two uses of `u` on one line are mostly refused,** `middle(u)[0] += middle(u)[1]` or `u[0] = middle(u)[0]`: "this may change the size of `u`", as [only a `mut` call's first line counts](parameters.md). `m := mut middle(u)` first, then `m[0] += m[1]`.

  As built for structs and tuples holding lists (Dec 20 2026, told to the user, not reviewed), by the same rules:

  ```
  pick(mut fleet: List[Ship], i: i64) := fleet[i]

  pick(fleet, 1).fuel = 9              # fleet[1] itself
  pick(fleet, 1).points.append(3)      # its list may grow
  s := mut pick(fleet, 1)              # without `mut`, s only reads
  s = Ship(5, [])                      # fleet[1] is a new ship
  ```

  - **Its checks and those around it run** after each change. While `s` is used, `fleet` can't change size.
  - **Changing what a function gives back inside itself** isn't built yet, but where the type is written (below).

  As built for whole lists (Dec 21 2026, told to the user, not reviewed), as for `grid[1]` itself:

  ```
  row(mut grid, i) := grid[i]

  row(grid, 1)[0] = 99         # grid[1] itself
  row(grid, 1).append(5)       # it may grow
  row(grid, 1) = [7, 8]        # and be replaced, not written into
  r := mut row(grid, 1)
  ```

  - **What may be a slice keeps its size:** given by `if all then u else u[1 ..]`, or `same(u[0 .. 1])`. The first is refused `=` too, as [one an `if` picked](intervals.md) is.

  As built for numbers, and structs and tuples without lists (Dec 21 2026, told to the user, not reviewed):

  ```
  cell(mut u, i) := u[i]

  cell(u, 1) = 99            # u[1] itself; also `+= 1`, and given to a `mut` parameter
  x := mut cell(u, 1)        # x is u[1]; while it is used, u can't change size
  y := cell(u, 1)            # a number of its own, as fast as ever
  ```

  - **Every `return` must give a place:** `u[i] + 1`, `if i > 0 then u[i] else 0` or a copy, `x := u[i]`, can't be changed. A written `-> i64` gives a number of the caller's own.
- **Rule (the user's, Dec 17 2026): a written return type says `-> mut` when the part given back can be changed,** as `-> look` says it only reads; with no type written, it is worked out:

  ```
  row(mut grid: List[List[i64]], i: i64) -> mut List[i64] := grid[i]     # can be changed
  row(mut grid: List[List[i64]], i: i64) -> look List[i64] := grid[i]    # only read, though grid is mut
  ```

  **Why:** `mut` already means "may change" in parameters and function types, so the line reads as it works, and it can still promise only a look. Weighed: `-> look` turning changeable by itself when the input is `mut` (Mojo's way), nothing new, but `look` would then sometimes mean "you can change it"; Rust writes `-> &mut [T]` against `-> &[T]`. Leaving it unwritten was out: a function's type or an interface has no body to work it out from.
- **Rule (the user's, Dec 22 2026): `-> mut List[i64]` is a whole list, and a slice given back has a word of its own,** `slice` (below):

  ```
  row(mut grid: List[List[i64]], i: i64) -> mut List[i64] := grid[i]
  middle(mut u: List[i64]) -> mut slice List[i64] := u[1 .. 3]

  row(grid, 1).append(5)       # fine: it's a list
  middle(u)[0] = 9             # fine: changes u
  middle(u).append(5)          # error: a slice can't change size
  ```

  On Dec 17 `middle` too was written `-> mut List[i64]`. With no type written, the body still tells which it is. **Why:** a list always acts as a list, so what the first line calls one can grow (the user's reason: "but `row()` is a list?"), and the first line is the whole promise, as with [`-> look`](returned-lists.md): a `row` changed to give a slice is an error in `row`, not at an `append` in another file, and interfaces and function types have no body to read. Against it: one more word. Weighed: `-> mut` never letting a list grow, no new word, but then a list that can't do what lists do; the body telling, so a written type costs nothing, but a change inside breaks callers; a word for lists that grow, `-> grow List[i64]`, which puts the extra word on the ordinary case.
- **The word is `slice`, before the type: `-> mut slice List[i64]`** (the user's choice, Dec 22 2026); a keyword, as `look` is. Each word before the type says what the caller may do:

  ```
  -> List[i64]              # a new list, the caller's own
  -> look List[i64]         # only read
  -> mut List[i64]          # changed, and it can grow
  -> mut slice List[i64]    # its numbers changed, but it can't grow
  ```

  **Why:** a slice is no type of its own here, only a list that can't grow, so an input saying `slice` takes whole lists too ([slices as inputs](slices-as-inputs.md)). And the word goes before a grid's or a text's type later. Against it: longer, and `slice` can't be a name. Weighed: a type, `-> mut Slice[i64]`, shorter and Rust's way, but it asks which of the two an input should say and whether one takes the other, and doesn't tell what it is a slice of. Of the words ([research](../research/RETURNED_LISTS.md)): `Window`, as the messages said until then, is what a window on the screen needs (phase 10); `View` sounds only read; `Segment`, a maths word, is a line in games and fits a grid's column badly. Slice is the best known, and what maths calls a grid's rows and planes *(from memory)*.
- **Written, as built for lists and slices given back by functions and methods (Dec 22 2026, told to the user, not reviewed):**
  - **The caller goes by the first line alone,** whatever the body gives: with `first(mut a: List[List[i64]], mut b: List[List[i64]]) -> mut List[i64] := a[0]`, `b` too keeps its size while the result is used. An input without `mut` is never held.
  - **Each `return` keeps the promise,** told in the function: "`-> mut List[i64]` says `sliced` gives back a whole list, which can grow, but `u[1 .. 2]` is a slice" (help: say `-> mut slice List[i64]`), "... a part of what it was given, but `[1]` is a new list", "... can be changed, but `b` is only looked at".
  - **`-> mut slice` may give a whole list too;** the caller can't grow it, and `=` writes into it, its length checked.
  - **A function may change what a call of itself gives back,** `down(grid, n - 1).append(n)` inside `down`, and two functions may call each other, as the first line is known before the body.
  - **First lines told:** no `mut` input holding such a list, "`noMut` only looks at `u`, so nothing it gives back can be changed"; `-> slice List[i64]` and `-> look slice List[i64]`.
  - **Under `-> List[i64]`,** giving back a part of a `mut` input offers `-> mut` or `-> mut slice` beside `-> look`.
- **Written, as built for structs and tuples holding lists (Dec 23 2026, told to the user, not reviewed),** by the same rules, `=` replacing the whole of it:

  ```
  pick(mut fleet: List[Ship], i: i64) -> mut Ship := fleet[i]
  pair(mut ps: List[(i64, List[i64])]) -> mut (i64, List[i64]) := ps[0]
  ```

  - **The messages say "a new one"** where a list's say "a new list". Under `-> Ship`, giving back a part of a `mut` input offers `-> mut`.
  - **With no type written,** `down(fleet, n - 1).fuel = 1` inside `down` is `not-built-yet`, and told to write `-> mut Ship`.
- **Written, as built for numbers, structs and tuples without lists, and `-> mut T` (Dec 23 2026, told to the user, not reviewed),** by the same rules:

  ```
  cell(mut u: List[i64], i: i64) -> mut i64 := u[i]
  item[T](mut xs: List[T], i: i64) -> mut T := xs[i]     # a number, a row or a ship, by the call

  cell(u, 1) = 99            # u[1] itself
  y := cell(u, 1)            # a number of its own, and u may grow
  ```

  - **Named to change,** `m := mut first(a, b)`, every `mut` input that may hold an `i64` keeps its size, a field of a struct in a list too.
  - **A number turned into another type is a new one:** `-> mut f64 := u[0]` of whole numbers is an error. So is a name without `mut`, `x := u[0]` then `return x`, told to write `x := mut ...`.
  - **`-> look i64` is no way out,** as a small one is copied: the messages offer `-> i64` instead.
- **Written in an interface's line, as built (Dec 23 2026, told to the user, not reviewed),** by the same rules, for lists, slices, numbers and structs, `ThisType` too:

  ```
  HasRow := interface
      row(mut self, i: i64) -> mut List[i64]

  addTo(mut t: HasRow) := t.row(0).append(5)
  ```

  - **What fits:** a method whose first line says it, or with no type written, whose body gives it. One that gives, or may give, a new one, only looks, or gives a slice where a whole list is asked for doesn't: "its `row` gives a slice, which can't grow, not a whole list".
  - **`-> mut slice` takes a method giving a whole list too.** So `t.middle() = [7, 8]` is refused, as for [an `if` that picks a slice or a whole list](intervals.md), and `t.middle()[0 ..] = [7, 8]` offered.
  - **Where `-> List[i64]` is asked for,** one to change where it lies doesn't fit: "to change where it lies, not the caller's own" (help: ask for `-> mut List[i64]`).
  - **Lines told:** no `mut` input, "`row` only looks at `self`, so nothing it gives back can be changed", and `keep self`, which gives back its own.
- **Written in a function's type, as built (Dec 23 2026, told to the user, not reviewed),** by the same rules, for lists, slices, numbers, structs and blanks:

  ```
  addTo(f: mut List[List[i64]] -> mut List[i64], mut grid: List[List[i64]]) := f(grid).append(5)

  addTo(row, grid)          # a function by its name
  addTo(g => g[0], grid)    # or one with no name
  ```

  - **What fits is as for an interface,** with its messages: "`part` gives a slice, which can't grow, not a whole list" (help: `f: ... -> mut slice List[i64]`). A function value given on goes by its type alone.
  - **One to change fits where less is asked:** `-> look List[i64]`, and `-> i64`, a copy; not `-> List[i64]`.
  - **Nothing is turned into another type:** a function giving an `i64` fits `-> f64`, not `-> mut f64`.
  - **Types told:** no `mut` input, "`f` only looks at its first input, so nothing it gives back can be changed"; no input that could hold it, "`f` is given no `List[i64]`, so it gives a new one".
- **The messages and docs say "slice" too** (the user's go, Dec 22 2026), where they said "window", one word for one thing. The compiler's own code keeps "window" ([how](../architecture/windows.md)).
