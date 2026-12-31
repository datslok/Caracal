# A call's arguments

Part of [Caracal's design](../DESIGN.md). Names, positions and defaults; the rest of functions is in [functions](functions.md). Research: [NAMED_ARGUMENTS.md](../research/NAMED_ARGUMENTS.md).

- **Default values and named arguments:**

  ```
  simulate(steps: i64, dt: f64 = 1 / 120, damping: f64 = 0.0) := ...
  simulate(1000, damping = 0.3)
  ```

- **Rule (the user's, Dec 3 2026): a default is worked out at each call that leaves it out,** as if the caller had written it: with `shoot(angle: f64 = randomAngle())`, three `shoot()` calls go three random ways. **Why:** a default means what it reads, with nothing shared between calls; Python works it out once, at definition, so all three would share one angle, and `def add(item, items=[])` famously piles items into one list across calls. Swift, Kotlin, Nim, Julia and C++ work it out per call; "once" is still a `const` used as the default ([research](../research/NAMED_ARGUMENTS.md)).
- **Rule (the user's, Dec 3 2026): a default may use any parameter to its left:** `rectangle(width: f64, height: f64 = width)`, so `rectangle(3.0)` is a 3 × 3 square. **Why:** it says what maths says, "h = w unless given", worked out at the call when `width` is known, at no cost; only the left, so the order is always clear, as in Julia. Forbidding it, as C++ and C# do, is never better: it forces a magic "not given" value checked by hand.
- **Rule (the user's, Dec 27 2026): names go by name, positions by position, and conflicts are errors.** Every argument counts as a position, named or not. A parameter given nothing takes its default, or is an error if it has none:

  ```
  f(a: i64, b: i64, c: i64) := ...
  f(1, b = 2, 3)               # 3 stands third, so it is c
  f(c = 3, 2, a = 1)           # 2 stands second, so it is b
  f(1, c = 3, 2)               # error: `2` stands in `c`'s place, but `c` is already given `3`

  draw(x: i64 = 0, y: i64 = 0, size: i64 = 1) := ...
  draw(size = 5, 10)           # 10 is y, and x its default, as in draw(size = 5, 10, x = 0)
  ```

  So a name may be left out wherever the value stands in its parameter's place, `take(3, false)` for `take(3, keepOrder = false)`, in every function alike; and `print(decimals = 2, y)` works, as every place of `print` is a value to print and `decimals` is reached only by its name.

  **Why:** one idea, with no rule on which kind may follow which: each argument says by itself where it goes, and only a contradiction is stopped. A call that clearly says what it does runs, even if it looks odd, by the user's rule of Dec 21 2026, "we don't babysit" ([errors](errors.md)). Against it: `draw(size = 5, 10)` can be misread as `x = 10`, the first one not named yet. Weighed: once one is named, every one after it is named (the user's rule from Dec 3 2026 until now, Python's), a call readable without knowing the parameters' order, but refusing `simulate(1000, dt = 0.005, 0.3)`, which has one meaning; an unnamed value after a named one only where that one stands in its own place (Kotlin, C#), stopping more misreadings, but a second rule on top; and no unnamed value past a parameter nobody gave, which catches `draw(size = 5, 10)`, but then writing out the default, `x = 0`, would make the same call legal, against "as if the caller had written it" above ([research](../research/NAMED_ARGUMENTS.md)).
- **Rule (the user's, Dec 6 2026): named arguments come in any order, worked out left to right as written:** `simulate(1000, damping = 0.3, dt = 0.005)` is `simulate(1000, dt = 0.005, damping = 0.3)`. **Why:** names free the caller from the order; Python, Kotlin, Julia and C# allow it, so people and agents write it naturally, and the matching costs nothing at run time. Swift's declared order makes every call read alike, but turns a clear call into an error ([research](../research/NAMED_ARGUMENTS.md)).
- **Rule (the user's, Dec 6 2026): a parameter without a default never follows one with a default,** as in Python: `line(start: Point = origin, stop: Point)` is an error, "`stop` has no default but follows `start`, which has one", with the help "move `stop` before `start`, or give it a default". **Why:** a left-out argument is always one at the end, so `line(p)` always fills the first parameter, as Python's readers expect. Kotlin allows it, the default then usable only by naming the later one (`line(stop = p)`, while `line(p)` is an error that surprises); Swift advises against it. Allowing it later breaks no program, so the door stays open ([research](../research/NAMED_ARGUMENTS.md)).
- **Rule (the user's, Dec 6 2026): a default leaves its parameter untyped unless a type is written;** it only fills in. With `step(x, dt = 0.01)`, `step(1.0)` is `step(1.0, 0.01)` and `step(1, 2)` makes a copy with `dt` an `i64`; `dt: f64 = 0.01` fixes the type. **Why:** one rule for every untyped parameter, following from "as if the caller had written it", and Python's behaviour: `f(n = 0)` still takes `f(2.5)`. Taking the default's type, as `dt := 0.01` does, saves copies but makes `f(2.5)` an error there, a second rule beside the untyped one.
- **Rule (the user's, Dec 9 2026): a default of a blank's type must work for every type the blank allows,** checked where it is written, as the body is: `fill[T](n: i64, value: T = 0)` is an error, "`value` is a T, but this is a whole number"; `fill[T: Numeric](…)`, with `Numeric` holding `writtenWhole -> ThisType`, is fine. When nothing else says what `T` is, the default does, as if the caller had written it: `fill(3)` makes `T` an `i64`. The same holds for a field, `x: T = 1` in `Pair[T]`. **Why:** the first line tells the truth, `[T]` meaning any `T` works, and a mistake in the default is the author's, told where they wrote it. Checking it at each call, as Swift does, needs no condition when "defaults to an `i64`" is all that's meant, but lets `fill[Text](3)` fail at someone else's call. Loosening to that later breaks no program ([research](../research/BLANK_DEFAULTS.md)).
- **The user's choice, Dec 10 2026: a left-out default that names a blank nothing in the call gives is an error at that call.** `fill[T: Whole](n: i64, value: T = (0 -> T))` with `fill(3)`: "`fill(3)` leaves out `value`, whose default needs `T`, but nothing in the call gives `T`", help "give `value` in the call, so it says what `T` is". `fill(3, 2.5)` is fine, and so is `both[T: Whole](a: T = 1, b: T = (2 -> T))`, where `a` settles `T` before `b` needs it. **Why:** it refuses only the case that can't work and keeps "as if the caller had written it" exact; refusing every blank named in a default, where written, would forbid the `both` case too.

## As built

- **Places and conflicts (Dec 27 2026, told to the user, not reviewed):**
  - Fields lent by `use` count as written, each a position: with `use motion: Body` first and `radius` second, `Ball(x = 1, 3)` makes `3` the radius, and `Ball(x = 1, mass = 2, 3)` is "`3` stands in place 3, but `Ball` has 2 fields", its help `radius = 3`.
  - A method's positions start in its brackets, `self` being no argument there.
  - A conflict's help names the one parameter nothing goes to, "name the one it is for: `y = 10`", or each when there are several.
  - A default left out is worked out after the arguments given, whatever its place.
- **The user's choice, Dec 30 2026: a left-out default naming a list looks at it,** as if the caller had written it. Not built yet, in phase 7:

  ```
  compare(xs, base = xs) := print(xs, base)
  compare(speeds)            # as compare(speeds, speeds): both look at speeds, nothing is copied
  ```

  Where `xs` is `mut` it stays an error, as `compare(speeds, speeds)` is. **Why:** it is what "as if the caller had written it" says. Weighed: the error for good, which goes against that rule and forces a copy.
- **Until then a default can't take a list from another parameter** (Dec 30 2026, told to the user, not reviewed): `show(x, p = x)`, left out where `x` is a list or holds one, is "`show` still needs `x` itself, so a default can't take it", with the fix `x.copy()`, as for [a struct's fields](memory.md). `x.copy()` works for a number too, so a `T` may be either.
- **Where names can't be used:** a method an interface asks for, as each struct names its own ([interfaces](interfaces.md)); the maths functions; and a function called through a variable, not built yet.
- **A function may take any number of the same thing, one by one or as a list** (the user's choice, Dec 30 2026, for `plot`): `plot(a)`, `plot(a, b)` and `plot(curves)` all fit one function, and a program's own functions can do the same. Not built yet. **Why:** one curve and several are then both written the plain way ([plotting](plotting.md)). Still open: how such a function is written ([research](../research/ONE_OR_A_LIST.md)), and what a list means where a list could itself be one of the things, as in `print(xs)`.
