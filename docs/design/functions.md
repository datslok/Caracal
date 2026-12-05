# Functions

Part of [Caracal's design](../DESIGN.md). Every decision here is the user's, made on Dec 1 2026 unless a section says otherwise.

## Functions, written like maths

**Rule (the user's): every definition uses `:=`,** functions included. There is no `fn` or `def`.

```
kineticEnergy(mass: f64, speed: f64) := 0.5 * mass * speed^2

periodEstimate(length: f64, amplitude: f64) -> f64 :=
    smallAngle := 2 * pi * sqrt(length / g)
    return smallAngle * (1 + amplitude^2 / 16)

resetWorld() :=
    particles.clear()
```

**Rule (the user's, Dec 2 2026): functions may be used above where they are defined,** so a file reads top-down, `main` first and the details below. The compiler reads every function's first line, then the bodies (as Rust, Zig and Swift do); the cost is one quick pass at compile time, none at run time. Local variables stay top to bottom: `x := …` comes before `x` is used.

**Rule (the user's, Dec 3 2026, replacing Dec 2's "a function that calls itself writes its return type"): a `return` above a function's call to itself settles its type,** so recursion needs no types written, the base case first, as maths defines F₀, F₁, then Fₙ:

```
fib(n) :=
    if n < 2: return n                 # settles it: fib gives what n is
    return fib(n - 1) + fib(n - 2)     # fib(10) is an i64, fib(10.0) an f64
```

**A written number returned above settles it too, as the type it takes anywhere** (the user's choice, Dec 5 2026): `1` an i64, `1.0` an f64, so `fact(n)` with `if n < 2: return 1` works for `fact(5)`, while `fact(5.0)` is an error, "`fact` returns an i64 on line 2 but an f64 on line 3", fixed by `return 1.0` or `-> f64`. **Why:** the base case `return 0` or `return 1` is maths' usual recursion and needs no type written; C++ deduces `int` from `return 1` alike. Only a return with a type of its own settling it would make every such function write `-> i64`.

A call to itself before any `return` (a one-liner calling itself among them), or a loop of functions calling each other with none settled, is an error giving the exact fix:

```
error: `fib` calls itself before any `return` says what it gives, so write its return type after `->`
 --> fib.car:1:1
help: fib(n: i64) -> i64 :=
```

**Why:** the common shape just works, in one pass, predictably: C++'s rule, "once a non-discarded return statement has been seen in a function … the return type deduced from that statement can be used in the rest of the function", with this very example in its standard ([research](../research/NUMBER_RULES.md)). Always writing `-> T` left a hole in untyped functions right where maths code lives; Julia's guessing until the types settle compiles slower, explains failures badly, and ends in a catch-all type Caracal hasn't got.

- **A one-line body is a value or one instruction:** `square(x) := x * x` gives a value; `fall(ball: mut, dt) := ball.velocity.y -= 9.81 * dt` does something and gives nothing ([syntax](syntax.md), the user's choice, Dec 2 2026).
- **`-> f64` is the return type.** One-liners usually leave it out; the compiler infers it.
- **Rule (the user's, Dec 2 2026): a block body's return type is worked out from its `return`s too,** so `-> T` is written only by choice or when the function calls itself. Every `return` gives the same type, a written number taking the type it meets; a clash names both lines, "`half` returns an i64 on line 3 but an f64 on line 4". A block with no `return` of a value gives nothing. **Why:** one rule for one-liners and blocks, and the only one that fits untyped parameters, where `twice(x)` gives an i64 for `twice(3)` and an f64 for `twice(2.5)`, so no one type could be written. C++'s `auto`, Nim and Julia work it out; Kotlin, Rust, Swift and Zig make a block write it ([research](../research/CHECKER.md)).
- **`name(…) :=` always defines,** even with no parameters, so a definition is never mistaken for a call.
- **A parameter's type may be left out,** as in Python:

  ```
  double(x) := 2 * x

  double(2.5)          # works on a decimal
  double(Vec3(1, 2, 3))  # on a vector
  double(heights)      # on a whole array
  ```

  Caracal works out what `x` is at each place the function is used, and makes a fast version for each kind it's used with, so leaving types off costs no speed. Inside one call nothing changes type. A wrong use (`double("cat")`) is caught before the program runs, and the message names the call it came from. This is generics done silently; writing an explicit blank (`biggest[T](a: T, b: T)`, "a and b are the same kind") is for when you want to say more. Julia and C++'s `auto` parameters work this way.
- **Rule (the user's, Dec 5 2026): a function nothing calls yet still has its names checked;** its types are checked per call. In `double(x) := 2 * x + offest` with no call, `offest` is an unknown name at once, as is a script variable used inside or a wrong argument count to another function; what depends on `x`'s type waits for a call. **Every other mistake not built on an untyped parameter shows at once too** (the user's choice, Dec 5 2026): `n: u8 = 300` in the same uncalled body is reported now, as C++ reports what doesn't depend on the type. The body is checked once with each untyped parameter taken as already reported; nothing of it joins the program and its calls make no copies. A function with every type written is checked in full, called or not. **Why:** a typo shows while the helper is being written, not on the day it's first called; it costs one quick pass per function, not per copy. C++ and Nim check names this way; Zig checks nothing uncalled and its users complain ([research](../research/UNTYPED_PARAMETERS.md)).
- **Rule (the user's, Dec 5 2026): an error inside a copy points at the line that fails, with a note naming the call that made the copy:**

  ```
  double(x) := 2 * x          # line 1
  print(double("cat"))        # line 7

  error: can't multiply a number by text     → line 1
  note: x is text in this copy, made by the call on line 7
  ```

  **Each note shows its call as a message shows its line** (the user's choice, Dec 5 2026): a ` --> ` line, the call's line of code and the call underlined, one note per call. **Why:** someone learning sees the call without hunting for line 7, and an agent reads the code it passed without opening the file again; the ` --> ` line still jumps there. One `-->` line a call (the run-time stack's shape) was shorter, but bare places are cryptic to a learner; about 5 lines a call is long only in chains, which the limit of 10 bounds ([errors](errors.md)).

  A chain of calls (`f` calls `g` calls `double`) lists every call; past 10, the 5 nearest and the 5 furthest, the limit a setting. **Why:** both lines are shown either way, only which comes first differs; the failing line is the plain fact, and the right first stop when the body is the bug. When the call is the bug in a library, `x: Numeric` already moves the error to the caller's line. GCC, Clang and Rust lead with the failing line; GCC and Clang cap the chain at 10, Clang keeping 5 and 5 ([research](../research/UNTYPED_PARAMETERS.md)).
- **Rule (the user's, Dec 5 2026): copies failing at the same line with the same words give one message,** its note listing every call; different words stay separate messages. `n: u8 = 300` inside `f(x)`, called as `f(1)` and `f(2.5)`, is one error; `double("cat")` and `double(1 < 2)` give two at `2 * x`, "by text" and "by true or false", each naming its call. **Why:** a mistake that doesn't depend on the type is told once, while different words usually mean different fixes; each message keeps the usual one-fact shape, easy to test.
- **Rule (the user's, Dec 5 2026): copies asking for new copies stop at 128 deep,** a setting: `grow(x) := grow((x, x))` is an error, "`grow` keeps asking for a bigger copy of itself: 128 deep", at the growing call, its notes the usual ten. **Why:** a copy per type with no run-time fallback, as C++ and Rust, needs a limit; Rust's 128 catches a mistake fast with a short error, and no real program nests a tuple that deep; Clang's 1024 would run 8× longer first. The checker keeps its own stack, so neither risks the compiler's ([research](../research/TUPLES.md)).
- **Rule (the user's, Dec 1 2026): a public function in a project says what each parameter accepts;** leaving it out is a warning, like a missing `raises`. Scripts, notebooks and `private` helpers stay free. An interface can stand where a type goes, so the usual way is short:

  ```
  double(x: Numeric) := 2 * x     # "x is something numeric"
  ```

  It's still a fast version per kind, and the answer's type is still worked out. `double("cat")` now gets its error at the caller's line ("Text isn't Numeric"), not inside `double`'s file. The `[T]` form is only for saying two things are the same kind. `Numeric` is an example name; the standard interfaces come with the standard library. **Why:** with nothing said, a wrong use is only found by trying, so the error lands inside another file, and a module can't be checked on its own. Nim's next compiler checks generic code up front, and Zig's and Odin's users report the same pain ([Julia and Nim](../research/COMPARE_JULIA_NIM.md), [Odin, Jai and Zig](../research/COMPARE_ODIN_JAI_ZIG.md)).
- **Rule (the user's): a condition on a blank goes inside its brackets with `:`, or in a `where` at the end:**

  ```
  biggest[T: Ordered](a: T, b: T) := a if a > b else b
  totalArea[S: HasArea](shapes: List[S]) := sum(s.area() for s in shapes)
  biggest[T](a: T, b: T) where T: Ordered := a if a > b else b
  ```

  The condition is an [interface](structs.md), "what the type can do"; `biggest(cat1, cat2)` is an error if cats can't be compared. Both ways mean the same, so pick whichever reads cleaner: brackets for one short condition, `where` when there are many. **Why:** `:` already means "is of type", so `T: Ordered` reads "T is something ordered", like maths' x ∈ S, as in Python 3.12, Rust and Swift; `where` reads like maths' "…where T is ordered" and keeps a long list out of the name, as in Rust and Swift.
- **Default values and named arguments:**

  ```
  simulate(steps: i64, dt: f64 = 1 / 120, damping: f64 = 0.0) := ...
  simulate(1000, damping = 0.3)
  ```

- **Rule (the user's, Dec 3 2026): a default is worked out at each call that leaves it out,** as if the caller had written it: with `shoot(angle: f64 = randomAngle())`, three `shoot()` calls go three random ways. **Why:** a default means what it reads, with nothing shared between calls; Python works it out once, at definition, so all three would share one angle, and `def add(item, items=[])` famously piles items into one list across calls. Swift, Kotlin, Nim, Julia and C++ work it out per call; "once" is still a `const` used as the default ([research](../research/NUMBER_RULES.md)).
- **Rule (the user's, Dec 3 2026): a default may use any parameter to its left:** `rectangle(width: f64, height: f64 = width)`, so `rectangle(3.0)` is a 3 × 3 square. **Why:** it says what maths says, "h = w unless given", worked out at the call when `width` is known, at no cost; only the left, so the order is always clear, as in Julia. Forbidding it, as C++ and C# do, is never better: it forces a magic "not given" value checked by hand.
- **Rule (the user's, Dec 3 2026): once an argument is named, every one after it is named,** as in Python: `simulate(1000, dt = 0.005, damping = 0.3)`; `simulate(1000, dt = 0.005, 0.3)` is an error, "name this one too: `damping = 0.3`". **Why:** every unnamed value stays in its own place counted from the left, the rule Python's readers know. Kotlin lets an unnamed one follow a named one in its own place, a subtler rule that breaks when an argument moves; Nim's any order, gaps filled, makes a reader count gaps ([research](../research/NUMBER_RULES.md)).

- **Rule (the user's): several values come back as a tuple, whose parts may have names:**

  ```
  bounds(xs) := (min(xs), max(xs))
  low, high := bounds(heights)                    # the caller unpacks, choosing names

  bounds(xs) := (low := min(xs), high := max(xs)) # or names its parts
  r := bounds(heights)
  r.low

  bounds(xs) -> (low: f64, high: f64) := (min(xs), max(xs))   # types spelled out, if wanted
  ```

  **Rule (the user's, Dec 5 2026): a part's name is written with `:=`, and printed so:** `print(r)` shows `(low := 2.0, high := 9.5)`. **Why:** the name is made right there, so it is defined, and `:=` defines; a named argument, `simulate(1000, damping = 0.3)`, keeps `=` because it fills a parameter that already exists, as `Particle(mass = 1.0)` fills a declared field. Printing as written lets it be pasted back. Against it: Python's walrus `(low := 2.0)` makes a variable, so a later `low` is an error naming `r.low`; Julia's `=` and Swift's and Nim's printed `:` were weighed ([research](../research/TUPLES.md)). `(low, high)` from two local variables is an unnamed pair, so a function's inside names never leak out. Types are never required. **Why:** `(a, b)` is maths' ordered pair and Python's tuple, it costs nothing (the values come straight back), and names make a result explain itself without declaring a struct, as in Swift.
- **Rule (the user's, Dec 3 2026): a tuple's names are part of its type,** in their order. With `point := (x := 1.0, y := 2.0)`, `moved: (y: f64, x: f64) = point` is an error, "x and y are swapped"; an unnamed tuple fits a named one in order, `p: (x: f64, y: f64) = (1.0, 2.0)`, the names just being given; unpacking goes by position, `a, b := point`. **Why:** in maths (x, y) and (y, x) are different points, and swapped coordinates are a classic silent bug in physics code; names that are only labels would let `moved.y` quietly be x. Swift, Nim and Julia make names part of the type ([research](../research/NUMBER_RULES.md)).
- **Rule (the user's, Dec 5 2026): a part of a tuple in a variable changes as the variable does:** `r.low = 1.0`, `r[1] += 0.5`, `pair[1][0] = 5`; its type stays, and `s := r` made before keeps its own value. **Why:** a variable can change and the tuple is a value in it, as a struct's field will be (`p.x = 3.0`); otherwise the whole tuple is rebuilt, `r = (low := 1.0, high := r.high)`, longer and easy to get wrong. Python fixes its tuples because its variables share one value, so a change would show through every name; Caracal copies values, so that reason doesn't hold. Swift and Rust allow it too.
- **Rule (the user's, Dec 5 2026): every part of a tuple is named, or none is:** `(1, high := 2)` is an error at the `1`, "name every part of a tuple or none: this part has no name". **Why:** a tuple either explains itself or doesn't, and its type reads cleanly, `(low: f64, high: f64)` or `(f64, f64)`, as Julia's and Python's named tuples require. Swift allows a mix, `(i64, high: i64)`, naming only the part that needs it, but leaves results half explained, `r[0]` beside `r.high`; allowing it later breaks no program.
- **Rule (the user's, Dec 5 2026): a tuple has two or more parts, and may hold tuples:** `(5)` is just 5 in brackets, `(5,)` and `()` are errors; `pair := (1, (2.5, 3.5))` unpacks nested, `a, (b, c) := pair`, and `pair[1][0]` is 2.5. **Why:** Python's `t = 5,` is silently a tuple and `(5,)` is easily misread as `(5)`, while a one-part tuple is just its value, as in Swift; "no value" needs no spelling, as a function that gives none simply doesn't return one. Nesting is in every language studied, nested unpacking in all but C++. Allowing one part or none later breaks no program ([research](../research/TUPLES.md)).
- **Rule (the user's, Dec 5 2026): tuples compare with `==` and `!=` only, for now:** part by part, numbers by true value, so `(1, 2) == (1.0, 2.0)`; swapped names or another count are errors while compiling. `<` is an error until sorting and arrays come, then decided between dictionary order, `(1, 5) < (2, 0)` as every language studied, and every part smaller, maths' product order, which leaves `(1, 5)` and `(2, 0)` neither smaller nor larger, can't sort, and differs from Python silently; numpy writes it `all(p < q)`. **Why:** nothing sorts yet, so `<` has no use to weigh; allowing it later breaks no program ([research](../research/TUPLES.md)).
- **Rule (the user's, Dec 5 2026): `=` may change several variables at once, the whole right side worked out first:** `a, b = b, a` swaps; `x, v = x + v * dt, v - k * x * dt` takes both from the old `x` and `v`. `a, b += 1, 2` is an error, as in Rust; allowing it later breaks no program. **Why:** swaps and simultaneous updates read like maths, and two lines in a row would silently use the new `x`, a classic simulation bug; Python, Go, Rust, Swift and Julia allow it. Which `i` picks the slot in `i, x[i] = 1, 2` (Python and Go differ) waits for lists ([research](../research/TUPLES.md)).
- **Rule (the user's, Dec 5 2026): a part is read by its name or by its position written as a number,** counting from 0: `r.low`, `r[0]`, named or not. `r[i]` with a variable is an error, "a tuple's part needs its number written here, like `r[0]`", and `r[2]` on a pair is one while compiling, "`r` has 2 parts, `r[0]` and `r[1]`". **Why:** reading one value shouldn't need a line of unpacking, and `[0]` is Python's habit; the number is written because parts may differ in type, `(3, 2.5)`, and every type is settled before the program runs, as in Nim, Zig, Rust and Swift. A variable when all parts share a type (Julia) was left out for now: looping over same-typed numbers is what lists and vectors are for, and allowing it later breaks no program. Unpacking only, with no positions, was weighed: one way, but a line per read ([research](../research/TUPLES.md)).
- **A function is a value.** `square(x: f64) := x^2` means the same as giving `square` an unnamed function. Unnamed functions are passed straight in, such as `integrate(x => exp(-x^2), 0 .. 10)`. They use `=>`, "maps to" (x ↦ x²); `->` belongs to types.

## `mut` on parameters

```
step(particles: mut List[Particle], dt: f64) :=
    for p in mut particles:
        p.position += p.velocity * dt
```

A function may change what it's given only if the parameter says `mut`. You can't see inside a function you call, so this is the one place where a "may change" mark really protects you, and ownership needs it to keep borrows safe.

A call never copies its arguments: a parameter is a temporary second name for the caller's own value, which is how `step` moves *your* particles. Without `mut` the function may only look, so `summarize(data)` is guaranteed to leave `data` as it was (in Python a helper can quietly sort your list).

**Rule (the user's, Dec 1 2026): something passed as `mut` can't also arrive through another parameter of the same call.** Looking is safe to share; changing is safe only alone:

```
multiply(a: Matrix, b: Matrix, result: mut Matrix) := ...
multiply(m, m, m)            # error: m is changed through result while read through a
m2 := multiply(m, m)         # fine
collide(ps[i], ps[j])        # both mut: checked while running, stops if i == j
update(world.particles, world.forces)   # different fields never overlap: fine
```

An error when the compiler can see it; a stop with a message while running when it can't, as with two elements of one list. **Why:** `multiply(m, m, m)` would overwrite entries of `m` it still has to read, a wrong answer with no error. Knowing a changed value never overlaps anything else also lets the compiler optimise as Fortran does *(from memory)*, with none of numpy's run-time overlap checks and hidden copies *(from memory)*. Swift enforces the same rule *(from memory)*.
