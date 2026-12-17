# Parameters: look, `mut` or `keep`

Part of [Caracal's design](../DESIGN.md). What a [function](functions.md) may do with what it is given. Every decision here is the user's, made on Dec 1 2026 unless a section says otherwise.

## `mut` on parameters

```
step(mut particles: List[Particle], dt: f64) :=
    for p in mut particles do
        p.position += p.velocity * dt
```

A function may change what it's given only if the parameter says `mut`. You can't see inside a function you call, so this is the one place where a "may change" mark really protects you, and ownership needs it to keep borrows safe.

A call never copies its arguments: a parameter is a temporary second name for the caller's own value, which is how `step` moves *your* particles. Without `mut` the function may only look, so `summarize(data)` is guaranteed to leave `data` as it was (in Python a helper can quietly sort your list).

**Rule (the user's, Dec 1 2026): something passed as `mut` can't also arrive through another parameter of the same call.** Looking is safe to share; changing is safe only alone:

```
multiply(a: Matrix, b: Matrix, mut result: Matrix) := ...
multiply(m, m, m)            # error: m is changed through result while read through a
m2 := multiply(m, m)         # fine
collide(ps[i], ps[j])        # both mut: checked while running, stops if i == j
update(world.particles, world.forces)   # different fields never overlap: fine
```

An error when the compiler can see it; a stop with a message while running when it can't, as with two elements of one list: "`collide` changes both `a` and `b`, but here both are `ps[3]`". That check is left out where the compiler sees they differ, as with `j` in `i + 1 ..< n`. Two names outside a call may be one element ([memory](memory.md)). **Why:** `multiply(m, m, m)` would overwrite entries of `m` it still has to read, a wrong answer with no error. Knowing a changed value never overlaps anything else also lets the compiler optimise as Fortran does *(from memory)*, with none of numpy's run-time overlap checks and hidden copies *(from memory)*. Swift enforces the same rule *(from memory)*.

**Rule (the user's, Dec 8 2026): a small value read by such a call is copied first, by itself,** so the natural line works; only a big one is the error above:

```
ball.moveBy(ball.velocity)   # fine: the two numbers are copied, then the ball moves
```

The copy is made only when the two overlap. **Why:** the line is common in games and nothing in it is wrong; it's the line already drawn, small values copy silently and [big ones never do](memory.md). No exception at all was weighed: one rule, but an extra `d := ball.velocity` each time. Rust and Swift allow such lines too ([research](../research/OWNERSHIP.md)). Two `mut` parameters given the same value stay an error, small or not.

**Rule (the user's, Dec 8 2026): the call writes nothing for `mut`:** `normalize(v)`, not `normalize(mut v)`; methods neither, `ball.moveBy(d)`. **Why:** what a function changes should be clear from its name and logic (the user's reason), and its use shows most of the rest: a call alone on a line must change something, `w := normalize(v)` gives something back. Calls stay short as in Python, and `mut` and `keep` follow one rule, written once, where the function is. The mark (Swift's `&`, Rust, C#) was weighed: it shows the change where one call both changes and gives back, `x := nextRandom(seed)`, or takes several things, `multiply(a, b, c)`, but a method or a good name usually does too. An editor may show it later. Adding the mark later would break programs ([research](../research/OWNERSHIP.md)).

**Rule (the user's, Dec 14 2026): a big value looked at by a call can't be changed by a later argument of that call:**

```
show(xs, grow(xs))           # error: grow changes xs after it was read on this line
n := grow(xs)                # instead, for the changed list:
show(xs, n)
show(xs.copy(), grow(xs))    # or for the old one
```

A small value is copied first, as above. `show(grow(xs), xs)` is fine, the change coming first; so is `change(xs, grow(xs))` where `change` takes `xs` as `mut`: it gets the caller's own list as it is when the call starts. **Why:** a line reads left to right, so `show` should get the old list, but that would be a hidden copy of a big value. Weighed: `show` gets the changed list, as in Python, with nothing more to write, but the same line would give a struct of numbers as it was and a list as it became. Rust refuses it too *(inferred)* ([research](../research/LIST_PARAMETERS.md)).

**The same where the line puts the list in something (the user's choice, Dec 14 2026):** `pair := (xs, grow(xs))`, `[xs, [grow(xs)]]`, `Mesh(xs, grow(xs))` and `a, n = xs, grow(xs)` are errors too. **Why:** one rule for every line. Weighed: leaving it, shorter and as Python does, but `xs` would then be the changed list in a tuple and an error in a call.

**Rule (the user's, Dec 14 2026): a list may be taken out of a `mut` parameter, if it gets a new one before the function ends:**

```
flush(mut batch: List[f64], mut log: List[List[f64]]) :=
    log.append(batch)    # the list moves into log
    batch = []           # a new one for the caller; without this line: an error
```

Every way out must have refilled it: an early `return`, and an error travelling up to the caller ([errors](errors.md)). **Why:** it is the more intuitive one (the user's reason), and the rule variables and a [struct's fields](memory.md) already follow. Weighed: never, trading it for an empty list first, `full, batch = batch, full`; the caller's list is then never missing, but it takes two more lines and a trick to know. Swift and Hylo allow it, Rust doesn't ([research](../research/LIST_PARAMETERS.md)).

**As built** (told to the user, Dec 8 2026):

- **A `mut` parameter needs a variable, or a part of one:** `grow(2.0)` and `Circle(2).grow(1)` are errors, as the change would be lost. So it can't have a default either.
- **Two elements of one list** (Dec 14 2026, told to the user, not reviewed): `collide(ps[i], ps[j])`, `ps[i].hit(ps[j])` and two names alike. An error where the line shows one element, `ps[0]` or `ps[i]` written twice; nothing checked for `ps[0]` and `ps[1]`, or for two different fields. A loop's name, or one an `if` picked, is told by name: "here `m` and `n` are the same place". So a name an `if` picked may now be passed beside a place it might be, and the program stops only when it is.
- **A list only looked at** (Dec 14 2026, told to the user, not reviewed): `mean(xs: List[f64])` and `mean(xs)` get the caller's own list, nothing copied; a function handed as a value may take one too, `f: List[f64] -> f64`.
  - A list still waiting for its type takes the parameter's; with no type written it is settled as by any read. `mean([])` works where the type is written.
  - Beside an element the call changes: "`refuel` changes `ship` and looks at `others`, but here `ships[0]` is part of `ships`", so `ship.avoid(ships)` in `for ship in mut ships` is an error too. The help offers `ships.copy()`.
  - Changed by a later argument, `show(ships, bump(ships[0]))`: "this changes `ships[0]` after `ships` was read, earlier on the same line". `print` is a call like any other here.
- **A list changed** (Dec 14 2026, told to the user, not reviewed): `step(mut ps: List[Particle], dt)` changes the elements and the size of the caller's own list, a row (`grow(grid[1])`) or a field (`grow(ship.points)`) too.
  - **Only the first line counts:** any `mut` list may have grown or been replaced, whatever the function does inside, as with `keep`. In `for p in ps`, `step(ps, dt)` is an error: "`step` may change the size of `ps`, but the loop on line 3 runs over it". So is a look used after the call: "`row` still looks into `grid`, and `widen` may change the size of it here; `row` is used on line 14".
  - **Looked up, then moved:** `xs[0] = grow(xs)`, `xs[grow(xs)]` and `grid[0].append(widen(grid))` are errors, as the elements may lie elsewhere after the call: "this may change the size of `xs` after `xs[0]` was looked up, earlier on this line". A number read before the call is fine, `xs[0] + grow(xs)`, and so is the list itself, `xs.append(grow(xs))`.
  - **Beside a part of itself:** `addRow(grid, grid[0])` is an error, its help `grid[0].copy()`; `repeat(wides, wides[0])` copies the one element, which is small.
  - **Given a new list:** `ps = next`, `ps = []` or `ps = [p]` gives the caller that list, whatever it was passed, a variable, a row or a field. `next` is moved, and the old list is freed right there at the `=`, not after its last use, as it is the caller's until then. Refused while a loop runs over `ps`, or a look into it is used later, with a variable's messages.
  - **Traded:** `a, b = b, a`, also with a list of the function's own, `full, batch = batch, full`: the two exchange, nothing copied or freed.
  - **Moved out and refilled:** told at the move, with the first place the function may end without a new list, a `return` or its end: "`batch` is the caller's, so once moved it needs a new list before the `return` on line 12". The help gives `batch = []` or a copy. Used before its new one, it is told as a variable is, "`batch` was moved into `log` on line 3, so it can't be used any more". Three may rotate, `a, b, c = b, c, a`.
- **A list and a part of another, where only the run tells** (Dec 14 2026, told to the user, not reviewed): `take(grid[i], grid[j][0])`, `addAll(grid[i], grid[j])` and `refuel(fleets[i][0], fleets[0])` run, and stop only if they meet: "`take` changes both `xs` and `n`, but here `grid[1][0]` is part of `grid[i]`", or "both are `grid[1]`".
  - Looks, loops and a place an `if` picked too, however deep the part lies. An error while compiling where the lines show it, also through a look: `cell := mut grid[0][0]`, then `take(grid[0], cell)`.
  - It costs one comparison, however long the lists are, and nothing in a loop that skips `i == j`.
  - Changed by a later argument, `show(grid[i], grow(grid[j]))` stays an error, whatever `i` and `j` are.
- **A struct or tuple holding lists** (Dec 14 2026, told to the user, not reviewed): `size(ship)`, `ship.total()`, `ship.add(5)` and `push(pair)` follow the rules of lists above, as it is big whatever its size.
  - **Nothing copied:** the function gets the caller's own, so `ship.join(ship)` and `ship.addAll(ship.points)` are errors, their help a copy. `ship.move(ship.at)` is fine, the small `at` copied first.
  - **Only the first line counts here too:** `ship.hit(p)` in `for p in ship.points`, with `hit(mut self, …)`, is an error even where `hit` leaves `points` alone: "`hit` may change the lists in `ship`, but the loop on line 3 runs over `ship.points`". With `self` it is fine, and so is `for p in mut ship.points do p.x += 1`.
  - **Its own fields stay where they are:** `at := mut ship.at` and `points := ship.points` may be used after `ship.grow()`, and `ship.id = ship.grow()` works; `ship.points.append(ship.load(5))` adds to the list `ship` has after the call, even if `load` gave it a new one (Python adds to the old); a look at an element, `p := mut ship.points[0]`, may not be used after.
  - **Beside a part of another,** `take(fleet[i], fleet[j].points[0])` or `take(fleet[i], fleet[j].id)`: as for lists, the program stops only if they meet.
  - **Replaced or moved out whole,** `log.append(ship)` then `ship = Ship(0)`: "`ship` is the caller's, so once moved it needs a new value before …".
- **A list of a blank's type** (Dec 14 2026, told to the user, not reviewed): `mean[T: Averages](xs: List[T])` takes a list of anything its interface allows, looked at or `mut`, in a function, a method or an operator; also `List[List[T]]`, `List[Pair[T]]`, `List[(T, f64)]` and `(List[T], i64)`.
  - **One `T` for the whole call,** as between two numbers. A list written there joins in: with `with[T](xs: List[T], x: T)`, `with([1, 2], 2.5)` makes `T` an `f64`. A variable's list never changes: with `wholes` a `List[i64]`, `with(wholes, 2.5)` is an error, "`T` is one type, but it is an i64 in `xs` and a decimal in `x`".
  - **A list still waiting for its type takes the call's `T`:** after `results := []`, `add(results, 1.5)` makes it a `List[f64]`.
  - **An empty list says nothing of `T`,** so something else must: another argument, a function given, or a default left out (`fill([])` with `value: T = 0` makes `T` an `i64`). Else: "this list is empty, and nothing else in the call says what `T` is".
  - **A `T` that is a list itself** follows the rules of lists, told at the call: `first[T](xs: List[T]) := xs[0]` takes `[1, 2]`, and of `[[1], [2]]` gives [a look at its first list](returned-lists.md).
  - In a struct's field, `items: List[T]`: [lists](lists.md).
- **A line reads left to right, as in Python:** with `bump(x)` adding 1 to `x` and giving it back, and `x` 1, `x + bump(x)` is 1 + 2, and `x += bump(x)` is the same as `x = x + bump(x)`.

## `keep` on parameters

**Rule (the user's, Dec 8 2026): a function that keeps a big value says `keep` on the parameter; the call writes nothing.** Keeping is storing it somewhere that outlives the call:

```
addMesh(mut world: World, keep mesh: Mesh) :=
    world.meshes.append(mesh)

addMesh(world, ship)           # ship belongs to world now
print(ship)                    # error: addMesh kept ship; pass ship.copy() to still have it
addMesh(world, ship.copy())    # instead: world keeps a copy
```

- **A small value is copied,** so the caller still has it ([what is big](memory.md)).
- **Storing a parameter without `keep` is an error giving the fix:** "`addMesh` stores `mesh`, so write `keep mesh: Mesh`".
- **Building a struct always keeps what it's given,** with no word written: `Model(mesh = ship)`.
- **As built (Dec 15 2026, told to the user, not reviewed):** storing a parameter without `keep` is the message above (`needs-keep`), with the fix adding the word and the help `mesh.copy()`; a use after the call is "`ship` was kept by `addMesh` on line 13, so it can't be used any more"; an element, or a look at one, can't be handed over ("`fleet[0]` belongs to the list it is in"); `keep mut` is refused with the fix taking out the `mut`. A blank, `keep x: T`, keeps a list and copies a number. A kept parameter given back, `a = withZero(a)`, or a part of it, `ship.points`, is the caller's own, typed or worked out; beside another input, `if … then kept else b`, the result is a look at `b` (Dec 15 2026). One list handed over and read by the same call, `join(row, row)`, is "this reads `row` after `row` was kept by `join`, later on the same line", whichever comes first.
- **`keep` on a small value is allowed, and copies it (the user's choice, Dec 16 2026):** after `add(ps, p)`, with `add(mut ps: List[Particle], keep p: Particle)` and a `Particle` of numbers only, the caller still has `p`; `keep x: f64` alike. **Why:** you can't always know in advance whether a value is small or big (the user's reason): give `Particle` a `trail: List[f64]`, or take it out again, and `add` stays as it is. `keep x: T` and `p := mut ps[i]` already take both; Mojo and Swift allow it too ([research](../research/OWNERSHIP.md)). Weighed: an error, "`Particle` is copied anyway", so `keep` always means the caller loses the value, but taking out `trail` would break every `keep p: Particle`. As built (told to the user, not reviewed): `f: keep f64 -> f64` and `f: f64 -> f64` take the same functions.
- **A method may keep its own value, `scrap(keep self)` (the user's choice, Dec 17 2026):** `parts := ship.scrap()`, with `scrap(keep self) -> List[f64] := self.points`, gives the ship's own list; `ship` after it is an error, help `ship.copy().scrap()`. Inside, `self` is kept as any parameter. **Why:** no reason against was left; Swift has `consuming func`, Rust a plain `self`, Mojo `deinit self` ([research](../research/OWNERSHIP.md)). As built (Dec 17 2026, told to the user, not reviewed): storing `self` without it is "`hold` stores `self`, so write `keep self`"; an interface lending `self` helps "ask for `keep self`".
- **Rule (the user's, Dec 15 2026): a kept parameter may change inside, with no `mut`,** as it is the function's own: `xs.append(0.0)` before `world.rows.append(xs)`. **Why:** `mut` warns the caller, and the caller no longer has it; Swift's `consuming` and Mojo's `var` work so ([research](../research/OWNERSHIP.md)). Weighed: `keep mut xs: List[f64]`, no exception to "only `mut` changes a parameter", but two words where `mut` protects nobody.
- **Rule (the user's, Dec 15 2026): `mut` and `keep` go before the parameter's name; after the colon is only its type.** It replaces `x: mut T` and `x: keep T` (Dec 1 and 8), and the brackets chosen earlier that day, `f: (keep List[f64]) -> i64`:

  ```
  addMesh(mut world: World, keep mesh: Mesh) := world.meshes.append(mesh)
  moveBy(mut self, d: Vec2) := self.position += d
  store(mut rows, keep row) := rows.append(row)                  # no types written
  twice(f: keep List[f64] -> List[f64], keep xs: List[f64]) := f(f(xs))   # f keeps what it is given, so xs is kept too
  onClick(mut button: Button, keep handler: Click -> i64) := ...       # onClick keeps handler itself
  ```

  In a function's type, `keep` before an input belongs to that input; in an interface it is written as on any parameter. **Why:** a colon says what something *is*, `x: f64`, and `keep` and `mut` say what the function *does* with it, not what it is (the user's reason); `-> look List[f64]` stays, as it says what the result is. No brackets are needed, and no two first lines start alike yet mean different things. It matches `p := mut ps[3]` and `for p in mut ps`, and Mojo's `append(var value: T)` ([research](../research/OWNERSHIP.md)). What was weighed: [research](../research/OWNERSHIP.md#what-it-leaves-caracal-to-decide). As built (Dec 15 2026, told to the user, not reviewed): after the colon each is told, "`mut` goes before the parameter's name", with a sure fix, and read as if before it.
- **A function that only looks fits where `keep` is asked (the user's choice, Dec 15 2026):**

  ```
  count(xs: List[f64]) -> i64 := len(xs)
  measure(f: keep List[f64] -> i64) :=
      row := [1.0, 2.0]
      print(f(row))          # row is handed over; count reads it, and it is freed after the call
  measure(count)             # fine
  ```

  A method that only looks fits an interface's method saying `keep` alike. The other way is an error: a function that keeps where the type only lends would take what the caller still has. **Why:** it refuses nothing safe, the caller having given the value up already, as a function giving a new list fits both `-> List` and `-> look List`; Swift lets a borrowing function fit a consuming type too ([SE-0377](https://github.com/swiftlang/swift-evolution/blob/main/proposals/0377-parameter-ownership-modifiers.md)). Weighed: only a function saying `keep` fits, its first line matching the interface's exactly, but `measure(count)` refused for nothing. As built (Dec 15 2026, told to the user, not reviewed): the other way is "`f` is a function List[f64] -> Curve, but `makeCurve` keeps `xs`, which is only lent to it", with the help "to hand it over, write `f: keep List[f64] -> Curve`"; `f(xs, xs)` with one input kept is told as read after it was kept; `-> look` is told where only a kept input could be looked at; `mut` in a function's type is in [function-values.md](function-values.md). In an interface (as built Dec 15 2026, told to the user, not reviewed): "a Shelf doesn't implement `Holder`: its `add` keeps `xs`, which is only lent to it", with the help "to hand it over, ask for `keep xs: List[f64]`"; a use after `h.add(row)` is told where the function is written, called or not, whatever it is given; `keep other: ThisType` hands a list over and copies a number.

**Why:** the first line says the whole promise, look, `mut` or `keep`, and calls read as in Python. A use after the hand-over is an error before the program runs, so the call needs no mark; `addMesh(world, keep ship)`, as Mojo's `^` and C++'s `std::move`, was weighed: the hand-over shows, but every `append` of a big value writes it. Worked out from the body was weighed too: nothing to write, but one changed line inside breaks callers in other files, and an interface has no body. Swift's `consuming` and Hylo's `sink` work as `keep` does ([research](../research/OWNERSHIP.md)).
