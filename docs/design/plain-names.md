# Plain names for elements and fields

Part of [Caracal's design](../DESIGN.md): what `first := ships[0]` gives once `ships[0]` changes. What naming an element is, and `mut`: [memory](memory.md). Research: [READING_THROUGH_NAMES.md](../research/READING_THROUGH_NAMES.md).

- **Rule (the user's, Dec 21 2026): a plain name keeps its value.** A small element is copied, a big one only looked at, and changing what a plain name looks at while the name is still used is an error:

  ```
  first := ships[0]
  ships[0].fuel = 99     # error where a Ship holds a list: `first` still looks at `ships[0]`
  print(first.fuel)
  ```

  The old value is `first := ships[0].copy()`, the live one `first := mut ships[0]`. Where a `Ship` is small nothing changes: `first.fuel` is the old number.

  **Why:** the line gave the old number while a `Ship` was small and the new one once it held a list, so adding a field changed what other lines print, with no message. That is one line quietly meaning two things ([errors](errors.md)). Calls had the rule already: a big value looked at by a call can't be changed by a later argument of it ([parameters](parameters.md)). It costs nothing while running, as reading still copies nothing big. Weighed: kept as it was and taught, nothing ever refused, but the trap stays, in generic functions too. Left out: small names live too, as `old := u[i]` would change under its user; and a silent copy when needed, Nim's way, which breaks [the rule that big values copy only with `.copy()`](memory.md).
- **`mut` is the word for a live name, also one only read** (the user's choice, Dec 21 2026): `mut` says "I can change this", not "I will", so `first := mut ships[0]`, never changed, says what it does and warns of nothing. **Why:** two words cover it, `ships[0].copy()` the old one and `mut ships[0]` the live one, the same for small and big. Weighed: the testers' `look ships[0]`, which adds only "and I promise not to change it"; it can come later without breaking a program.
- **Rule (the user's, Dec 22 2026): a type written on a name that only looks says `look`;** a plain type there is an error, with a fix:

  ```
  row: look List[i64] = grid[0]        # only reads
  own: List[i64] = grid[0].copy()      # a list of its own, does everything
  row := grid[0]                       # no type written: as ever, only reads
  ```

  The same for a struct or tuple holding a list, `s: look Ship = fleet[0]`, for a slice, `part: look List[i64] = u[1 .. 3]`, and for a look a function gives back.

  **Why:** [a restriction is said by a word before the type](../DESIGN.md), so `List[i64]` means the same on a name as after `->`. Against it: one more word, and giving a small `Ship` a list later makes `s: Ship = fleet[0]` an error, as it turns from a copy into a look. Weighed: the right side telling, as built, nothing more to write and no line changed, but an exception to that rule, and `best: List[i64] = longest(x, y)` doesn't show that it only looks.
  - **Where it goes and doesn't (the user's go, Dec 23 2026):** `look` is an error where there is nothing to look at, as after `->`: a small value, `n: look i64 = xs[0]`, or one of its own, `row: look List[i64] = grid[0].copy()`. Beside `mut` it is one too, `row: look List[i64] = mut grid[0]`, as one says it may change and the other that it only reads; "live, but I promise not to change it" may come later without breaking a program. So is a whole variable, `b: look List[i64] = xs`, as `b := mut xs` is. On an `if` in one line it is said where one side looks, `row: look List[i64] = if c then grid[0] else [5]`, as the name then only reads. In a function for any `T`, `x: look T = xs[0]` looks at a big value and copies a small one, as `-> look T` does; a plain `x: T = xs[0]` is an error only in a call where `T` is big.
  - **As built (Dec 23 2026, told to the user, not reviewed):** the plain type, `row: List[i64] = grid[0]`, is told "`row: List[i64]` says `row` is a value of its own, but it only looks at `grid[0]`", its fixes `look`, `mut` where it may change, and `.copy()`. One side of an `if` with `mut` and the other a new list only reads too, so it says `look`. A message about a later line, "`row` can't change here", takes the `look` out in the fixes writing `mut` or `.copy()`, and makes it `slice` where `mut` then names a slice.
- **With a type written, `mut` stays by the value** (the user's choice, Dec 23 2026):

  ```
  row: List[i64] = mut grid[0]      # `row` is the grid's own first row
  row := mut grid[0]                # the same, no type written
  n: i64 = mut xs[0]                # changes the list; without `mut`, a copy
  ```

  **Why:** "it reads row is a list of i64, and it contains grid[0] which is mutable" (the user's reason). `mut` takes nothing away, so by [the rule on words before a type](../DESIGN.md) the type stays plain, and adding one moves nothing on the line. Against it: the type alone doesn't show that changing `row` changes the grid. Weighed: `row: mut List[i64] = grid[0]`, beside `look` and as after `->`, but `mut` then has two places; and `mut row: List[i64] = grid[0]`, as a function's input, but it reads as Rust's "this variable can change". Other languages: [research](../research/LOOKS.md).
  - **As built (Dec 23 2026, told to the user, not reviewed):** the type must be the place's own: `x: f64 = mut xs[0]` with whole numbers in `xs` is an error, as nothing can be converted where it lies. It goes on each side of an `if` as ever, `row: List[i64] = if c then mut grid[0] else mut grid[1]`, and names what a function gives back to change.
- **A slice's type says `slice`** (the user's go, Dec 23 2026, as following from [the rule on words before a type](../DESIGN.md)):

  ```
  part: slice List[i64] = mut u[1 .. 3]      # as `part := mut u[1 .. 3]`: it can't grow
  row: slice List[i64] = mut grid[0]         # as `row := mut grid[0][0 ..]`
  row = [8, 9]                               # writes into `grid[0]`, the lengths the same
  ```

  A whole list may be named so too, as for [inputs](slices-as-inputs.md) and after [`-> mut`](given-back-to-change.md); while `row` is used, `grid[0]` can't change size. A plain `part: List[i64] = mut u[1 .. 3]` is an error, its fix the word. Only looking needs no `slice` but `look`: `part: slice List[i64] = u[1 .. 3]` is an error, as `-> look slice` is.
  - **With `slice` written, `=` on a name an `if` picked overwrites either side,** a slice or a whole list (the user's go, Dec 23 2026): `part: slice List[i64] = if c then mut u[0 .. 1] else mut grid[1]`, then `part = [7, 8]`. With no type written it stays [an error](intervals.md), as `=` would overwrite one and replace the other; here it can only overwrite.
  - **As built (Dec 23 2026, told to the user, not reviewed):** `row.append(1)` is told "`row` may be a slice, as its type says, so it can't change size", with a fix taking out the word. `mut` still names only an element, a field or what a function gave back, so a whole variable is `mut xs[0 ..]`, not `mut xs`. A `slice` before what is no list, a `T` among them, or on a `const`, is an error.
- **What it changes:** the path rule of Dec 11 let the numbers inside a look change; through a plain name they no longer may. The rule of Dec 14 stays, as both names say `mut`: two `mut` names may be one ship, and only calls are checked.
- **`.copy()` on every value, as built (Dec 21 2026, told to the user, not reviewed):** small structs and a `T`, the step's two, and with them tuples, numbers and true or false, as a `T` may be any of them. It is a value of its own: `mut ships[0].copy()` and `ships[0].copy().fuel = 3` are errors, and changing `own := ships[0].copy()` warns of nothing. A struct's own field or method called `copy` is found first, also where a `T` is that struct.
- **Rule (the user's, Dec 22 2026): where only the running program can tell whether two positions are one element, it checks,** and stops if they are:

  ```
  a := ships[i]            # a Ship holds a list
  ships[j].fuel += 10      # stops here if i == j: `a` is still used below
  print(a.fuel)
  ```

  Where the line itself shows one element, as with `ships[0]` twice, it stays an error while compiling. No check where nothing changes, where `a` isn't used again, or where a `Ship` is small. A loop over every `i` and `j`, the same ship too, says which value it means: `fuel := ships[i].fuel` or `.copy()` the old one, `mut ships[i]` the live one.

  **Why:** loops over pairs work as written, calls changing two elements do the same already ([parameters](parameters.md)), and the check cost nothing measurable in a particle box ([measured](../research/READING_THROUGH_NAMES.md)). Against it: the mistake shows only when it happens, perhaps an hour into a simulation. Weighed: refusing the line, found before the program runs, but correct pair loops are refused too.
- **Rule (the user's, Dec 22 2026): a change counts by part:** it is an error, or checked while running, only if a part it changed is read through the plain name afterwards.

  ```
  first := ships[0]        # a Ship holds a list
  ships[0].speed = 99
  print(first.fuel)        # fine: the fuel didn't change
  ships[0].fuel = 50
  print(first.fuel)        # error: it did
  ```

  A function or method given the whole ship, `show(first)` or `first.energy()`, counts as reading all of it, as only its first line counts, not its body (told to the user, no objection).

  **Why:** it complains only where the value read could really have changed. Simulations read positions while changing velocities, `a.x` beside `particles[j].vx`, which so needs no error and no check, also when `i == j`; and calls count by part already ([parameters](parameters.md)). Against it: a line added further down, `show(first)`, can make an earlier change an error, so the message shows both lines. Weighed: any change to the ship while it is named, Rust's way ([research](../research/READING_THROUGH_NAMES.md)), shorter to remember, but it refuses code that gives the right answer.
- **Rule (the user's, Dec 22 2026): positions in a list written as numbers are parts of their own,** as fields are:

  ```
  first := ships[0]
  ships[0].crew[1] = 5
  print(first.crew[0])     # fine: only crew[1] changed
  print(first.crew[1])     # error: it did
  ```

  A position not written as a number, `crew[i]`, may be any of them, so changing it and then reading `first.crew[0]` is an error. For slices too: `part := u[0 .. 1]`, then `u[1] = 99`, then `print(part[0])` is fine.

  **Why:** it complains only where the value read could really have changed, the reason for counting by part, and calls tell `ps[0]` and `ps[1]` apart already ([parameters](parameters.md)). Against it: writing `crew[i]` for `crew[1]` later can make a line an error, also when `i` is 1. Weighed: the whole list as one part, the same for both, but it refuses code that gives the right answer.
- **A loop's name follows the same rules** (the user's go, Dec 22 2026): `for ship in ships do` names `ship := ships[k]` anew each round.

  ```
  for ship in ships do     # a Ship holds a list
      ships[0].fuel = 99
      print(ship.fuel)     # stops in the first round, where `ship` is `ships[0]`
  ```

  The compiler doesn't know which element a round is on, so this is found while running, as `hit(a, b)` from two loops over one list is: one comparison for each such change, nothing in other loops. By part here too: `other.speed += ship.fuel` for every `other in mut ships` is fine. The old value is `fuel := ship.fuel` first, the live one `for ship in mut ships do`. Left out: a loop's name always live, as small and big would differ again.
- **Rule (the user's, Dec 22 2026): a slice's name follows the same rules:** changing the piece of the list it looks at, while it is still used, is an error.

  ```
  part := u[1 .. 2]
  u[1] = 99                # error: `part` still looks at it
  print(part)
  ```

  Only reading needs nothing extra, nor does a change after the last use, nor one outside the slice. The old numbers are `u[1 .. 2].copy()`, the live ones `mut u[1 .. 2]`, as a simulation naming its slices once before the loop writes. Where the compiler can't tell whether a change lands inside, it is checked while running, `i` against the slice's two ends.

  **Why:** one rule for every name; a row, `grid[1]`, and a slice of it would else differ. And it catches a silent mistake numpy has: `saved := u[0 .. 1]`, the first half then overwritten, and `saved` written into the second gives `[3, 4, 3, 4]`, never the swap meant ([run](../research/READING_THROUGH_NAMES.md)). Weighed: always live, numpy's way, with no `mut` and no check; sound too, as a slice never means two things by its size, but the mistake stays silent.
- **Built so far (Dec 22 2026):** the error, for an element or a field named without `mut`, where the lines show it is one place. As built, told to the user, not reviewed: "`first` still looks at `ships[0]`, so its `fuel` can't change here; `first` is used on line 3" (`looked-into`), with both ways out as fixes, `mut` only where it may be written. Anything given to a `mut` parameter counts as changed, whole. A list's room isn't its value: `reserve` and `shrinkToFit` are fine. And the check while running, for positions: "`a` still looks at `ships[3]`, so its `fuel` can't change here; `a` is used on line 9", said before anything changes. `ships[i]` written on two lines is checked so too, never told while compiling, as `i` may have changed between. A loop's name too: "`ship` still looks at `ships[0]`, so its `fuel` can't change here; `ship` is used on line 4", the number being the round's. And a name an `if` picked, `best := if c then ships[0] else ships[i]`, told by the side that ran; also where the change goes through one. An error while compiling only where whichever side ran is changed: "`best` still looks at `pair.lead` or `pair.second`, so it can't change here", its fixes on each side. A side written with `mut` is live, the other not (as built, told to the user, not reviewed). And what a function gave back (the user's go, Dec 22 2026), `best := longest(a, b)`, told by which it was: "`longest(a, b)` gave back `a`, and `best` still looks at it, so it can't change here; `best` is used on line 4"; an error while compiling where the function always gives the same part. And slices (the user's go, Dec 22 2026), with a slice of one, a row of one, a loop over one and one an `if` picked: "`part` still looks at `u[1 .. 3]`, so `u[1]` can't change here; `part` is used on line 4", the number being the run's where the line has `u[i]`. An error while compiling where the ends and the position are written as numbers. Another slice changed counts as changing any element of the first they share, so `u[2 .. 3] = 0` is told also where only `part[0]` is read (as built, told to the user, not reviewed). A slice a function gave back is always checked while running, as only the function knows its ends: "`part` still looks at `middle(u)`, so `u[1]` can't change here; `part` is used on line 4". What a function gave back is told too where the change goes through a slice, `ships[0 .. 1][j].fuel = 9`: "`pick(ships, i)` gave back a part of `ships`, and `best` still looks at it, so its `fuel` can't change here", without the number, as `j` counts in the slice. Not yet: a change through a live name a function gave back.
