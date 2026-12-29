# Functions as values

Part of [Caracal's design](../DESIGN.md). Handing a [function](functions.md) to another function, or keeping it in a variable. Research, and what is still open: [FUNCTION_VALUES.md](../research/FUNCTION_VALUES.md).

- **A function is a value** (the user's choice, Dec 1 2026). An unnamed one is passed straight in, such as `integrate(x => exp(-x^2), 0 .. 10)`. It uses `=>`, "maps to" (x ↦ x²); `->` belongs to types. `square(x: f64) := x^2` means the same as giving `square` an unnamed function, but for the script's variables (below).
- **Rule (the user's, Dec 8 2026): a variable used inside an unnamed function has the value it had when the function was made,** and a warning tells when it changed since:

  ```
  k := 2.0
  scale := x => k * x     # scale is x ↦ 2x from here on
  k = 10.0                # fine: k itself is an ordinary variable
  print(scale(1.0))       # 2.0, with a warning: `k` changed after `scale` was made
  ```

  The warning comes where the compiler can see both the change and a later use of the function; its help is to make the function after the change instead, or to give it `k` as an input, `(x, k) => k * x`. **Why:** it's the maths meaning, and what a number does already: after `y := k * 3`, changing `k` leaves `y` alone. The function carries its own `k`, so it can be returned or stored, and functions made in a loop each keep their own round's value; Python's and Go's all saw the last one, a common bug. Weighed: the variable itself, Python's way. One change of `k` then reaches every function using it and `x => total += x` can work, but a line far away changes what `scale` does, and `scale` can't outlive `k`.
  - **It can't change a variable outside itself:** `x => total += x` is an error. Allowing it later breaks no program.
  - **A big value is never copied for it** ([memory](memory.md)): `total(i => heights[i])` will look at `heights` during the call (phase 6; not built yet). What a kept one does with a list is still open.
  - **An unnamed function sees a script's variables, a named one only its `const`s** ([syntax](syntax.md)): the unnamed one is made at its own line, when they are set; a named one may be called above it.
- **Rule (the user's, Dec 8 2026): an unnamed function's body is one value, never a block.** A longer one gets a name, and a short `=>` fills in the rest:

  ```
  damped(t, k, ω) :=
      decay := exp(-k * t)
      return decay * cos(ω * t)

  integrate(t => damped(t, k, ω), 0 .. 10)
  ```

  **Why:** there is one way to write a long function, and its first line shows all it depends on, maths' f(t; k, ω); calls stay short. Weighed: a block too, `damped := t =>` with lines below. `k` and `ω` come along unwritten, handy for an app's "when clicked, do this", but two ways to write a long function look almost the same and see different variables. Allowing it later breaks no program; to look at again with ClowderOS's apps.
- **How one is written** (told to the user, Dec 8 2026; it follows from maths): everything after `=>` belongs to the function, so `x => x^2 + 1` is x ↦ (x² + 1); several inputs go in brackets, `(x, y) => x + y`, and none is `() => 4`. `f(x, y => x + y)` passes `x` and a function of `y`.
- **Rule (the user's, Dec 8 2026): a function's type is written as in maths, f: ℝ → ℝ,** several inputs in brackets. It is only for saying more; `integrate(f, a, b)` needs no types:

  ```
  integrate(f: f64 -> f64, a: f64, b: f64) -> f64 :=
  plot3d(f: (f64, f64) -> f64) :=
  ```

  **Why:** it's the notation on paper, and it matches `x => x^2`, where one input needs no brackets either. Weighed: brackets always, Swift's `(f64) -> f64`. One shape, looking like the call `f(x)`, but the brackets do nothing and maths doesn't write them. The con of no brackets, two arrows on one line, is small: `f`'s own always sits inside the function's brackets.

- **The user's choice, Dec 15 2026: a function's type says `-> nothing` for one that gives nothing back, and `()` for no inputs:**

  ```
  callOnAll(xs: List[f64], f: f64 -> nothing) :=
      for x in xs do f(x)

  onClick(f: () -> nothing) := f()
  ```

  The arrow reads "gives back", and an arrow in a type means it's a function. `nothing` becomes a keyword. **Why:** it reads aloud as what it means and the messages already say "`show` gives nothing"; `()` is what `sayHi()`, its call and `() => 4` write for no inputs. Python's `Callable[[int], None]` and Kotlin's `(Int) -> Unit` write the result too. Weighed: `f64 -> ()`, no new word, but `() -> ()` is hard to read; `nothing -> nothing`, no empty brackets, but unlike the function given and readable as one input called nothing; a word in front, `f: function(f64)`, or the call's shape, `f(f64)`, where no `->` means nothing, but neither is maths' f: ℝ → ℝ. Left out: an empty side, `f64 ->` or `-> f64`, as a forgotten type would mean something ([research](../research/BLANKS_IN_FUNCTION_TYPES.md)).

- **The user's choice, Dec 15 2026: a function that gives an answer may be given where `nothing` is asked, its answer dropped,** as on a line of its own:

  ```
  launch(fuel: f64) -> f64 :=
      print(fuel)
      return fuel - 1

  launch(10.0)                  # the answer, 9.0, is dropped
  callOnAll([10.0, 20.0], launch)    # the same
  callOnAll(xs, x => launch(x))      # fine: a call
  callOnAll(xs, x => x * 2)          # error: works out a value and does nothing with it
  ```

  **Why:** what may be written as a line may be given too, one rule, and `2 * 3` on a line is an error already; TypeScript, Kotlin, C++ and Scala allow it. The con: `callOnAll(xs, square)`, where a list of squares was meant, runs and does nothing. Weighed: refusing it, as Go does, which catches that and is loosenable later, but `launch` then needs a function of its own around it ([research](../research/BLANKS_IN_FUNCTION_TYPES.md)).

- **The user's choice, Dec 11 2026: a blank in a function's type may stand for "nothing".** With

  ```
  timeIt[T](f: () -> T) -> T :=
      start := now()
      result := f()
      print(now() - start)
      return result
  ```

  `timeIt(() => fib(30))` makes `T` an `i64`, and `timeIt(greet)`, where `greet` gives nothing, makes `T` nothing: `result` holds nothing, costing no room and no work, and `timeIt` gives nothing. An interface still refuses it at the call: with `[T: Adds]`, "`greet` gives nothing, which can't be added". **Why:** one `timeIt`, `repeat` or `retry` serves every function, as in Rust, Swift and Kotlin, and a body is still checked where it's written, since a bare `T` is only held, passed and returned. Weighed: refusing it, stricter and loosenable later, but nothing could be written once for both kinds; C++'s `void`, which isn't a value, makes libraries write each twice ([research](../research/BLANKS_IN_FUNCTION_TYPES.md)).

- **The user's choice, Dec 11 2026: unnamed functions are checked after a call's other arguments,** so one may come before what settles its `T`: with `apply[T](f: T -> T, x: T) := f(x)`, `apply(x => x * 2, 3)` reads the `3` first, making `T` an `i64`, then checks `x => x * 2` with `x` an `i64`. Two unnamed functions each needing the other's `T`, as in `compose(x => f(x), y => g(y))` with nothing else saying what the types are, stay an error. **Why:** a function's parameters go in the order that reads best, `apply(f, x)`, and no caller hits a wall for it; Rust, TypeScript, Kotlin and C# do the same. Weighed: strictly left to right, as named arguments and defaults are, one plain rule and loosenable later, but then the parameters' order decides what callers may write ([research](../research/BLANKS_IN_FUNCTION_TYPES.md)).

- **The user's choice, Dec 15 2026: an unnamed function never says `keep` itself;** the type of the parameter taking it does:

  ```
  Curve := struct
      points: List[f64]

  build(f: keep List[f64] -> Curve) -> Curve :=
      xs := [1.0, 2.0, 3.0]
      return f(xs)          # xs is handed over to f

  build(xs => Curve(xs))    # fine: f's type says keep
  ```

  With `f`'s type left out, `build(f)`, storing `xs` is an error saying to write that type, or to give a named function. **Why:** one place says it, `f`'s type, and the call stays easy to read. Weighed: `build(keep xs => Curve(xs))`, which works without a type on `f`, but looks as if `build` were handed a variable `xs`. Allowing it later breaks no program.
- **The user's choice, Dec 17 2026: a function's type may say `mut` before an input,** so a function given may change it, as one called directly does:

  ```
  push(mut ps: List[f64]) -> nothing :=
      for p in mut ps do p += 1.0

  run(step: mut List[f64] -> nothing, mut ps: List[f64]) -> nothing :=
      step(ps)
      step(ps)

  ps := [0.0, 5.0]
  run(push, ps)
  print(ps)        # [2.0, 7.0]
  ```

  **Why:** a stepper is written as it would be called directly, `mut` meaning the same everywhere, and it costs nothing while running: `run` gets a copy per function given, so `step(ps)` is a direct call. Swift's `(inout T) -> U` is the same ([research](../research/FUNCTION_VALUES.md)). Weighed: never, the stepper taking the list with `keep` and giving it back, `ps = step(ps)`, so every change shows, but each stepper is longer and written unlike a direct call.
  What the function gives back may be written `-> mut` too, `f: mut List[i64] -> mut slice List[i64]` ([given back to change](given-back-to-change.md)).
- **The user's choice, Dec 17 2026: a function that only looks fits where `mut` is asked,** as where `keep` is (parameters.md):

  ```
  count(xs: List[f64]) -> i64 := xs.len()
  run(count, ps)       # fine: count only reads ps
  ```

  The other way is an error: a function that changes its input where the type only lends. As built (Dec 17 2026, told to the user, not reviewed): "`f` is a function List[f64] -> nothing, but `push` changes `ps`, which is only lent to it", with the help "to let it change it, write `f: mut List[f64] -> nothing`"; a call through `f` is told as a named one's, `f(xs, xs)` as "`f` changes its first input and looks at its second input". **Why (the user's):** `mut` is a permission, not something the function has to do; one that does less than it may never harms the caller. Weighed: only a function saying `mut` fits, its first line matching the type word for word, but `run(count, ps)` refused for nothing, needing a wrapper.
- **The user's choice, Dec 17 2026: an unnamed function may change its input where the type of the parameter taking it says `mut`,** as it keeps one where that says `keep`:

  ```
  run(step: mut List[f64] -> nothing, mut ps: List[f64]) -> nothing := step(ps)
  run(xs => grow(xs), ps)      # xs is ps, so ps changes
  ```

  **Why:** a short stepper fits on the line using it, and `mut` works as `keep` does. Weighed: only a named function changes anything, so `x => ...` always only works something out, but that breaks with `keep`.

**As built** (Claude's choices, Dec 8 2026, following the rules above):

- **An input may have the name of a variable outside:** with `x := 100`, `integrate(x => x^2, 0, 1)` works, the function's `x` being its own, as a bound variable is on paper.
- **A written type converts both ways:** with `f: f64 -> f64`, `f(2)` gives `f` a `2.0`, and `x => 3` gives `3.0`. `square(x) := x^2` fits, its type left out.
- **The warning goes by the part used:** moving `ball.x` says nothing about a function using `ball.mass`.
- **An unnamed function can't hand a variable on to be changed either:** `x => bump(total)` is an error as `x => total += x` is.
- **A blank in a function's type** (Claude's choices, Dec 11 2026, following the user's M and P):
  - **What a `T` is settled by stays:** in `apply(x => x / 2, 3)` the `3` makes `T` an `i64`, and the function's `f64` answer is then a mistake, "`f` is a function i64 -> i64, but `x => x / 2` gives an f64", never a second guess at `T`. Only blanks nothing else settles come from what a function gives, `U` in `then[T, U](x: T, f: T -> U)`.
  - **A function value whose type is written says its blanks with the other arguments:** with `g: f64 -> f64`, `apply(g, 2)` makes `T` an `f64`, as a typed variable would.
  - **Nothing held stays usable outside too:** `x := timeIt(greet)` holds nothing, as in Rust and Swift; `print(x)` is "`x` is nothing, so there is nothing to print". `x := greet()` stays "this call gives no value". A condition is told plainly: "`greet` gives nothing, so `T` is nothing, which doesn't implement `Adds`".
  - **A function whose input nothing settles,** `alone[T](f: T -> T)` given `x => x`, is "`x => x` needs to know what `T` is, but nothing else in the call says".
- **A function used on the spot will look at a list, or at a struct holding one:** `bag.items.removeWhere(x => x > bag.limit)`, "isn't built yet" today; its step comes right before sorting (the user's choice, Dec 28 2026). One that outlives its line must own the list, moved or copied: still to decide ([roadmap](../../ROADMAP.md)).
- **Errors for now,** each allowed later without breaking a program: another function in a variable that holds one (`f = cos` after `f := sin`), printing and comparing functions, leaving out a default or naming an argument when calling through a variable, types for an unnamed function's inputs.
