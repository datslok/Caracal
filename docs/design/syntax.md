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

- **Rule (the user's, Dec 2 2026): a short body may share its header's line,** after the `:` of `if`, `elif`, `else`, `while`, `for` and `try`, or the `:=` of a function: `if n < 2: return n`, `for p in mut particles: p.age += dt`, `fall(ball: mut, dt) := ball.velocity.y -= 9.81 * dt`. Python's limits ([checked](../research/FACT_CHECK.md)): one simple instruction, never a block header (`if a: if b: x = 1` is an error), and no indented block below it as well; an `else:` may follow on the next line. **No `;` joins two instructions on a line** (the user's choice, Dec 3 2026), though Python allows it: one way to write it and short lines, and allowing it later breaks no program. **Why:** a very simple body needn't take two lines; short guards are everywhere in games and simulations, and people and agents bring the habit from Python. Against it: two ways to write one thing, and a debugger or coverage report can't tell the body's line from its header's.
- **Tabs are a compile error.** Spaces only, so code can never look right but mean something else.
- **Rule (the user's, Dec 2 2026): a line ends with LF or CR LF; a lone CR is an error,** as in Carbon. A file works whichever system wrote it, and a lone CR almost always means a broken file.
- **Rule (the user's, Dec 2 2026): only brackets join lines;** inside `( [ {` a line goes on to the next and indentation doesn't count. A `\` at a line's end is an error, "only brackets join lines", with the help "wrap the expression in `( )`". **Why:** one way to do it, the one Python's style guide prefers *(from memory)*, and a backslash breaks silently when an invisible space follows it; allowing it later breaks no program.
- **Rule (the user's, Dec 2 2026): a line going on inside a bracket is indented more than the line that opened it,** or starts with a closing bracket (`]` may line up with `values := [`). Any other line ends the bracket there, with an error at it ("this `(` is never closed"), and the rest of the file is checked as usual. **Why:** in Python one missing `)` swallows the file to its end, hiding every later mistake; this is how everyone indents anyway, and the formatter will too.
- **Rule (the user's, Dec 2 2026): a condition is true or false,** and so is each side of `and`, `or` and `not`: `while count:` is an error, "`count` is an i64, not true or false", with the help "compare it, as in `count != 0`". **Why:** the line shows the test it makes; for decimals `if x:` hides whether 0.0, near 0 or NaN is meant. Rust, Swift, Go and Julia rule it out; Swift dropped its early truthiness as more confusing than useful ([research](../research/CHECKER.md)). Allowing Python's rule later breaks no program.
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
- **Rule (the user's, Dec 2 2026): a name is defined once while it lives,** in its block or any block inside it: `total := total + i` in a loop, while `total` lives outside, is an error, "`total` is already defined on line 1", with the fix `total = total + i`. Blocks side by side may reuse a name (two loops' `for i`). **Why:** a name means one thing wherever it's read, and the loop above would silently print 0 in Rust, Go or Swift, the bug `:=` exists to stop; Zig and C# rule it out too ([research](../research/CHECKER.md)). Allowing it later breaks no program.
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

The compiler sees every line of a function, so a "can't change" mark on locals would only help the reader, at the cost of friction in quick scripts. Function parameters are different: [`mut`](functions.md).

**Rule (the user's, Dec 2 2026): functions see a script's `const`s, never its variables.** A top-level `const` is worked out while compiling, as Zig does, so like a function it is ready before anything runs, in any order (only a loop, `const a := b` with `const b := a`, is an error); for now from numbers and formulas of them. A script's variables are set top to bottom as its lines run, and only those lines see them:

```
print(fall(2.0))               # fine: fall and g are ready first
fall(t: f64) := 0.5 * g * t^2
const g := 9.81
```

**Rule (the user's, Dec 4 2026): a `const` acts exactly as the number written in its place.** Without a type it has none of its own: a whole one stays exact, a decimal is rounded once to the type it meets and worked out step by step in it ([numbers](numbers.md)); `const h: f32 = 9.81` fixes one.

```
const g := 9.81
const big := 2^100
y: f32 = g * t          # g is 9.81 rounded once to f32
n: i64 = big // 2^90    # 1024
```

**Why:** naming a number never changes a program's bits, and one physics constant serves an `f32` game and an `f64` simulation. Go, Odin and Zig work this way; Rust and Swift give a constant one type, which would make `g * t` an error ([research](../research/CONSTANTS.md)).

A plain `g := 9.81` there is an error, "`fall` can't see the script's variable `g`", with the fix `const g := 9.81` or a parameter. State that functions change, such as a score, is passed in with `mut`. **Why:** with functions usable above their definition, a function could read a variable before its line runs; Python stops with a `NameError`, Swift reads garbage, a hole its authors want to close ([research](../research/CHECKER.md)). A value that never changes also stays in a register, where a variable any function may change is slow (Julia's speed tips). Allowing Python's way later breaks no program.

**Rule (the user's, Dec 4 2026): a function may have `const`s of its own,** seen from their line on, as its variables are; a script's are seen everywhere, as its functions are.

```
fall(t: f32) -> f32 :=
    const g := 9.81
    return 0.5 * g * t^2    # g meets an f32: 9.81 rounded to f32
```

**Why:** a constant one function needs stays beside it, and only `const` names a number that takes the type it meets; `g := 9.81` there is an `f64`, and `g * t` an error. Go, Zig and Rust allow it *(Go and Rust from memory)*.

## Intervals, ranges and slices use `..`

```
for i in 1 .. n:                  # 1, 2, …, n
for i in 0 ..< n:                 # 0, 1, …, n - 1: n steps from 0
interior := u[1 .. end - 1]
firstColumn := grid[.., 0]
everyOther := x[.. by 2]
```

A slice is a window into the array, not a copy ([ownership](memory.md)).

**Rule (the user's, Dec 1 2026): `..` includes its end; `..<` stops before it.** As in maths, `1 .. n` is 1, 2, …, n (Python's `range(1, n + 1)`); `0 ..< n` is Python's `range(n)`. This replaces the earlier rule that `..` left its end out.

**Rule (the user's, Dec 3 2026): a `<` beside an end leaves that end out, at either end:** all four of maths' intervals.

```
0 .. 1       # [0, 1]
0 ..< 1      # [0, 1)
0 <.. 1      # (0, 1]
0 <..< 1     # (0, 1)
```

Each `<` reads the right way round: `0 <.. 1` is "0 < x, up to 1", as `0 ..< 1` is "x < 1". **Why:** Caracal is meant to be mathematically honest, every interval maths writes written as directly; the user chose this over leaving them out (chained comparisons, `0 < x ≤ 1`, still work for a test). Groovy writes the same (`0<..5`); Raku marks a left-out end with `^`. `>..` was weighed and refused: its `>` beside the start reads "0 > x", the wrong way round. Groovy shipped bugs with the open start (`5 in (5<..20)` true, wrong steps), so every place an interval or range goes is tested with each of the four forms ([research](../research/NUMBER_RULES.md)).

**Rule (the user's, Dec 3 2026): a step is written after `by`:** `0 .. 10 by 2` is 0, 2, …, 10; `10 .. 0 by -1` counts down; `0.0 .. 1.0 by 0.1` is eleven points. A decimal range fixes its number of points when it's made and works out each as `start + i * step`, never adding the step over and over, so it ends exactly on its end, where numpy's `arange` can overshoot or miss it. **Why:** it reads aloud like maths, "from 0 to 10 by 2", and takes no useful name: Kotlin's `step` is one of a simulation's commonest names; a function such as Python's `range` would be a second way to write a range; Julia's step in the middle (`0:2:10`) can't be told from the end and would clash with `a .. b .. c` being an error ([research](../research/NUMBER_RULES.md)).

**Rule (the user's, Dec 4 2026): `a .. b` is an interval, every number between its ends; `a .. b by c` is a range, its points.** The two words are kept apart in messages and lessons.

```
2.5 in 0 .. 10               # true: the interval [0, 10] holds 2.5
x in 0.0 .. width            # 0 ≤ x ≤ width
3 in 0 .. 10 by 2            # false: the range's points are 0, 2, …, 10
for i in 0 .. 10:            # an interval with whole ends: its whole numbers, 0, 1, …, 10
for t in 0.0 .. 1.0:         # error: an interval with decimal ends needs `by` to make a range to loop over
```

**Why:** the four forms are maths' intervals, so `0 <.. 1` behaves as (0, 1] and `x ∈ 0 .. 1` reads as maths writes it; it gives a game its commonest bounds test, `x in 0.0 .. width`. Raku tests its ranges this way, Kotlin its decimal ones, which it can't loop over either; Python and Julia test only the points, so `2.5 in range(11)` is false there, a difference for a reader from Python ([research](../research/RANGES.md)). "Range" is Python's word for the stepped kind; "progression", maths' and Kotlin's, was weighed: exact, but longer and little known.

**Rule (the user's, Dec 4 2026): an interval or range whose start is past its end is empty,** with a warning while compiling when both ends are written numbers:

```
for i in 1 .. n:             # n = 0: zero rounds
for i in 10 .. 1:            # warning: this interval is empty; to count down, write `10 .. 1 by -1`
```

**Why:** maths' [5, 1] is empty, as Python's, Julia's, Kotlin's and Rust's are; stopping, as Swift does, would break every loop over "the first n things" when n is 0. The warning catches the countdown slip Swift's error is for, at no run-time cost ([research](../research/RANGES.md)).

**Rule (the user's, Dec 1 2026): no negative indices; `end` is the last position.** It means this only inside `[ ]`; elsewhere `end` is an ordinary name. A negative index is out of range and stops the program, like any other.

```
u := [10, 20, 30, 40, 50]     # positions 0 to 4, so end is 4
u[end]                        # 50
u[1 .. end]                   # [20, 30, 40, 50]
u[1 .. end - 1]               # [20, 30, 40]
u[i - 1]                      # i = 0: error, index -1 is out of range
```

The heat equation's inside points, i = 1, …, N − 1, with their neighbours: `u[1 .. end - 1] += k * (u[2 ..] - 2 * u[1 .. end - 1] + u[.. end - 2])`.

**Why:** in Python, `u[i - 1]` with `i = 0` quietly reads the *last* element, so a grid's left edge reads its right edge with no error. `end` can't be misread, and it makes bounds checks cheaper, on the GPU too; Mojo dropped negative indexing for the same reasons ([Mojo](../research/COMPARE_MOJO_CODON.md)). Julia writes `end` the same way, C# writes `^1` *(from memory)*. Every range means what it says: "up to `end`" includes `end`, and `..<` shows "stops before" in its shape. Swift and Kotlin have both forms ([research](../research/NUMBER_RULES.md)).

**Rule (the user's): `..` and `..<` have a space on each side** wherever something stands there: `1 .. n`, `0 ..< len(t)`, `u[2 ..]`, `u[.. end - 2]`. The formatter writes it that way; a bare `..` stands alone (`grid[.., 0]`).

**Why `..`:** it's how maths fills in numbers (1, 2, …, n), it makes loops and slices the same idea, and it leaves `:` to mean "is of type" (and the end of an `if`/`for`/`while` line).

## Brackets when the order is unclear

**Rule (the user's, Dec 2 2026): well-known orders work as usual; a mix whose order isn't obvious is an error asking for brackets** (Carbon's partial order, [parser research](../research/PARSER_AND_ERRORS.md)).

```
y := a + b * c         # fine: * first
z := -x^2              # fine: -(x^2), as in maths
if a and b or c:       # error: add brackets: (a and b) or c, or a and (b or c)
if (a and b) or c:     # fine
```

- **Well-known:** maths order, comparisons below arithmetic, `not`, `and`, `or` below those; the exact table is written with the parser ([precedence research](../research/PRECEDENCE.md)).
- **Rule (the user's, Dec 2 2026): `%` mixed with `+ - * / //` needs brackets,** as in Carbon. `i + 1 % n` is an error offering `(i + 1) % n` or `i + (1 % n)`; `a % b * c` too. A sign on its left is fine: `-7 % 3` is `(-7) % 3`, 2. **Why:** Python reads `i + 1 % n` as `i + (1 % n)`, while the writer usually meant to wrap around, `(i + 1) % n`: a quiet bug.
- **Rule (the user's, Dec 2 2026): `not` before a comparison needs brackets,** as in Carbon. `not a == b` is an error offering `not (a == b)` or `a != b`; `not (x in seen)` likewise. `not a and b` stays `(not a) and b`. **Why:** Python reads it as `not (a == b)`, but `(not a) == b` is an equally natural reading, and `a != b` says it plainly.
- **Rule (the user's, Dec 2 2026): a tower of powers reads top-down, as in maths:** `2^3^2` is `2^(3^2)` = 512; `(2^3)^2` needs its brackets (or is `2^6`). **Why:** maths' own convention, since `(a^b)^c` is simply `a^(bc)`; Python, Julia and Fortran agree *(from memory)*. MATLAB and Excel read left to right *(from memory)*, a quirk rather than a second convention.
- **Rule (the user's, Dec 2 2026): a `*`, `/` or `//` after a `/` or `//` needs brackets:** `x / 2 * pi` and `a / b / c` are errors offering both readings; `a * b / c` is fine, as both readings give the same value. **Why:** every programming language reads `x / 2 * pi` as `(x / 2) * pi`, but physics reads `a/bc` as a/(bc), and ISO's guide for formulas asks for brackets after a solidus *(from memory)*; a formula misread in a simulation gives a wrong number with no warning.

The whole table, tightest first; operators on one row mix freely, left to right unless it says otherwise:

| Operators | Mixing |
|---|---|
| Calls `f(x)`, indexing `u[i]`, fields `p.x` | Left to right |
| `^` | Top-down: `2^3^2` is `2^(3^2)`; the power may carry a sign, `x^-1` |
| Sign `-x`, `+x` | Below `^`: `-x^2` is `-(x^2)` |
| `*`, `/`, `//` | Nothing after a `/` or `//` without brackets |
| `%` | Brackets with any of `+ - * / //`; `a % b % c` too |
| `+`, `-` | Left to right |
| `->` | Converts all on its left; nothing tighter after the type without brackets; beside a range, brackets until ranges as values are decided |
| `..`, `..<`, `<..`, `<..<` | Once: `1 .. n - 1` is `1 .. (n - 1)`; `a .. b .. c` is an error |
| `<`, `<=`, `>`, `>=`, `==`, `!=` | Chains one way only (below); `!=` never chains |
| `not` | Brackets before a comparison; `not not a` needs them too |
| `and`; `or` | Each with itself; `and` with `or` needs brackets |

`in` as a test, `@`, `=>` and `a if c else b` join the table in the phases that build them.

- **Rule (the user's, Dec 4 2026): `->` sits below arithmetic and above comparisons, and an operator after its type needs brackets.** `a + b -> f64` converts the sum; `speed -> f64 < limit` compares the converted value; `i -> f64 * dt` is an error offering `(i -> f64) * dt`. **Why:** `a + b -> f64 * 2` could be read two ways, and Caracal writes such lines so only one is left; Swift's `as` sits in the same place, while Rust's `as`, tighter than `*`, makes `a * b as f64` convert only `b`, a known trap ([research](../research/PRECEDENCE.md)).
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
