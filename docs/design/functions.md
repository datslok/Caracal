# Functions

Part of [Caracal's design](../DESIGN.md). Every decision here is the user's, made on Dec 1 2026 unless a section says otherwise.

## Functions, written like maths

**Rule (the user's): every definition uses `:=`,** functions included. There is no `fn` or `def`.

```
kineticEnergy(mass: f64, speed: f64) := 0.5 * mass * speed^2

periodEstimate(length: f64, amplitude: f64) -> f64 :=
    smallAngle := 2 * pi * sqrt(length / g)
    return smallAngle * (1 + amplitude^2 / 16)

resetWorld(mut particles) :=
    particles.clear()
```

**Rule (the user's, Dec 2 2026): functions may be used above where they are defined,** so a file reads top-down, `main` first and the details below. The compiler reads every function's first line, then the bodies (as Rust, Zig and Swift do); the cost is one quick pass at compile time, none at run time. Local variables stay top to bottom: `x := …` comes before `x` is used.

**Rule (the user's, Dec 3 2026, replacing Dec 2's "a function that calls itself writes its return type"): a `return` above a function's call to itself settles its type,** so recursion needs no types written, the base case first, as maths defines F₀, F₁, then Fₙ:

```
fib(n) :=
    if n < 2 then return n                 # settles it: fib gives what n is
    return fib(n - 1) + fib(n - 2)     # fib(10) is an i64, fib(10.0) an f64
```

**A written number returned above settles it too, as the type it takes anywhere** (the user's choice, Dec 5 2026): `1` an i64, `1.0` an f64, so `fact(n)` with `if n < 2 then return 1` works for `fact(5)`, while `fact(5.0)` is an error, "`fact` returns an i64 on line 2 but an f64 on line 3", fixed by `return 1.0` or `-> f64`. **Why:** the base case `return 0` or `return 1` is maths' usual recursion and needs no type written; C++ deduces `int` from `return 1` alike. Only a return with a type of its own settling it would make every such function write `-> i64`.

A call to itself before any `return` (a one-liner calling itself among them), or a loop of functions calling each other with none settled, is an error giving the exact fix:

```
error: `fib` calls itself before any `return` says what it gives, so write its return type after `->`
 --> fib.car:1:1
help: fib(n: i64) -> i64 :=
```

**The help's return type comes from the `return`s below the call** (the user's choice, Dec 6 2026): the body is checked to its end first, so `x := fib(n - 1)` above `if n < 2 then return n` gives `-> i64`. Untyped parameters take the types of the copy that failed. When no `return` says what it gives (`forever(n) := forever(n)`), the help says so and leaves the type out: "write what it gives after `->`: forever(n: i64) -> ... :=". **Why:** an honest half fix beats a guessed full one, which would look just as sure when wrong; Rust's help for `fn f() -> _` likewise suggests the type the body gives *(from memory)*.

**A second help names the base case to move up** (the user's choice, Dec 6 2026): when a `return` inside an `if` or a loop sits below the call, "or move the base case, with its `return` on line 4, above the call". A `return` at the body's own level gets none: above the call, the call would never run. **Why:** moving the base case up is the usual shape of recursion and needs no types written; it teaches that shape where the mistake is made.

**Why:** the common shape just works, in one pass, predictably: C++'s rule, "once a non-discarded return statement has been seen in a function … the return type deduced from that statement can be used in the rest of the function", with this very example in its standard ([research](../research/NUMBER_RULES.md)). Always writing `-> T` left a hole in untyped functions right where maths code lives; Julia's guessing until the types settle compiles slower, explains failures badly, and ends in a catch-all type Caracal hasn't got.

- **A one-line body is a value or one instruction:** `square(x) := x * x` gives a value; `fall(mut ball, dt) := ball.velocity.y -= 9.81 * dt` does something and gives nothing ([syntax](syntax.md), the user's choice, Dec 2 2026).
- **`-> f64` is the return type.** One-liners usually leave it out; the compiler infers it. A body that is just one value may stand below the `:=`, without `return` ([lines](lines.md)).
- **The user's choice, Dec 16 2026: `-> nothing` may be written on a first line, or left out,** as `-> f64` may; in an interface's line too:

  ```
  greet() -> nothing :=
      print(42)
      return 3            # error: `greet` returns nothing, but this is a whole number
  ```

  **Why:** it's a promise that is checked, and refusing it would be an exception beside `-> f64`. Rust, Kotlin, Python and Mojo allow both. Weighed: one way to write it only ([research](../research/BLANKS_IN_FUNCTION_TYPES.md)).
- **The user's choice, Dec 16 2026: under `-> nothing`, a one-line body that is a call drops its answer,** as on a line of its own:

  ```
  start(fuel: f64) -> nothing := launch(fuel)    # launch gives an f64, dropped
  twice(x: f64) -> nothing := 2 * x              # error: `twice` returns nothing, but this is an f64
  ```

  `return launch(fuel)` there is still an error: `return` gives a value back. **Why:** whoever writes `-> nothing` asked for it, and a call's answer is then dropped everywhere nothing is asked: on a line, in a [function given](function-values.md), and here. C# does the same. Weighed: an error, which tells a wrong `-> nothing` where it is written ([research](../research/BLANKS_IN_FUNCTION_TYPES.md)).
- **A block giving nothing may call itself with no type written** (the user's go, Dec 16 2026, following the rule below): with no `return` of a value in it, it gives nothing, whatever it calls. `countdown(n: i64) :=` with `print(n)` and `if n > 1 then countdown(n - 1)` below runs. One on a single line, `down(n: i64) := if n > 0 then down(n - 1) else print(n)`, writes `-> nothing`.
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

  error: `*` takes numbers, but this is text     → line 1
  note: x is text in this copy, made by the call     → line 7
  ```

  **Each note shows its call as a message shows its line** (the user's choice, Dec 5 2026): a ` --> ` line, the call's line of code and the call underlined, one note per call. **Why:** someone learning sees the call without hunting for line 7, and an agent reads the code it passed without opening the file again; the ` --> ` line still jumps there. One `-->` line a call (the run-time stack's shape) was shorter, but bare places are cryptic to a learner; about 5 lines a call is long only in chains, which the limit of 10 bounds ([errors](errors.md)).

  A chain of calls (`f` calls `g` calls `double`) lists every call; past 10, the 5 nearest and the 5 furthest, the limit a setting. **Why:** both lines are shown either way, only which comes first differs; the failing line is the plain fact, and the right first stop when the body is the bug. When the call is the bug in a library, `x: Numeric` already moves the error to the caller's line. GCC, Clang and Rust lead with the failing line; GCC and Clang cap the chain at 10, Clang keeping 5 and 5 ([research](../research/UNTYPED_PARAMETERS.md)).
- **Rule (the user's, Dec 5 2026): copies failing at the same line with the same words give one message,** its note listing every call; different words stay separate messages. `n: u8 = 300` inside `f(x)`, called as `f(1)` and `f(2.5)`, is one error; `double("cat")` and `double(1 < 2)` give two at `2 * x`, "this is text" and "this is a bool", each naming its call. **Why:** a mistake that doesn't depend on the type is told once, while different words usually mean different fixes; each message keeps the usual one-fact shape, easy to test.
- **Rule (the user's, Dec 5 2026): copies asking for new copies stop at 128 deep,** a setting: `grow(x) := grow((x, x))` is an error, "`grow` keeps asking for a bigger copy of itself: 128 deep", at the growing call, its notes the usual ten. **Why:** a copy per type with no run-time fallback, as C++ and Rust, needs a limit; Rust's 128 catches a mistake fast with a short error, and no real program nests a tuple that deep; Clang's 1024 would run 8× longer first. The checker keeps its own stack, so neither risks the compiler's ([research](../research/TUPLES.md)).
- **Rule (the user's, Dec 6 2026): a type in a message writes tuples nested past 3 deep as `…`,** brackets kept, the depth a setting: `grow`'s notes say "x is a tuple (((…, …), (…, …)), ((…, …), (…, …))) in this copy", where its 2¹²⁸ parts couldn't be written. **Why:** the brackets balance and the shape shows, while ordinary types never reach that depth; Rust shortens alike, `Cons<Cons<…>>` *(from memory)*. Cutting at about 80 characters was weighed: one line always, but unclosed brackets hide the shape. Leaving types out of the notes was left out: shorter only here, and every ordinary error in a copy would lose "x is an i64".
- **Rule (the user's, Dec 1 2026): a public function in a project says what each parameter accepts;** leaving it out is a warning, like a missing `raises`. Scripts, notebooks and `private` helpers stay free. An interface can stand where a type goes, so the usual way is short:

  ```
  double(x: Numeric) := 2 * x     # "x is something numeric"
  ```

  It's still a fast version per kind, and the answer's type is still worked out. `double("cat")` now gets its error at the caller's line ("Text doesn't implement `Numeric`"), not inside `double`'s file. The `[T]` form is only for saying two things are the same kind. `Numeric` is an example name; the standard interfaces come with the standard library, but for `Ordered`, built in ([interfaces](interfaces.md)). **Why:** with nothing said, a wrong use is only found by trying, so the error lands inside another file, and a module can't be checked on its own. Nim's next compiler checks generic code up front, and Zig's and Odin's users report the same pain ([Julia and Nim](../research/COMPARE_JULIA_NIM.md), [Odin, Jai and Zig](../research/COMPARE_ODIN_JAI_ZIG.md)).
- **Rule (the user's): a condition on a blank goes inside its brackets with `:`, or in a `where` at the end:**

  ```
  biggest[T: Ordered](a: T, b: T) := if a > b then a else b
  totalArea[S: HasArea](shapes: List[S]) := sum(s.area() for s in shapes)
  biggest[T](a: T, b: T) where T: Ordered := if a > b then a else b
  ```

  The condition is an [interface](structs.md), "what the type can do"; `biggest(cat1, cat2)` is an error if cats can't be compared. Both ways mean the same, so pick whichever reads cleaner: brackets for one short condition, `where` when there are many. **Why:** `:` already means "is of type", so `T: Ordered` reads "T is something ordered", like maths' x ∈ S, as in Python 3.12, Rust and Swift; `where` reads like maths' "…where T is ordered" and keeps a long list out of the name, as in Rust and Swift.
- **A written number too big for the type it meets is an error at the call that brings the type** (the user's choice, Dec 8 2026): `scale(x: Numeric) := 300 * x` is fine, and `scale(small)` with a `u8` is "300 doesn't fit a u8", with a note at the call. **Why:** it doesn't fail because a `u8` isn't numeric but because it isn't big enough, as for anything too big for what holds it (the user's reason). Weighed: an error in `scale` itself (Go), its first line then always true, but an `i8` stops at 127, so `1000 * x` could never be written ([research](../research/GENERICS.md)).
- **A whole number and a decimal for one `T` make it the decimal's type** (following the user's rule in [numbers](numbers.md), Dec 8 2026): `biggest(1, 2.5)` and `biggest(n, 2.5)` are an `f64`.
- **Default values and named arguments,** `simulate(1000, damping = 0.3)`: [arguments](arguments.md).

- **Rule (the user's): several values come back as a tuple, whose parts may have names:**

  ```
  bounds(xs) := (min(xs), max(xs))
  low, high := bounds(heights)                    # the caller unpacks, choosing names

  bounds(xs) := (low := min(xs), high := max(xs)) # or names its parts
  r := bounds(heights)
  r.low

  bounds(xs) -> (low: f64, high: f64) := (min(xs), max(xs))   # types spelled out, if wanted
  ```

  A tuple's own rules, writing, reading, changing, comparing and unpacking one: [tuples](tuples.md).
- **A function is a value,** and may go unnamed, `integrate(x => exp(-x^2), 0 .. 10)`: [functions as values](function-values.md).

What a function may do with what it is given, look, change it (`mut`) or keep it (`keep`): [parameters](parameters.md).
