# Tuples

Part of [Caracal's design](../DESIGN.md). Several values in one, `(low := 2.0, high := 9.5)`; how a function gives back several values is in [functions](functions.md). Research: [TUPLES.md](../research/TUPLES.md).

- **Rule (the user's, Dec 5 2026): a part's name is written with `:=`, and printed so:** `print(r)` shows `(low := 2.0, high := 9.5)`. **Why:** the name is made right there, so it is defined, and `:=` defines; a named argument, `simulate(1000, damping = 0.3)`, keeps `=` because it fills a parameter that already exists, as `Particle(mass = 1.0)` fills a declared field. Printing as written lets it be pasted back. Against it: Python's walrus `(low := 2.0)` makes a variable, so a later `low` is an error naming `r.low`; Julia's `=` and Swift's and Nim's printed `:` were weighed ([research](../research/TUPLES.md)). `(low, high)` from two local variables is an unnamed pair, so a function's inside names never leak out. Types are never required. **Why:** `(a, b)` is maths' ordered pair and Python's tuple, it costs nothing (the values come straight back), and names make a result explain itself without declaring a struct, as in Swift.
- **Rule (the user's, Dec 3 2026): a tuple's names are part of its type,** in their order. With `point := (x := 1.0, y := 2.0)`, `moved: (y: f64, x: f64) = point` is an error, "`y` and `x` are swapped"; an unnamed tuple fits a named one in order, `p: (x: f64, y: f64) = (1.0, 2.0)`, the names just being given; unpacking goes by position, `a, b := point`. A named tuple fits an unnamed type, its names dropped, `p: (f64, f64) = point` (the user's choice A, Dec 6 2026): a type without names asks only for an order, so `plotPoint(pair: (f64, f64))` takes any pair, named or not, where an error would force `(point.x, point.y)` at every call; a pair built swapped is still caught wherever a named type asks for it. Swift converts both ways *(from memory)*. **Why:** in maths (x, y) and (y, x) are different points, and swapped coordinates are a classic silent bug in physics code; names that are only labels would let `moved.y` quietly be x. Swift, Nim and Julia make names part of the type ([research](../research/NUMBER_RULES.md)).
- **Rule (the user's, Dec 6 2026): a function's returned tuples join their names:** with `if d < 0 then return (nan, nan)` above `return (low := x1, high := x2)`, the function gives `(low: f64, high: f64)`, the unnamed return taking the names; `(low, high)` on one return and `(x, y)` on another is an error naming both lines. **Why:** one rule with assigning and `==`, clashing names errors and missing ones fine; the common shape, an early "no answer" then the real one, needs no names repeated. Every return agreeing exactly (Swift, Rust and C++ want it written or alike *(from memory)*) was weighed: any one return shows the type, but the early return repeats the names. The first return deciding, as with numbers, was left out: worse in every case, an unnamed first return would drop the names silently. A call of itself above the named return sees no names yet.
- **Rule (the user's, Dec 6 2026): a message names a written tuple's numbers as a lone written number is named:** `return (low := 0, high := 0)` clashing is "a tuple (low: whole number, high: whole number) on line 38", as `return 0` is "a whole number on line 47"; typed parts keep their type, `(whole number, f64)`, and the return that settled the type is named by the type it took. **Why:** the `0` hasn't taken a type yet and would have become `0.0`, so calling it `i64` sent the reader to a wrong fix; one wording for written numbers everywhere. Writing the tuple as typed, `` `(low := 0, high := 0)` ``, was weighed: shortest and nothing made up, but long for a long tuple, and a value where the sentence speaks of types.
- **Rule (the user's, Dec 5 2026): a part of a tuple in a variable changes as the variable does:** `r.low = 1.0`, `r[1] += 0.5`, `pair[1][0] = 5`; its type stays, and `s := r` made before keeps its own value. **Why:** a variable can change and the tuple is a value in it, as a struct's field will be (`p.x = 3.0`); otherwise the whole tuple is rebuilt, `r = (low := 1.0, high := r.high)`, longer and easy to get wrong. Python fixes its tuples because its variables share one value, so a change would show through every name; Caracal copies values, so that reason doesn't hold. Swift and Rust allow it too.
- **Rule (the user's, Dec 5 2026): every part of a tuple is named, or none is:** `(1, high := 2)` is an error at the `1`, "name every part of a tuple or none: this part has no name". **Why:** a tuple either explains itself or doesn't, and its type reads cleanly, `(low: f64, high: f64)` or `(f64, f64)`, as Julia's and Python's named tuples require. Swift allows a mix, `(i64, high: i64)`, naming only the part that needs it, but leaves results half explained, `r[0]` beside `r.high`; allowing it later breaks no program.
- **Rule (the user's, Dec 5 2026): a tuple has two or more parts, and may hold tuples:** `(5)` is just 5 in brackets, `(5,)` and `()` are errors; `pair := (1, (2.5, 3.5))` unpacks nested, `a, (b, c) := pair`, and `pair[1][0]` is 2.5. **Why:** Python's `t = 5,` is silently a tuple and `(5,)` is easily misread as `(5)`, while a one-part tuple is just its value, as in Swift; "no value" needs no spelling, as a function that gives none simply doesn't return one. Nesting is in every language studied, nested unpacking in all but C++. Allowing one part or none later breaks no program ([research](../research/TUPLES.md)).
- **Rule (the user's, Dec 5 2026): tuples compare with `==` and `!=`:** part by part, numbers by true value, so `(1, 2) == (1.0, 2.0)`; each written part is compared as it would be alone, so with `x: f32 = 0.1`, `(x, 1) == (0.1, 1)` is true, as `x == 0.1` is, and `(u, 1) == (300, 1)` warns "always false" for a `u: u8`; swapped names or another count are errors while compiling. Other names are errors too, `(x := 1.0, y := 2.0) == (low := 1.0, high := 2.0)`, "`p` has parts `x` and `y`; `b` has `low` and `high`" (the user's choice C, Dec 6 2026), while a tuple without names compares with any; one rule with assigning, where clashing names are errors and missing ones fine. Comparing values whatever the names is a function's job, the user's idea (next rule); `(p[0], p[1]) == (b[0], b[1])` meanwhile. Comparing by position (Python) left `==` the one place names don't count; Julia's `false` was left out, silently always false. `<` and `<=` ask their question of every part, built Dec 24 2026: [comparisons](comparisons.md), "Every part" ([research](../research/TUPLES.md)).
- **Rule (the user's, Dec 24 2026): `b.values()` gives a tuple without its names.** Built Dec 24 2026:

  ```
  p := (x := 1.0, y := 2.0)
  b := (low := 1.0, high := 2.0)
  p == b                  # an error, and stays one: the names clash
  b.values()              # (1.0, 2.0)
  p == b.values()         # true: a tuple without names compares with any
  p < b.values()          # false
  ```

  **Why:** one method covers `==`, `<` and the other four signs, and serves elsewhere, as in printing the values alone; Julia has it, `values(nt)`. Against it: the reader must know that a tuple without names compares with any. Weighed: a function comparing two, `sameValues(p, b)`, the user's first idea, which reads as a sentence but does `==` only, so `<` and `<=` would each need their own ([research](../research/TUPLES.md)).
  - **A method, as `.copy()` is:** a built-in function's name is taken everywhere, so `values := []` would be an error. The price: a tuple with a part called `values` can't use it, as one with a part called `copy` can't use `.copy()`. Weighed: `withoutNames(b)`, plainest about what goes, but longer, and `unnamed(b)`, the docs' own word, but it doesn't say anything is done.
  - **All the way in (the user's choice, Dec 24 2026):** tuples inside the tuple lose their names too:

    ```
    n := (at := (x := 1, y := 2), id := 3)
    m := (at := (low := 1, high := 2), id := 3)
    m.values()              # ((1, 2), 3)
    n == m.values()         # true
    n[0] == m[0]            # an error still: the inner names are checked
    ```

    **Why:** the name promises values, and comparing by values alone always works. Against it: `(x, y)` inside one and `(y, x)` inside the other is no longer caught. Weighed: the outer names only, as Julia's, which keeps that check, but where inner names differ the tuple is rebuilt by hand.
  - **Into lists too (the user's choice, Dec 24 2026):** tuples in a list inside the tuple lose their names as well:

    ```
    p := (pts := [(x := 1, y := 2)], id := 3)
    b := (pts := [(low := 1, high := 2)], id := 3)
    p == b                  # an error still: the names clash
    b.values()              # ([(1, 2)], 3)
    p == b.values()         # true
    ```

    **Why:** one rule with no exception, after `.values()` no tuple in it has a name. Against it: a list of `(x, y)` beside one of `(y, x)` is no longer caught. Weighed: stopping at lists, which keeps that check, but comparing by values then takes a loop copying every element.
  - **One holding a list only looks at it (the user's go, Dec 24 2026),** following from the rules that a big value is [never copied silently](memory.md) and that [what a function gives back of its input is a look](returned-lists.md):

    ```
    c := b.values()           # looks at b, nothing copied
    c[1] = 5                  # an error: `c` only looks at `b`
    d := b.values().copy()    # your own
    ```

    Without a list it is a value of its own, and so is what a call just made, `made().values()`. Weighed: taking the list out of `b`, but `p == b.values()` would then use up `b`.
  - **As built (Dec 24 2026, told to the user, not reviewed):** a tuple with no names may be asked too, and a struct inside keeps its fields' names. A written tuple's numbers stay written, so `(x, 1) == (low := 0.1, high := 1).values()` is true for an f32 `x` of 0.1, as without `.values()`. A list alone has no `.values()`; allowing it later breaks no program. For `-> look` names don't count: a call holds every input that could be the result with its names dropped.
  - **The names-clash error tells of it (the user's choice, Dec 24 2026):** `p == b` gets the help "to compare the values alone, write `p == b.values()`". Not for swapped names, more likely a slip the help would hide, nor for two lists, which have no `.values()`. **As built, told to the user, not reviewed:** any other order of the same names counts as swapped; `p == s + s` is shown as `(s + s).values()`; where `b` has a part called `values` the help is `p.values() == b`; none where the values couldn't be compared either.
- **Rule (the user's, Dec 5 2026): `=` may change several variables at once, the whole right side worked out first:** `a, b = b, a` swaps; `x, v = x + v * dt, v - k * x * dt` takes both from the old `x` and `v`. `a, b += 1, 2` is an error, as in Rust; allowing it later breaks no program. **Why:** swaps and simultaneous updates read like maths, and two lines in a row would silently use the new `x`, a classic simulation bug; Python, Go, Rust, Swift and Julia allow it ([research](../research/TUPLES.md)).
- **Rule (the user's, Dec 14 2026): the left side uses the values from before the line too,** so a position is the old one:

  ```
  xs := [10, 20]
  i := 0
  i, xs[i] = 1, 99     # xs is [99, 20]: i was 0 when the line began
  ```

  **Why:** one rule for the whole line, as the right side already takes the old values. Go does this; Python changes `i` first and gives `[10, 99]`, so one name would mean two values on one line. An error was weighed, which nobody could misread, but it would refuse a line that breaks nothing ([errors](errors.md)).
- **Elements, fields and tuple parts among them, as built (Dec 14 2026, told to the user, not reviewed):** `xs[i], xs[j] = xs[j], xs[i]`, `r.low, r.high = r.high, r.low`, `ball.x, n = pair`. Elements that are or hold lists trade places too ([memory](memory.md)).
  - "Once a line" covers them: `xs[i], xs[i] = 1, 2` and `ball, ball.x = other, 5` are errors. Two positions found equal only as the program runs keep the last value, as two lines would: nothing breaks.
  - `xs, xs[0] = [3], 4`, `rows[i], rows[0][0] = [3], 4` and `ys, xs[0] = xs, 1` are errors, as the element would lie in a list freed or moved away on the same line.
  - Slices among them (Dec 19 2026, told to the user, not reviewed): `u[1 ..], n = [7, 8], 5`, fills and named `mut` slices too. `u[0 .. 1], v[0 .. 1] = [7, 8], u[0 .. 1]` is an error asking for `.copy()`, also where the two only may meet, `u[i .. j]`.
  - A struct's checks run after the whole line, so `s.low, s.high = 7, 8` may pass through a low above the high.
  - `xs[0], q := 1, 2` is an error: `:=` only defines.
- **Rule (the user's, Dec 19 2026): any number of places may trade on one line, two or N,** as long as the same places stand on both sides; lists inside a list and slices alike (both built Dec 19 2026):

  ```
  grid[0], grid[1], grid[2] = grid[1], grid[2], grid[0]
  u[0 .. 1], u[2 .. 3] = u[2 .. 3], u[0 .. 1]
  u[0 .. 1], u[2 .. 3] = [7, 8], u[0 .. 1]      # error: no trade, the second reads what the first overwrote; .copy()
  ```

  **Why:** a circle of N is N - 1 swaps, each already safe, so nothing is copied, freed or left empty; allowing two and not N has no reason (the user's). Variables and numbers in a list already did. Slices that trade must be equally long and not partly overlap, checked while compiling where the ends are written, else while running, and must not be slower than the same trade written by hand, timed when built. Weighed: an error for three or more, asking for `.copy()`; a copy Caracal makes itself whenever a line reads a slice it overwrote, every such line then working, but a big value is copied only by `.copy()` ([memory](memory.md), [research](../research/TUPLES.md)).
- **Rule (the user's, Dec 19 2026): a trade stops the program where two of its places turn out to be one and numbers would give another answer** (built Dec 19 2026):

  ```
  grid[i], grid[j], grid[k] = grid[j], grid[k], grid[i]     # i == k: stops, "`grid[i]` and `grid[k]` are the same element"
  ```

  Where the trade gives what numbers would, as with `i == j`, `j == k` or all three equal here, it runs. Only for what isn't copied: elements holding lists, and slices, also of numbers. Numbers and structs of numbers are read first, so `xs[i], xs[j], xs[k] = xs[j], xs[k], xs[i]` on `[10, 20]` with `i` and `k` 0 gives `[10, 10]` (run). **Why:** a line means the same for big and small elements, and one list can't be in two places as a number can. Against it: a few comparisons while running, where the positions are variables. Weighed: letting the swaps run, which never stops and checks nothing, but gives `[10, 20]` where numbers give `[10, 10]`.
  - **A new list given where a trade lands later on the line stops too** (the same rule, the user's, Dec 19 2026): numbers would lose the new one, and the trade pass it on. Given after the trade it stays, as a number does:

    ```
    grid[k], grid[i], grid[j] = [5], grid[j], grid[i]     # k == i: stops, "`grid[k]` and `grid[i]` are the same element"
    grid[i], grid[j], grid[k] = grid[j], grid[i], [5]     # k == i: runs, grid[i] is [5]
    ```
  - **As built (Dec 19 2026, told to the user, not reviewed):** all the trades of one line count as one, so `grid[i], grid[j], grid[k], grid[m] = grid[j], grid[i], grid[m], grid[k]` with `i == k` stops too. Fields and looks say "are the same place". A place given its own contents, `grid[0], grid[1], grid[2] = grid[0], grid[2], grid[1]`, is no trade and keeps the moved-out error.
  - **Slices as built (Dec 19 2026, told to the user, not reviewed):** `u[0 ..< 2]` and `u[0 .. 1]` are one slice, as are `part` and the slice it names; ends in variables must be written alike on both sides.
    - Stopped while running: "`u[i .. i + 1]` and `u[j .. j + 1]` overlap", "... are the same slice" where numbers would differ, lengths that differ, and a value written before the trade into one of its slices, "`u[i]` is part of `u[0 .. 1]`".
    - A slice read beside the trade, `u[0 .. 1], v[0 .. 1], u[2 .. 3] = u[2 .. 3], u[2 .. 3], u[0 .. 1]`, is an error asking for `.copy()`: the slices trade all at once, at the first of them.
    - A slice and a whole list, `row, u[0 .. 1] = u[0 .. 1], row`, don't trade; the error asks for `.copy()`.
    - A row standing in two trades, alone and in a slice, stops the program, also where numbers would end the same.
    - Timed in ns a number, trade, by hand, `.copy()`: two slices of 4 elements 0.11, 0.23, 3.0; of 64, 0.10, 0.28, 0.44; three of 4, 0.21, 0.23, 3.0; of 64, 0.11, 0.25, 0.44. Slower than by hand only for three slices of 1 or 2 elements, 0.36 against 0.25 and 0.31 against 0.25.
- **Rule (the user's, Dec 5 2026): a part is read by its name or by its position written as a number,** counting from 0: `r.low`, `r[0]`, named or not. `r[i]` with a variable is an error, "a tuple's part needs its number written here, like `r[0]`", and `r[2]` on a pair is one while compiling, "`r` has 2 parts, `r[0]` and `r[1]`". **Why:** reading one value shouldn't need a line of unpacking, and `[0]` is Python's habit; the number is written because parts may differ in type, `(3, 2.5)`, and every type is settled before the program runs, as in Nim, Zig, Rust and Swift. A variable when all parts share a type (Julia) was left out for now: looping over same-typed numbers is what lists and vectors are for, and allowing it later breaks no program. Unpacking only, with no positions, was weighed: one way, but a line per read ([research](../research/TUPLES.md)).
- **Rule (the user's, Dec 6 2026): unpacking's names go bare, without brackets round them all:** `x, _ := pair`; `(x, _) := pair` is an error, "unpacking's names go without brackets round them all", its sure fix taking them out. Brackets inside still take a part that is a tuple, `a, (b, c) := pair`. **Why:** one way to write it, as only brackets join lines; the fix teaches it in one step. Python allows both and Rust and Swift need the brackets *(from memory)*; allowing them later breaks no program.
- **Rule (the user's, Dec 6 2026): a right side without brackets goes only with several names on the left,** for `:=` and `=` alike: `x, v := 0.0, 1.0`, `a, b = b, a`; `r := 1, 2` is an error, "brackets make a tuple: `r := (1, 2)`", with that sure fix. **Why:** a stray comma never silently makes a tuple (`speed := 3,5` meant 3.5), as `(5,)` is ruled out, and a tuple is always spelled in brackets; Go allows `a, b := 1, 2` and has no bare tuples ([spec](https://go.dev/ref/spec#Short_variable_declarations)). Python's and Julia's `r = 1, 2` making a tuple was weighed; allowing it later breaks no program. `:=` needing brackets while `=` doesn't was left out: worse in every case.
- **Rule (the user's, Dec 6 2026): one line changes a variable at most once:** `a, a = 1, 2` is an error, "`a` changes twice on this line". **Why:** such a line is almost always a typo, caught where it's made, and no one has to work out which value `a` keeps. Python lets the last win; allowing that later breaks no program.

## A struct as a tuple

**Rule (the user's, Dec 30 2026): a struct with exactly the fields of a tuple with names passes where that tuple is expected,** by itself. Not built yet:

```
window.circle(p.position, 3, red)     # a Vec2 where (x: f64, y: f64) is expected
```

**Why:** nobody takes `p.position` apart to put it together again. Against it: a velocity with an `x` and a `y` is drawn as a place, but we don't know whether someone wants that, and "we don't babysit" ([errors](errors.md)). Weighed: a method written in the struct, `p.position.asTuple()`, where nothing passes unasked, but a word more in every call. Go has nearly this rule ([research](../research/STRUCT_AS_TUPLE.md)).

**What follows from older rules** (told to the user, Dec 30 2026): fields go by name, whatever their order; a `Vec3` is an error, as its `z` would be lost; not for a `mut` parameter, a struct holding a list, or a tuple type without names.
