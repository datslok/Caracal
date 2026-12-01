# Syntax

Part of [Caracal's design](../DESIGN.md). Every decision here is the user's, made on Dec 1 2026 unless a section says otherwise.

## Four symbols, four meanings

| Symbol | Means | Maths | Example |
|---|---|---|---|
| `:` | is of type | x ∈ ℝ | `x: f64`, `speed: f32 = 5.5` |
| `->` | becomes this type | f: A → B | `1.5 -> f32`, `square(x: f64) -> f64` |
| `:=` | is defined as | ≔ | `g := 9.81`, `square(x: f64) := x^2` |
| `=>` | maps to (a value to a value) | x ↦ x² | `"g" => 9.81`, `x => x^2` |

So `square(x: f64) -> f64 := x^2` reads as f: ℝ → ℝ, f(x) ≔ x². As in maths, → goes between kinds of things and ↦ between values: `1 -> f32` converts, `{1 => 2.5}` maps. `=>` is the keyboard's stand-in for ↦. A parameter is written `x: f64`, never `x -> f64`: it already *is* an f64, and `->` there would mean "convert whatever is passed in", the silent conversion Caracal rules out. Lean writes types the same way, `(x : ℝ)`.

## Blocks by indentation

```
if speed > 10:
    brake()
```

- **Tabs are a compile error.** Spaces only, so code can never look right but mean something else.
- **Rule (the user's, Dec 2 2026): a line ends with LF or CR LF; a lone CR is an error,** as in Carbon. A file works whichever system wrote it, and a lone CR almost always means a broken file.
- **A built-in formatter** lays everyone's code out the same way.
- **Comments start with `#`** (`//` is floor division).

## `:=` defines, `=` changes

`:=` is the maths symbol ≔, "is defined as". `=`, `+=` and friends change something that already exists.

```
velocity := 0.0                          # a new variable
velocity += acceleration * dt            # a change
velocty = velocity + acceleration * dt   # error: velocty doesn't exist
```

**Why:** in Python, `x = 5` both creates and changes, so a typo silently makes a new variable and the real one stays 0. Here it's one extra character for a whole class of bugs gone.

- **A variable lives in the block it's made in.**
- **But a name defined in every branch** of an `if`/`else` or `try`/`except`, with the same type, lives on after the block. Defined in only some branches, it's an error to use it afterwards.

  ```
  if fast:
      dt := 1 / 240
  else:
      dt := 1 / 60
  step(world, dt)          # fine: both branches defined dt
  ```

- **The REPL and notebooks may define a name again,** so re-running a cell never fails.
- `:=` is short for `name: Type = value` with the type left out (as in Odin and Jai).

**Rejected:** `where` clauses ("energy = T + V, where T = …"). They only reorder `:=`, and add a second way to write the same thing.

## Locals can change, `const` never does

```
const G := 6.674e-11

omega := 0.0
omega += alpha * dt        # fine: locals can change
```

The compiler sees every line of a function, so a "can't change" mark on locals would only help the reader, at the cost of friction in quick scripts. Function parameters are different, see `mut` below.

## Ranges and slices use `..`

```
for i in 1 .. n:                  # 1, 2, …, n
for i in 0 ..< n:                 # 0, 1, …, n - 1: n steps from 0
interior := u[1 .. end - 1]
firstColumn := grid[.., 0]
everyOther := x[.. by 2]
```

A slice is a window into the array, not a copy ([ownership](building.md)).

**Rule (the user's, Dec 1 2026): `..` includes its end; `..<` stops before it.** As in maths, `1 .. n` is 1, 2, …, n (Python's `range(1, n + 1)`); `0 ..< n` is Python's `range(n)`. This replaces the earlier rule that `..` left its end out.

**Rule (the user's, Dec 1 2026): no negative indices; `end` is the last position.** It means this only inside `[ ]`; elsewhere `end` is an ordinary name. A negative index is out of range and stops the program, like any other.

```
u := [10, 20, 30, 40, 50]     # positions 0 to 4, so end is 4
u[end]                        # 50
u[1 .. end]                   # [20, 30, 40, 50]
u[1 .. end - 1]               # [20, 30, 40]
u[i - 1]                      # i = 0: error, index -1 is out of range
```

The heat equation's inside points, i = 1, …, N − 1, with their neighbours: `u[1 .. end - 1] += k * (u[2 ..] - 2 * u[1 .. end - 1] + u[.. end - 2])`.

**Why:** in Python, `u[i - 1]` with `i = 0` quietly reads the *last* element, so a grid's left edge reads its right edge with no error. `end` can't be misread, and it makes bounds checks cheaper, on the GPU too; Mojo dropped negative indexing for the same reasons ([Mojo](../research/COMPARE_MOJO_CODON.md)). Julia writes `end` the same way, C# writes `^1` *(from memory)*. Every range means what it says: "up to `end`" includes `end`, and `..<` shows "stops before" in its shape. Swift and Kotlin have both forms *(from memory)*.

**Rule (the user's): `..` and `..<` have a space on each side** wherever something stands there: `1 .. n`, `0 ..< len(t)`, `u[2 ..]`, `u[.. end - 2]`. The formatter writes it that way; a bare `..` stands alone (`grid[.., 0]`).

**Why `..`:** it's how maths fills in numbers (1, 2, …, n), it makes loops and slices the same idea, and it leaves `:` to mean "is of type" (and the end of an `if`/`for`/`while` line).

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

**Rule (the user's, Dec 2 2026): a function that calls itself writes its return type.** Without it, the error gives the exact fix:

```
error: `fib` calls itself, so write its return type
 --> fib.car:1:1
help: fib(n: i64) -> i64 :=
```

**Why:** one simple rule, where working it out from the other branches breaks for functions that call each other and gives confusing messages when branches disagree; recursive functions are rarely one-liners, so the type helps the reader too.

- **`-> f64` is the return type.** One-liners usually leave it out; the compiler infers it.
- **`name(…) :=` always defines,** even with no parameters, so a definition is never mistaken for a call.
- **A parameter's type may be left out,** as in Python:

  ```
  double(x) := 2 * x

  double(2.5)          # works on a decimal
  double(Vec3(1, 2, 3))  # on a vector
  double(heights)      # on a whole array
  ```

  Caracal works out what `x` is at each place the function is used, and makes a fast version for each kind it's used with, so leaving types off costs no speed. Inside one call nothing changes type. A wrong use (`double("cat")`) is caught before the program runs, and the message names the call it came from. This is generics done silently; writing an explicit blank (`biggest[T](a: T, b: T)`, "a and b are the same kind") is for when you want to say more. Julia and C++'s `auto` parameters work this way.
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

- **Rule (the user's): several values come back as a tuple, whose parts may have names:**

  ```
  bounds(xs) := (min(xs), max(xs))
  low, high := bounds(heights)                    # the caller unpacks, choosing names

  bounds(xs) := (low = min(xs), high = max(xs))   # or names its parts
  r := bounds(heights)
  r.low

  bounds(xs) -> (low: f64, high: f64) := (min(xs), max(xs))   # types spelled out, if wanted
  ```

  Names are written with `=`, like named arguments; `(low, high)` from two local variables is an unnamed pair, so a function's inside names never leak out. Types are never required. **Why:** `(a, b)` is maths' ordered pair and Python's tuple, it costs nothing (the values come straight back), and names make a result explain itself without declaring a struct, as in Swift.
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

## Names

- **`camelCase`** for functions and variables, **`PascalCase`** for types, as in Mewton, Ocelot and Whisker. **Why (the user's, Dec 1 2026):** `snake_case` looks like maths subscripts (`x_max` reads as x with a subscript). Studies split: camelCase is more accurate, especially for beginners; underscores are read a little faster ([fact check](../research/FACT_CHECK.md)).
- **Units as a suffix** where they aren't obvious: `timeout_ms`, `restPotential_mV`.
- **Rule (the user's): Greek letters are allowed in names,** so code looks like the formula on paper: `θ += ω * Δt`. Plain names (`theta`) work as well. Typing one: `\theta` then Tab becomes `θ`, Julia's trick, in Caracal's editor support. Julia and Python 3 allow Greek names.
- **Rule (the user's, Dec 1 2026): subscript characters may end a name,** as in `v₀`, `x₁`, `Δtₙ`, typed `\_0` then Tab. The subscript is part of the name: `v₀` is one variable, not `v` at index 0. Julia allows these ([check](../research/COMPARE_JULIA_NIM.md)).
- **Rule (the user's, Dec 1 2026): a name is Unicode's name characters, plus the subscripts, plus primes at the end,** as in `größe`, `v₀`, `x′`, `f″`. Unicode's list (`XID_Start`/`XID_Continue`, as Python, Rust and Swift use) holds every alphabet's letters but not the subscript digits `₀`…`₉`, which come from its maths profile, added on purpose ([lexer research](../research/LEXER.md)). **Why primes:** `x′` and `t′` are everywhere in maths and physics; Julia allows them. A typed `x'` gets an error pointing to `x′`. A subscript or prime never starts a name (the user's choice, Dec 2 2026): Unicode counts `ₙ` as a letter, but a lone `ₙ := 3` is almost always a typo. Not Julia's wider set (currency, maths symbols inside names): it would use up symbols wanted as operators.
- **Rule (the user's, Dec 2 2026): names that look the same are the same.** A letter stored two ways (`é` as one character, or `e` plus an accent mark, as text from a PDF or a Mac file name may arrive) is turned into one form, Unicode's NFC, as Rust and Julia do. **Why:** an error about an invisible difference (C++23's way) confuses beginners; the cost is a table of a few kilobytes, generated from Unicode's files. Not Python's stronger NFKC, which turns `x₁` into `x1` ([lexer research](../research/LEXER.md)).
- **Rule (the user's, Dec 2 2026): true look-alikes are the same character,** from a small fixed list, each added by a decision (Julia's way): the micro sign `µ` (AltGr+M on many keyboards) is Greek `μ`, and the minus sign `−` (in formulas pasted from a PDF) is `-`. **Why:** two variables that look identical, or an error over a difference nobody can see, are both worse than what you see being what you get.
- **Rule (the user's): constants are named like variables, not `SHOUTING_CASE`,** and a maths or physics symbol keeps its own case:

  ```
  const g := 9.81 m/s^2              # gravity at the surface
  const G := 6.674e-11 m^3/(kg s^2)  # Newton's constant: a different thing
  const maxPlayers := 4
  ```

  **Why:** in physics the case of a constant is its meaning (`g` and `G`), and `const` already marks it where it's defined while the compiler stops anyone changing it. Swift and Go work this way.

## Maths symbols, typed either way

**Rule (the user's): a small, fixed list of maths symbols means exactly the same as their typed spelling.**

| Maths | Typed |
|---|---|
| `≤` `≥` `≠` | `<=` `>=` `!=` |
| `∈` | `in` |
| `√` | `sqrt` |
| `↦` | `=>` |
| `∞` | `inf` (added Dec 2 2026, the user's choice) |
| `x²`, `r⁻¹` (superscript `⁰`…`⁹` and `⁻`) | `x^2`, `r^-1` (added Dec 1 2026, the user's choice) |

```
if distance ≤ radius and target ∈ visible:
    speed := √(vx^2 + vy^2)
```

- **Typed like Greek letters:** `\le` then Tab becomes `≤`.
- **Superscripts are a power,** not part of a name: `E := m * c²`, `a := G * M / r²`. Typed `\^2` then Tab. Not a name as in Julia and Swift, where `r²` looks squared but isn't; not an error, which would refuse the notation Caracal promises.
- **`∂` and `∇` are kept for future maths operators** (the user's choice, Dec 2 2026), the derivative and the gradient, designed with arrays; until then they are errors, not name characters, so no code can take them as names first.
- **No new symbols can be invented;** the list grows only by a decision.
- **Mixed styles:** a formatter setting could keep each project to one (decided with the formatter).

**Why:** code can match the formula on paper, as Julia's does, and nobody is forced to use them.

## Brackets when the order is unclear

**Rule (the user's, Dec 2 2026): well-known orders work as usual; a mix whose order isn't obvious is an error asking for brackets** (Carbon's partial order, [parser research](../research/PARSER_AND_ERRORS.md)).

```
y := a + b * c         # fine: * first
z := -x^2              # fine: -(x^2), as in maths
if a and b or c:       # error: add brackets: (a and b) or c, or a and (b or c)
if (a and b) or c:     # fine
```

- **Well-known:** maths order, comparisons below arithmetic, `not`, `and`, `or` below those; the exact table is written with the parser.
- **Why (the user's):** as in maths, an expression with two possible readings is always written so only one is left. Python's single ladder answers every mix, but nobody remembers the rare ones, and a misread line in a simulation gives a plausible wrong number with no warning.

## Comparisons chain one way

**Rule (the user's, Dec 1 2026): comparisons chain as in Python, but only when they all point the same way.**

```
if 0 < x ≤ 1:          # x in (0, 1]: 0 < x and x ≤ 1
if xMin ≤ x < xMax:    # fine
if a == b == c:        # fine: all equal
if a < b > c:          # error: the comparisons point opposite ways; write a < b and b > c
```

- **A chain is all `<` and `≤`, all `>` and `≥`, or all `==`;** anything else is an error with that hint. Each middle value is worked out once, as in Python.
- **Why:** intervals read as on paper, while the mixed chains Python allows (`a < b > c`) are almost always mistakes. Rust and Zig refuse every chain, which refuses the interval too ([parser research](../research/PARSER_AND_ERRORS.md)).

## Brackets: boxes, sets and dictionaries

```
particles := List[Particle]()                 # [ ] : a box's label, what it holds
primes := {2, 3, 5, 7}                        # { } : a set, as on paper
constants := {"g" => 9.81, "c" => 3e8}        # { } with => : a dictionary
constants["g"]                                # [ ] : looking something up
```

- **`[ ]` labels a box** (`List[Particle]`, `Pair[f64]`) and an explicit blank (`biggest[T](a: T, b: T)`), as in Python 3.12. It also indexes; a label is a type and an index is a value, so they never mix.
- **Rule (the user's, Dec 1 2026): indexing is `list[i]`, never `list_i`.** `_` can't index: `a_x` would mean the name `a_x` or `a` at `x` depending on whether some `x` exists, `timeout_ms` would turn into an index, and anything past one name (`list_(i+1)`, `grid_(i, j)`) needs brackets anyway.
- **Later, in Caracal's editor support: `list[i]` may be *shown* as a subscript, `listᵢ`,** while the file keeps `[i]`, so code can look typeset without the ambiguity. Fortress showed code as typeset maths, `a[i]` as aᵢ ([check](../research/COMPARE_JULIA_NIM.md)).
- **`{ }` is a set,** maths' set notation, and **a dictionary is a set of key ↦ value pairs.** Python's `{"g": 9.81}` can't work here, because `:` means "is of type".

**Why not `<T>`:** `<` and `>` are "less than" and "greater than", and formulas are full of them.
