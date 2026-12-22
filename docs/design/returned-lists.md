# Lists given back by functions

Part of [Caracal's design](../DESIGN.md). What a function gives back when it is big, a list or a value holding one; what "big", a move and a look are: [memory](memory.md). Research: [RETURNED_LISTS.md](../research/RETURNED_LISTS.md).

- **Rule (the user's, Dec 14 2026): a function may give back one of the big values it was given, as a look.** Nothing is copied:

  ```
  longest(a, b) := if len(a) > len(b) then a else b

  best := longest(monday, tuesday)     # looks at one of them
  print(best)                          # fine
  best.append(5.0)                     # error: best only looks at monday or tuesday
  monday.append(5.0)                   # error if best is used further down
  ```

  Both lists can't change size until `best`'s last use, as the compiler can't know which was picked. A list of your own is `longest(monday, tuesday).copy()`. **Why:** it is what `row := grid[0]` does, reading being the common case and costing nothing, and the same `if` written without a function. It loosens "a borrow never outlives the function it's made in" for what the caller gave. Weighed: an error until the function says `.copy()`, so a list from a function is always yours to change, but a copy paid even to read (Swift's way); a silent copy was out, as big values are [never copied so](memory.md).
- **An input on one path and a new list on another is a look too (the user's choice, Dec 14 2026):**

  ```
  orZero(xs) := if len(xs) > 0 then xs else [0.0]

  best := orZero(speeds)      # speeds itself, or a new [0.0]
  print(best)                 # fine
  best.append(5.0)            # error: best may be speeds
  ```

  To change it, `best := orZero(speeds).copy()`. **Why:** reading is the common case and copies nothing, and it is what a long `if` does outside a function, "this row, or a default" ([memory](memory.md)). Weighed: an error inside `orZero` until it says `xs.copy()`, the result then always yours to change, but the whole list copied even to read it.
- **Rule (the user's, Dec 14 2026): a written return type says when the result is a look,** `-> look List[f64]`; with no type written, the compiler works it out:

  ```
  longest(a, b) := if len(a) > len(b) then a else b                                      # worked out
  longest(a: List[f64], b: List[f64]) -> look List[f64] := if len(a) > len(b) then a else b
  doubled(a: List[f64]) -> List[f64] := ...                # always a list of the caller's own
  ```

  So `doubled` giving back `a` itself is an error inside `doubled`. `look` becomes a keyword. **Why:** the first line says the whole promise, as with [`keep`](parameters.md): a change inside a function can't break its callers in silence, and an interface has no body to read. Weighed: `-> List[f64]` for both, nothing new to learn, but the first line doesn't say whether the list is yours, and the mistake then shows in another file. Asking for the word on every function would stop the one-liner above.
- **With `look` written, what is held is what the first line allows (the user's choice, Dec 15 2026),** not what the body gives: every input, or part of one, that could be the result.

  ```
  track(ship: Ship) -> look List[i64] := ship.points     # a Ship has points and trail, both List[i64]

  p := track(a)
  a.trail.append(4)      # error: the first line only says "some List[i64] of a's"
  print(p)
  ```

  **Why:** `track` may later give `ship.trail`, and no program using it breaks, as with `mut`, where only the first line counts too. With no type written, `track(ship) := ship.points`, the body decides as before, and the line is fine. Weighed: the body deciding there too, so writing the type never costs anything, but a change inside `track` then breaks a caller who changed nothing.

  As built on functions, methods and own operators (Dec 15 2026, told to the user, not reviewed):
  - **A new list may be given too,** and is as any look to the caller, only to read. So a row of what such a function gives, `return first(rowsOf(w))`, can't be given on: `rowsOf` may come to give a new grid, which ends there.
  - **A function calling itself** is known from its first line, so `rest := late(b, a, n - 1)` is fine, where with no type written it is an error.
  - **`-> look T`** looks at a big `T` and copies a small one. Parts' names don't matter: a `(List[i64], i64)` may be given back as `(xs: List[i64], n: i64)`.
  - **Nothing to look at is an error:** "`f64` is small, so it is copied", and "`upTo` is given no `List[i64]`, so it gives a new one". A [kept](parameters.md) parameter is the function's own, so it is nothing to look at either: "`holds` keeps `xs`, so it gives back its own", with `keep xs: List[i64]` and no other list given.
  - **An input under `-> List[f64]`** gets a second help, "or say that it is only to look at: `-> look`". `look` on a parameter is "a function only looks at what it is given unless it says `mut`", taken out by a sure fix.
  - **In a function's type:** below, the user's choice of Dec 15 2026.

  In an interface, as built (Dec 15 2026, told to the user, not reviewed):

  ```
  HasTrack := interface
      track(self) -> look List[i64]      # `-> List[i64]` asks for a list of the caller's own

  show(mut t: HasTrack) :=
      p := t.track()
      t.refuel()           # error if the interface has it with `mut self`, and p is used later
      print(p)
  ```

  - **Asked for a look, a method may give a look or a new list,** as a function saying `look` may. Asked for `-> List[i64]`, it must give a new one: "`Ship` implements `HasTrack`, but its `track` gives a List[i64] only to look at, not the caller's own", help "if looking is enough, ask for `-> look List[i64]`". The same whether `track` writes its `look` or it is worked out, and for operators.
  - **In a function taking the interface,** the look may lie anywhere in what it was asked of: "`p` can't change here: it may be inside `t`". A field of another type, `t.fuel = 2`, may change; a `trail: List[i64]` the interface asks for may not change size.
  - **Told where the function is written,** called or not, also that a name "still looks into" something, which before waited for a call.
  - **`-> ThisType` and structs with blanks:** `twin(self) := self` copies a `Pair[i64]`, which fits, but only looks at a `Pair[List[i64]]`, which doesn't: told at the call.
  - **A new `T` of the function's own,** `u := t.twin()` then `return u.track()`, depends on the type: handed over if it can be, else told at the call giving that type.
- **In a function's type, the type is the promise (the user's choice, Dec 15 2026),** as in an interface:

  ```
  same(xs: List[i64]) -> look List[i64] := xs
  apply(f: List[i64] -> look List[i64], a: List[i64]) := f(a)      # f(a) may be a, only to read
  keep(f: List[i64] -> List[i64], a: List[i64]) := f(a)

  print(apply(same, a))      # fine
  print(keep(same, a))       # error: `same` gives a List[i64] only to look at, not the caller's own
  ```

  A function giving a new list fits both; with no type written, `apply(f, a) := f(a)`, it is worked out per call as before. **Why:** the first line is the whole promise, as for a function saying `look`: `apply`'s body is checked once where it is written, and a change inside `same` can't break it in silence; Rust's `fn(&T) -> &T` and `fn(&T) -> T` are two types too ([research](../research/RETURNED_LISTS.md)). Weighed: the type giving only the types, the result worked out per function passed, as before; nothing to write, but `look` there would say almost nothing, and a mistake shows inside `apply`, in a copy made for one call.

  As built (Dec 15 2026, told to the user, not reviewed):
  - **Refused at the call** for a function written, worked out, unnamed (`xs => xs`) or given on (`g`, a parameter whose type says `look`): "`f` is a function List[i64] -> List[i64], but `same` gives a List[i64] only to look at, not the caller's own", help "if looking is enough, write `f: List[i64] -> look List[i64]`"; with a blank, `f: T -> look T`.
  - **Inside, called or not,** `f(b)` holds every input of `f`'s the type allows, as a call of a function saying `look` does: "`p` can't change here: it may be `b`".
  - **Nothing to look at** is told as for a function: "`i64` is small, so it is copied", "`f` is given no `List[i64]`, so it gives a new one", help "take out the `look`".
- **Rule (the user's, Dec 17 2026): a part of what a function may change can be changed through what it gives back.** Given `mut u`, a window or element of `u` it gives back is a way into `u`, not only a look:

  ```
  middle(mut u: List[i64]) := u[1 .. 3]

  u := [1, 2, 3, 4, 5]
  print(middle(u))           # [2, 3, 4]
  middle(u)[0] = 99          # u is now [1, 99, 3, 4, 5]
  ```

  Held in a name, it is named with `mut` to change, `m := mut middle(u)`, as `row := mut grid[1]` (the user's choice, Dec 17 2026, [intervals](intervals.md)); `u` may be used beside it, as beside `m := mut u[1 .. 3]`, but can't change size (the user's choice, Dec 20 2026: the same window, so the same rules; weighed: Rust's, `u` untouched until `m`'s last use, as first written here, so `m` never changes on a line not naming it). **Why:** the formula for a part, "the inside of the grid", "row `i`", is written once and used both to read and to change; given `mut`, the first line already says the function may touch `u` (the user's reason). A slice is already a window, so `u[1 .. 3][0] = 99` changes `u` with no function. Weighed: only looks given back, nothing new to check, but the formula copied by hand wherever it changes. Rust (`-> &mut [f64]`, run) and Mojo (`-> ref[self]`) allow it ([research](../research/RANGES.md)).

  As built for windows, no type written (Dec 20 2026, told to the user, not reviewed):
  - **Everything a window does:** `middle(u) = [7, 8, 9]`, `= 0`, `for x in mut middle(u)`, `double(middle(u))`, picked by an `if` with `mut`. It can't change size: "`middle(u)` is a window into `u`".
  - **It changes only if every `return` gives a window that may change:** one named in the function says `mut` there too, `part := mut u[1 .. 3]`. Else "`looked(u)` can't change: `looked` only looks at `u`", or "`orNew` may give back a new one, not `u`".
  - **Overlaps** with another window of `u` are compared while running, as its ends don't show; beside `u` itself it is an error, as `u[1 .. 3]` is.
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
  - **Changing what a function gives back inside itself** isn't built yet.

  As built for whole lists (Dec 21 2026, told to the user, not reviewed), as for `grid[1]` itself:

  ```
  row(mut grid, i) := grid[i]

  row(grid, 1)[0] = 99         # grid[1] itself
  row(grid, 1).append(5)       # it may grow
  row(grid, 1) = [7, 8]        # and be replaced, not written into
  r := mut row(grid, 1)
  ```

  - **What may be a window keeps its size:** given by `if all then u else u[1 ..]`, or `same(u[0 .. 1])`. The first is refused `=` too, as [one an `if` picked](intervals.md) is.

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
  middle(mut u: List[i64]) -> mut List[i64] := u[1 .. 3]     # can be changed
  middle(mut u: List[i64]) -> look List[i64] := u[1 .. 3]    # only read, though u is mut
  ```

  **Why:** `mut` already means "may change" in parameters and function types, so the line reads as it works, and it can still promise only a look. Weighed: `-> look` turning changeable by itself when the input is `mut` (Mojo's way), nothing new, but `look` would then sometimes mean "you can change it"; Rust writes `-> &mut [T]` against `-> &[T]`. Leaving it unwritten was out: a function's type or an interface has no body to work it out from.
- **A new list given back, as built (Dec 14 2026, told to the user, not reviewed):** by functions, methods, own operators and unnamed functions; it is handed over, no number copied, and is the caller's to change.

  ```
  evens(n) :=
      if n == 0 then return []           # a List[i64], as the other return says
      found := []
      for i in 1 .. n do found.append(2 * i)
      return found
  ```

  - **`return []` and written whole numbers** take the type another `return` gives, before it or after, as [written numbers do](functions.md): `return [1]` beside `return [0.5]` is `[1.0]`. When none says: "nothing says what the list `empty` gives back holds, so its type is unknown", help "write what it gives after `->`, as in `-> List[f64]`".
  - **Returns that clash** name both lines: "`differs` returns a List[f64] on line 25 but a List[bool] on line 26".
  - **`return xs` inside `for x in xs`** is fine, as the loop ends there. So is a local struct's field, `return ship.points`.
  - **A row of a grid** made in the function is "`grid[1]` belongs to the list it is in, so it can't be moved out", with the fix `grid[1].copy()`.
- **A list it was given, given back, as built (Dec 14 2026, told to the user, not reviewed):** by functions, methods, own operators and unnamed functions, whole lists, structs and tuples holding them, and parts of either (below).
  - **The look only reads:** "`best` can't change here: it may be `monday` or `tuesday`", with the fix `best := longest(monday, tuesday).copy()`. It can't be moved or kept either, `[longest(monday, tuesday)]`.
  - **While `best` is used later,** neither list may change size, be replaced or be moved: "`best` still looks into `monday`, so `monday` can't change size here; `best` is used on line 11". An element, `monday[0] = 3.0`, stops the program if `best` is `monday` ([plain names](plain-names.md)); in `tuesday` it is fine.
  - **A call changing one and looking at the other,** `addAll(monday, longest(monday, tuesday))`, is an error where the line shows they may be one list.
  - **A list made for the call,** `best := longest(evens(3), [1])`, lasts as long as `best`.
  - **The function's own list, picked by another function,** `return longest(mine, xs)`, is handed over if it is the one, nothing copied. A row of its own grid can't be: "may lie in a list that ends with `f`", with `.copy()`.
  - **A written `-> List[f64]`** refuses an input: "`a` is already the caller's, but `-> List[f64]` says `doubled` gives a list of the caller's own to change".
  - **A function calling itself** may give back more than its earlier `return`s said. A call given straight back, `return swapped(b, a, n - 1)`, or copied is fine; one given a name is told: "`late` may give back its `b`, which no `return` had said yet at this call".
- **A struct or tuple it was given, given back, as built (Dec 14 2026, told to the user, not reviewed):** the caller looks at the struct itself, as `s := fleet[0]` does.

  ```
  slower(x, y) := if x.fuel < y.fuel then x else y

  s := slower(a, b)        # looks at a
  a.fuel = 5               # stops here if s is a and its fuel is read later (plain-names.md)
  a.points.append(7)       # so does this, for its points
  s.fuel = 3               # error: s may be a or b
  ```

  - **A list's size may change,** where `s` doesn't read it later, unlike under a list given back: that look goes straight to the numbers, which an `append` may move, this one to the struct, which stays where it is.
  - **While `s` is used later,** `a` can't be replaced whole or moved: "`s` still looks into `a`, so `a` can't be replaced here". An element, `fleet[0] = other`, stops the program if `s` is that one.
  - **A list taken out of `a`,** `kept := [a.points]`, is an error if `s` is used before `a.points` has a new one, as `s` would show it empty. The same for every look at a struct, `lead := fleet.lead`.
  - The rest is as for a list: only to read, a new one on another path, one made for the call, a written `-> Ship`, a function calling itself.
- **A part of what it was given, given back, as built (Dec 14 2026, told to the user, not reviewed):** a list, or a struct or tuple holding some, by its field or its position, however deep, or found by a loop.

  ```
  track(ship) := ship.points
  pick(fleet, i) := fleet[i]
  firstFuelled(fleet) :=
      for s in fleet do
          if s.fuel > 5 then return s
      return fleet[0]

  points := track(a)           # looks at a.points
  a.fuel = 5                   # fine: another part of a
  a.points.append(7)           # error if points is used later
  s := pick(fleet, 1)          # looks at fleet[1]
  fleet[1].fuel = 3            # stops here if s.fuel is read later
  fleet.append(other)          # error if s is used later
  ```

  - **Only that part is held,** as the function's body says: changing `a.trail` while `points` is used is fine.
  - **A position isn't followed,** as for `row := grid[0]`: after `row := first(grid)` no list in `grid` may change size or be replaced while `row` is used. Of a struct in a list, its own lists may, and `fleet[1] = other`, unless `s` is `fleet[1]` and reads what changed: checked while running.
  - **Messages name the part:** "`points` can't change here: it may be `a.points`", and where the position isn't known, "it may be inside `grid`".
  - **A part of the function's own struct** beside one of an input, `if n > 2 then mine.points else ship.points`, is handed over if it is the one. An element of its own list can't be: "may lie in a list that ends with `f`".
  - **A function calling itself** before a `return` said which part it gives: "`late` may give back its `ship.trail`, which no `return` had said yet at this call", or "a part of its `grid`".
  - The rest is as for the whole: only to read, a new one on another path, one made for the call, a written `-> Ship`. A small part, `fleet[0].fuel`, is copied as ever.
- **A new struct or tuple holding lists given back, as built (Dec 14 2026, told to the user, not reviewed):** as a list is, handed over whole and the caller's to change.

  ```
  makeShip(n) :=
      ship := Ship(n, [])
      for i in 1 .. n do ship.points.append(i)
      return ship

  split(n) := ...  return (small, large)      # two lists: small, large := split(5)
  points := makeShip(3).points                # its list alone; the rest is freed
  ```

  - **Written numbers in a tuple's list** take the type another `return` gives too: `return ([1], 2)` beside `return ([0.5], 1)` is `([1.0], 2)`.
  - **`return Stack()`** waits for another `return`, as `return []` does. When none says: "nothing says what the struct `empty` gives back holds, so its type is unknown", help "write what it gives after `->`, as in `-> Stack[f64]`".
  - **Two functions calling each other,** one with only a `return Stack()` so far, need a written return type, as for `return []`.
  - **`return ([], 1)`** is still an error, also after a written `-> (List[i64], i64)`: an empty list in a tuple needs its type written before it ([memory](memory.md)).
  - **One of its lists moved out before the `return`:** "`ship` is incomplete: `ship.points` was moved into a list on line 8".
