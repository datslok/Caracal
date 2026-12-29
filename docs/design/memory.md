# Memory

Part of [Caracal's design](../DESIGN.md). Every decision here is the user's, made on Dec 1 2026 unless a section says otherwise.

## Ownership

Every value has exactly one owner, and it's freed when its owner goes away. You never write `free`, and nothing runs in the background to clean up.

- **Values by default.** `b := a` on a `Vec3` copies 12 bytes. A list of particles sits packed in memory like a C++ `std::vector`.
- **The compiler moves instead of copying** when a value is used for the last time, so passing a big list around costs nothing. A move hands over the list's small label ("my numbers are over there, this many"); the numbers stay put, and the old name can't be read until it is given a new value.
- **Rule (the user's, Dec 1 2026): a big value is copied only with `.copy()`.** "Big" means it holds a list, dictionary, set or text, or is a struct with one inside (even empty); everything else (numbers, `Vec3`, a `Mat4`, structs made only of those) is small and `b := a` copies it silently. On a big value, `b := a` is a move if `a` is never used again, and an error otherwise:

  ```
  a := List of a million particles
  b := a
  print(a)     # error: write b := a.copy() if you want a copy
  ```

  **Why:** a small value is its numbers in one place, one quick copy; a big one has its contents elsewhere, possibly millions, so a silent copy is a hidden cost, and in a 120 Hz loop a hard one to find. The fix is one word, and the error names it. Mojo made the same change ([Mojo](../research/COMPARE_MOJO_CODON.md)).
- **Rule (the user's, Dec 11 2026): memory is freed right after its last use; cleanup you can see runs at the end of the block.** A list's memory goes as soon as nothing reads it again; a type with its own cleanup (a timer that prints, a file that closes, a lock) is cleaned up where its indented block ends:

  ```
  simulate() :=
      t := Timer("simulate")           # prints its time when cleaned up
      samples := randomList(10_000_000)
      average := mean(samples)         # samples' 80 MB freed here
      for step in 1 .. 1_000_000 do
          ...                          # the loop runs without them
                                       # t prints here, at the block's end
  ```

  **Why:** freeing plain memory early can only be noticed as less memory used, which long simulation loops need; freeing at the block's end holds big temporaries through them (Rust, Nim). A visible cleanup at the last use happens too early in silence: a timer printing 0 ms, a lock let go, which Mojo's docs warn of ([research](../research/OWNERSHIP.md), section 2). Swift splits it much the same way.
- **Rule (the user's, Dec 11 2026): naming an element or field gives a look; `mut` lets it change.** `row := grid[1]` reads the row without copying it, and `row[0] = 99` is an error suggesting `row := mut grid[1]`. Small elements also take the `mut` form: `p := mut ps[3]` and then `p.x += 1` changes the particle in the list. Plain `p := ps[3]` on a small element stays a copy. A copy that is changed and never read again warns, because its changes are lost ("did you mean `p := mut ps[i]`?"). Fields work the same way, `mesh := world.meshes[3]`. While a look is used, its list can't change size, as with a slice:

  ```
  for i in 0 ..< ps.len() do
      p := mut ps[i]                 # works whether a Particle is big or small
      p.velocity += g * dt
      p.position += p.velocity * dt
  ```

  **Only an element or a field is named so (the user's go, Dec 12 2026):** `b := mut a`, with `a` a whole variable, is an error, as it would only be a second name for `a`. A struct's `check` runs after each line changing it through a look ([checks](checks.md)).

  **Why:** reading is the common case and costs nothing; changing takes `mut`, the word parameters and `for p in mut ps do` already use. A look that changes without `mut`, as a slice's name first did, would make one line change the list when an element is big and only a copy when it is small, so dropping a list field would silently stop the particles. An error offering `.copy()` would make every read of a row slow or long. Hylo's `let` and `inout` are much the same *(from memory)*.
- **Rule (the user's, Dec 14 2026): two names may be the same element or field; only calls are checked.** It replaces their rule of Dec 11, which stopped the program when two looks met:

  ```
  a := mut ships[i]
  b := mut ships[j]        # fine, also when i == j: two names for one ship
  b.fuel = 3               # then a.fuel is 3 too
  collide(a, b)            # the call is checked: stops if they are one ship
  ```

  So a `for b in mut ships do` inside a `for a in mut ships do` works, each ship also meeting itself. **Why:** the code clearly says what it does, so it runs, even if it looks odd ([errors](errors.md)). Names in one body can't break it: the compiler sees both come from `ships`, and the path rule below refuses what would. A function can't see that its two parameters are one ship ([parameters](parameters.md)). Against it: `ships[0]` typed twice goes unnoticed, and lines moved into a function may then stop.
- **Rule (the user's, Dec 11 2026): while a slice or look is used, nothing on its path is replaced or changes size.** With `part := lists[0][1 .. 3]`, neither `lists` nor `lists[0]` may be replaced or grow or shrink until `part`'s last use; whether the numbers inside may: [plain names](plain-names.md). Checked while compiling: "`part` still looks into `lists[0]`; it's used on line 9". `row := grid[0]` likewise stops `grid.append(…)` until `row`'s last use:

  ```
  lists := [[1, 2, 3, 4], [5, 6]]
  part := lists[0][1 .. 3]
  lists[0] = [7, 8]              # error: it would free what part sees
  print(part)
  ```

  **Why:** it finishes the slice rule ("`u` can't change size") at no cost while running; the fix is to finish with `part` first or to `.copy()` it. Keeping the numbers alive behind a slice (numpy, Go) would put a counter on every list, paid by every program, and a slice would quietly stop being part of its list.
- **Rule (the user's, Dec 11 2026): `ps[i], ps[j] = ps[j], ps[i]` swaps anything.** On big elements it is one exchange of their contents: nothing copied, no hole left, `i == j` does nothing. A line that only looks like a swap, `ps[i], ps[j] = ps[j], other`, moves out of the list and stays an error.

  **Why:** it is Python's line, and `a, b = b, a` already swaps variables, so it means the same for big and small elements. A `swap(mut ps[i], mut ps[j])` function (Swift's `swapAt`) would make the line fail only when elements happen to be big, and would need an exception to the overlap rule for `i == j`.
- **The swap as built (Dec 14 2026, told to the user, not reviewed):** elements, fields, looks (`mut`) or variables, two or more ([tuples](tuples.md)), in any mix, also beside other changes: `a[i], a[j], b[i], b[j] = a[j], a[i], b[j], b[i]`.
  - Both sides must name the same places as written: `rows[j + 1]` and `rows[last]` do, `rows[f()]` doesn't, as `f` might give another number.
  - `grid[0], grid[1] = grid[1], other` is "`grid[1]` belongs to the list it is in, so it can't be moved out". `grid[0], n = row, 5` gives the row a new list, the old one freed.
  - A trade counts as replacing each: refused in a loop over one, and while a look into one is used later.
- **As built (Dec 12 2026, told to the user, not reviewed):**
  - The path rule's message (`looked-into`): "`b` still looks into `balls`, so `balls` can't change size here; `b` is used on line 11", with the help "do this after the last use of `b`"; in a loop, "used again on line 24, in the loop's next round". For a field: "so `ball` can't be replaced here". A position's element may still be replaced, `balls[0] = other`, if `b` isn't it, or is `mut` ([plain names](plain-names.md)).
  - The lost change (`lost-change`, a warning, once a copy): "`b` is a copy, so this change is lost: `b` is never read after it", with the fix `b := mut balls[i]` where that could change. Reading it only to change it again, `total += n`, is no read. A `mut` call that gives something back, `counted.next()`, is never warned about: its change was of use.
  - A look inside another, `v := mut p.velocity` beside `p`, is fine, as `p.velocity` written out is.
- **Rule (the user's, Dec 13 2026): a look named in every branch of an `if` lives on after it, and where one branch has a value of its own, the name only reads after the `if`:**

  ```
  if grid.len() > 0 then
      row := grid[0]       # looks at the grid's row
  else
      row := [0.0]         # a list of its own
  print(row)               # fine, nothing copied
  row.append(1)            # error: in one branch, row only looks at grid[0]
  ```

  It may change after the `if` only when every branch says `mut`: `p := mut ships[0]` in one and `p := mut ships[1]` in the other, then `p.speed += 1`. Until its last use, every place it may look into is protected, and a list of its own is freed after it. **Why:** reading is the common case and costs nothing, so "this row, or a default" needs no copy ([research](../research/LOOKS.md)). Weighed: an error asking for `grid[0].copy()`, a list then always yours to change, but a copy paid even to read. Copying silently would hide a cost.
  **On one line, `mut` goes on each side too (the user's choice, Dec 13 2026):** `p := if n > 3 then mut xs[0] else mut xs[1]`. **Why:** the same words in the same order as the long `if`, which shouldn't change with how many lines it takes ([syntax](syntax.md)). Weighed: once in front, `p := mut (if n > 3 then xs[0] else xs[1])`, shorter, but a second way beside the long `if`.
  - As built so far (Dec 13 2026, told to the user, not reviewed): looks in every branch, or beside a copied number or struct, or a list of its own, or a look into a list made in one branch. Changed after the `if`, what lies in a struct with a `check` is checked after the line, as any look is: the struct picked, and no other.
  - **Chosen on one line, as built (Dec 13 2026, told to the user, not reviewed):**
    - **Given to a name,** `row := if c then a else b` is the long `if` with `row := a` and `row := b`: whole lists move, both `a` and `b` then unusable, rows and fields are looked at, `[]` waits for its type.
    - **With no name** it only looks: `print(if c then a else b)`, `(…).len()`, `for x in if c then a else b do`. Put in something that keeps it, `grid.append(if c then a else b)`, `ship.points = …`, it moves, and both count as moved.
    - `mut` stands on a side only where the choice is a name's whole value; elsewhere an error (`misplaced-mut`). The choice itself can't change: `(if c then a else b).append(1)` is an error.
    - Messages say "on one side" where the long `if`'s say "in one branch". Sides of two types are told at once, not at the name's first use.
    - A variable still waiting for its type, looked at by a choice with no name, is settled as by a read. Inside another written list, `[if c then [1] else [2]]`, the choice settles alone, as a `List[i64]`.
- **Moves and `.copy()` as built (Dec 12 2026, told to the user, not reviewed):** for lists in variables so far.
  - Used after its move (`used-after-move`), at the use: "`a` was moved to `b` on line 3, so it can't be used any more", with the fix `b := a.copy()`; in a loop, "…, in an earlier round of the loop". Moved in one branch, it can't be used after the `if` either; moved and then left by `break` or `return` is fine.
  - `a, b := xs, xs` is that error too, at the second `xs`, and so is `a, b := grid, grid[0]`: "this reads `grid[0]` after `grid` was moved to `a`, later on the same line" (Dec 15 2026).
  - A list can't be moved while a loop runs over it, or while a look into it is used later (`looked-into`).
  - A waiting list is settled by its move or copy, as by a read; `b: List[f64] = a` settles `a := [1, 2]` as that type.
  - `.copy()` works on any list, `[1, 2].copy()` too; its room is a new list's, not the old one's. On a struct or tuple holding lists: below.
- **`a = b` on a list variable (the user's go, Dec 13 2026),** following from the rules above:

  ```
  temps := [20.0, 80.0, 20.0]
  for step in 1 .. 1000 do
      next := []
      for t in temps do
          next.append(t * 0.99)      # the old temps is freed once this loop has read it
      temps = next                   # a move: no number is copied
  ```

  - `b` is moved, so using it after is an error, its fix `a = b.copy()`; `a = [1, 2]`, `a = []` and `a = b.copy()` give a new list.
  - The old list is freed after its own last use, often well before the `=`.
  - A variable moved away may be filled again, `b := a` then `a = [5, 6]`, and `a, b = b, a` swaps two lists, copying no element.
  - A waiting `[]` takes the type of the list it is given; written whole numbers leave it waiting, as `append` does.
- **Its messages as built (Dec 13 2026, told to the user, not reviewed):** "`zs` can't be replaced while the loop on line 5 runs over it" (`looked-into`), with the help "keep the new list in a variable of its own, and replace it after the loop"; "`p` still looks into `balls`, so `balls` can't be replaced here; `p` is used on line 30"; "`marks` is a list, but this is a whole number" for a list still waiting. `xs += [4]` is "changing a list as a whole with arithmetic isn't built yet".
- **Lists of lists as built (Dec 13 2026, told to the user, not reviewed):**
  - `grid.append(row)`, `grid[1] = row` and `[a, b]` move the lists in: "`row` was moved into `grid` on line 3, so it can't be used any more", or "into a list" for `[a, b]`, with the fix `row.copy()`. So `print([a, b])` moves `a` and `b` too.
  - A list inside another never leaves it (`moved-out-of-list`): "`grid[0]` belongs to the list it is in, so it can't be moved out", with the fix `grid[0].copy()`; the same for a look at one, and for `row` in `for row in grid`.
  - `row := grid[1]` only reads (`look-cant-change`): "`row` can't change here: it only looks at `grid[1]`", with the fix `row := mut grid[1]` where that could change, and `grid[1].copy()` for a list of your own.
  - `row := mut grid[0]` sees what the row holds now, also after `grid[0] = [5]`, which a plain `row` refuses. A look into a row stops every row of that grid from being replaced or changing size, as which row it is is known only when the program runs: "`p` still looks into a list inside `balls`, so no list there can change size here". So does a loop over a row.
  - `grid.copy()` copies every list inside; `grid.clear()` and `grid[1] = row` free the lists they drop, right there.
- **Rule (the user's, Dec 13 2026): a list can be taken out of a struct's field, if that field isn't used afterwards.** It is a move, as `b := a` is; the other fields still work, the struct as a whole only once the field has a new list:

  ```
  shapes.append(ship.points)    # moved: no numbers copied
  print(ship.name)              # fine
  print(ship)                   # error: ship.points was moved; ship.points.copy() keeps both
  ship.points = [1.0]           # whole again
  ```

  `points := ship.points` stays a look, as naming a field is. **Why:** the compiler always knows which field is meant, unlike `grid[i]`, whose rows stay where they are, so every mistake is caught before the program runs, and nobody pays for a copy they don't need. Rust does the same ([research](../research/OWNERSHIP.md), section 3). Weighed: always an error asking for `.copy()`, a struct then always whole and one rule with a grid's rows, but a copy paid even when done with the struct.
- **Structs and tuples holding lists as built (Dec 13 2026, told to the user, not reviewed):** they move, copy and are looked at as lists do, at any depth, and so do lists of them.
  - A field's list is a place of its own: `for p in ship.points` stops `ship.points` from changing size, not `ship.sizes`.
  - Used while incomplete (`used-after-move`): "`ship` is incomplete: `ship.points` was moved into `shapes` on line 13", with the fix `ship.points.copy()` and the help "or give it a new one first: `ship.points = ...`". A struct moved whole isn't made whole again by giving it one field.
  - Only a variable's field gives its list away: "`ships[0].points` belongs to the list it is in", and a look, `mut` too, "`points` only looks at `ship.points`, so it can't be moved".
  - Building a struct or a tuple moves in what it is given, `Mesh(1, points)`; unpacking a tuple moves it, "`pair` was taken apart on line 57".
  - Moved and read on one line, also a plain list: `print(xs, [xs])` is "this reads `xs` after `xs` was moved into a list, later on the same line"; it printed `[]` before.
  - A default list is each struct's own. One that is another field's, `high: List[f64] = low`, is an error with the fix `low.copy()`.
  - A `check` may read a struct's lists, and runs after any change inside them, so changing another field of an incomplete struct with a `check` is an error.
  - [Given back](returned-lists.md) by functions too. Not built yet, and said so: a tree (`Node` holding a `List[Node]`). `([], 1)` needs the list's type written before it.
- **A borrow never outlives the function it's made in.** A function can borrow a value while it runs but can't keep it, store it in a struct or return it, except a [look at what it was given](returned-lists.md), or a part of what it may change. To keep a value, a parameter says [`keep`](parameters.md). That one rule removes most of Rust's difficulty: there are no lifetime annotations.
- **Rule (the user's, Dec 1 2026): a slice is a part of its list, not a copy.** `part := u[1 .. 3]` copies no numbers; it remembers where in `u` it starts and how long it is, so reading or changing `part` reads or changes `u`. A slice lasts until its last use, and until then `u` can't change size:

  ```
  u := [10, 20, 30, 40, 50]
  part := mut u[1 .. 3]  # 20, 30, 40, still in u
  part[0] = 99           # u is now [10, 99, 30, 40, 50]
  u.append(60)           # fine: part isn't used any more
  ```

  A slice has `u`'s permissions: read-only if `u` is a `const` or a parameter without `mut`. A separate piece is asked for on purpose: `u[1 .. 3].copy()`. A named slice changes its list only when named with `mut` ([intervals](intervals.md)); `u` changed inside it while it is used: [plain names](plain-names.md).

  **Why:** a slice of a million numbers costs the same as one into three, as in numpy. Swift and Mojo both began with borrows only for a call and had to add views that last longer, for slices, string views and loops over their own containers; Hylo's views last until their last use, as here, with no annotations ([Swift and Rust](../research/COMPARE_SWIFT_RUST.md), [Mojo](../research/COMPARE_MOJO_CODON.md)). The compiler checks the one new rule and explains a break.
- **The heap,** where lists' elements live: Caracal's own allocator, its block sizes, the test build's checks and the leak report, in [heap](heap.md).
- **Two escape hatches:** a `shared` type with reference counting, for graphs and caches; and arenas, for "everything made this frame is freed at frame end".
- **Rule (the user's, Dec 1 2026): a link back in a `shared` loop is marked `weak`.** A weak link doesn't count, so a parent and child holding each other are still freed:

  ```
  Node := struct
      children: List[shared Node]
      parent: weak Node            # the way back doesn't keep the parent alive
  ```

  The compiler warns when a `shared` type could form a loop with no weak link (dismissable for a plain tree, which it can't prove never loops), and test builds name anything never freed. Big lists of entities are better as indices ("entity 7"), as in Mewton's ECS.

  **Why:** without it, two objects holding each other are never freed, a slow leak. A cycle collector (Python, Nim's ORC) would bring back pauses at moments you don't choose ([Julia and Nim](../research/COMPARE_JULIA_NIM.md)); forbidding loops outright would forbid every tree of `shared` nodes, since the compiler sees types, not what the program does. Swift uses `weak` the same way *(from memory)*.

**Why:** a garbage collector pauses at moments you don't choose, and in a 120 Hz tick that's a stutter. Manual freeing is fast but brings use-after-free bugs. Ownership is as fast as manual freeing, and the compiler catches the bugs.
