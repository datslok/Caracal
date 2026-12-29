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
if speed > 10 then
    brake()
for p in particles do
    p.age += dt
```

- **Rule (the user's choice, Dec 15 2026): `if` and `elif` end their line with `then`, `for` and `while` with `do`; `else` and `attempt` with nothing.** No colon ends a block's first line: `:` says only what a thing is (`x: f64`). `if speed > 10:` is an error with the fix `if speed > 10 then`. **Why:** the word marks where the condition ends, Python's reason for its colon (more readable, from the ABC tests); `if` is spelled alike on one line or several, as in `if hot then 2 else 0`; and `:` keeps one meaning, as functions and structs already open their blocks with none (`Circle := struct`). Against it: more to type, Python's habit is an error, and `do` becomes a keyword. Weighed: the colon kept (Python, Nim, Mojo), everyone's habit but two meanings of `:`; indentation alone (CoffeeScript), least to type, but nothing marks the condition's end and a one-line body needs the words anyway ([research](../research/BLOCK_HEADERS.md)).
- **Rule (the user's choice, Dec 15 2026): `except FileNotFound` and `test "a ball speeds up"` end their line with nothing, as `else` does, their body always below.** `except FileNotFound return 0` on one line is an error. **Why (the user's):** what follows these words is a name, never a condition, so there is no condition's end to mark. Against it: no one-line error handler. Weighed: `do`, as RSpec's `it "does something" do`, keeping one-line bodies but a word to type each time and `do` no longer only a loop's ([research](../research/BLOCK_HEADERS.md)).

- **Rule (the user's, Dec 2 2026): a short body may share its header's line,** after the `then` of `if` and `elif`, the `do` of `for` and `while`, the word `else` or `attempt`, or the `:=` of a function: `if n < 2 then return n`, `else return 0`, `for p in mut particles do p.age += dt`, `fall(mut ball, dt) := ball.velocity.y -= 9.81 * dt`. Python's limits ([checked](../research/FACT_CHECK.md)): one simple instruction, never a block header (`if a then if b then x = 1` is an error), and no indented block below it as well; an `else` may follow on the next line. **No `;` joins two instructions on a line** (the user's choice, Dec 3 2026), though Python allows it: one way to write it and short lines, and allowing it later breaks no program. **Why:** a very simple body needn't take two lines; short guards are everywhere in games and simulations, and people and agents bring the habit from Python. Against it: two ways to write one thing, and a debugger or coverage report can't tell the body's line from its header's.
- **Tabs are a compile error.** Spaces only, so code can never look right but mean something else.
- **Rule (the user's, Dec 2 2026): a line ends with LF or CR LF; a lone CR is an error,** as in Carbon. A file works whichever system wrote it, and a lone CR almost always means a broken file.
- **Long lines:** brackets join lines, and so does an operator with an indent: [lines.md](lines.md).
- **Rule (the user's, Dec 2 2026): a condition is true or false,** and so is each side of `and`, `or` and `not`: `while count do` is an error, "`count` is an i64, not a bool", with the help "compare it, as in `count != 0`". **Why:** the line shows the test it makes; for decimals `if x then` hides whether 0.0, near 0 or NaN is meant. Rust, Swift, Go and Julia rule it out; Swift dropped its early truthiness as more confusing than useful ([research](../research/CHECKER.md)). Allowing Python's rule later breaks no program.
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

- **A forgotten `:` is told once** (the user's go, Dec 20 2026): `a = 5` with no `a` and no name like it says "`a` isn't defined" with the help "to make it, write `a := 5`", and later uses of `a` are silent, as that line would have made it. `a, b = 1, 2` is one message too. A name like it in reach is the likelier mistake, so `velocty = 4.0` keeps "did you mean `velocity`?"; a value reading the name, `count = count + 1`, or `a += 1` gets no such help.
- **A misspelled name is told at every use** (the user's choice, Dec 20 2026), each with its fix. **Why:** three misspellings are three places to mend. Weighed: one message naming the other lines, shorter and leaving room under the 20-error limit, but the other places wouldn't be underlined. GCC tells each name once a function ([bug 65466](https://gcc.gnu.org/bugzilla/show_bug.cgi?id=65466)); Rust, Clang and Go at every use *(from memory)*.
- **A variable lives in the block it's made in.**
- **Rule (the user's, Dec 2 2026): a name is defined once while it lives,** in its block or any block inside it: `total := total + i` in a loop, while `total` lives outside, is an error, "`total` is already defined on line 1", with the fix `total = total + i`. Blocks side by side may reuse a name (two loops' `for i`). **Why:** a name means one thing wherever it's read, and the loop above would silently print 0 in Rust, Go or Swift, the bug `:=` exists to stop; Zig and C# rule it out too ([research](../research/CHECKER.md)). Allowing it later breaks no program.
- **But a name defined in every branch** of an `if`/`else` or `attempt`/`except`, with the same type, lives on after the block. Defined in only some branches, it's an error to use it afterwards.

  ```
  if fast then
      dt := 1 / 240
  else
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

The compiler sees every line of a function, so a "can't change" mark on locals would only help the reader, at the cost of friction in quick scripts. Function parameters are different: [`mut`](parameters.md).

**Rule (the user's, Dec 2 2026): functions see a script's `const`s, never its variables.** A top-level `const` is worked out while compiling, as Zig does, so like a function it is ready before anything runs, in any order (only a loop, `const a := b` with `const b := a`, is an error); from numbers, formulas of them with the built-in maths functions, `true` or `false`, and tuples and structs of these (below). A script's variables are set top to bottom as its lines run, and only those lines see them:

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

**The user's go, Dec 29 2026: a `const` may be a tuple or a struct,** of numbers, `true`, `false` and other consts, also inside each other; lists stay out, as their memory is made while running. It acts as its value written in its place, as a number does:

```
const green := (40, 200, 80)
soft(color: (f32, f32, f32)) := print(color)
soft(green)                 # (40.0, 200.0, 80.0)
green[0] = 5                # error: `green` is a const, which can't change
```

**The user's go, Dec 29 2026: a number read out of a written tuple stays a written number,** by a const's name or in place, `green[0]` as `(40, 200, 80)[0]`:

```
const pair := (0.1, 0.2)
const size := (480, 320)
x: f32 = 0.1
x == pair[0]                # true: pair[0] is a plain 0.1
const half := size[0] // 2  # 240
z := pair[0]                # an f64, as z := 0.1 is
```

A variable's part has its type, `p[0]` an f64 after `p := pair`, and so has a const's with its type written, `const c: (f32, u8) = (0.5, 3)`. **Why:** a const acts as its value written in its place, so its parts do too; typed when read, `x == pair[0]` was false without a word.

**The user's choice, Dec 29 2026: a `const` struct breaking its own `check` is an error while compiling,** used or not. **Why:** anything that can be sorted out while compiling should be (the user's reason). A `check` calling a function of the program's own can't be worked out then yet, so such a struct can't be a `const` for now; allowing it later breaks no program.

```
Ball := struct
    x: f64
    radius: f64
    check radius > 0

const start := Ball(x = 0, radius = 2)
const wide := start.radius * 2       # 4.0, an f64 as the field is
const wrong := Ball(x = 0, radius = -1)
# error: `Ball`'s check fails here: `radius > 0`
```

**As built (Dec 29 2026), told to the user, not reviewed:**

- **A `check` that would stop the program is told too,** as a broken one: "`Half`'s check stops here: division by zero".
- **A `check` that never comes to its call of the program's own function is worked out,** `check n > 5 or isFine(n)` with `n` 6: only a call it comes to is refused.
- **A struct whose blank waits is checked for each kind it meets:** `const p := Pair(16777216, 16777217)` holds as an `i64` pair, and `x: Pair[f32] = p` breaks `check a < b`, as both numbers are one `f32`.
- **Leaving a field to its default isn't built yet** (ROADMAP.md): `const b := Ball(1)` asks for the field's value.
- **A formula may use numbers with a type, comparisons, `not`, `and`, `or` and `if`,** `const k := h * 2` after `const h: f32 = 9.81`; one that would stop the program is an error, "200 + 200 doesn't fit in u8".

## Intervals, ranges and slices use `..`

`1 .. n`, `0 ..< n`, `0 <.. 1`, `0 .. 10 by 2`, `u[1 .. last - 1]`: [intervals.md](intervals.md).

## Brackets when the order is unclear

**Rule (the user's, Dec 2 2026): well-known orders work as usual; a mix whose order isn't obvious is an error asking for brackets** (Carbon's partial order, [parser research](../research/PARSER_AND_ERRORS.md)).

```
y := a + b * c         # fine: * first
z := -x^2              # fine: -(x^2), as in maths
if a and b or c then       # error: add brackets: (a and b) or c, or a and (b or c)
if (a and b) or c then     # fine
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
| `->` | Converts all on its left; nothing tighter after the type without brackets; beside an interval, brackets: `(1 .. n) -> u8` or `1 .. (n -> u8)` |
| `..`, `..<`, `<..`, `<..<` | Once: `1 .. n - 1` is `1 .. (n - 1)`; `a .. b .. c` is an error |
| `by` | Once, after an interval: `0 .. n - 1 by 2` is `(0 .. (n - 1)) by 2`; the step `by dt * 2` is `dt * 2` |
| `<`, `<=`, `>`, `>=`, `==`, `!=`, `in` | Chains one way only (below); `!=` and `in` never chain |
| `each` | Covers one comparison or chain; brackets with `and`, `or`, `not` or after an operator ([comparisons](comparisons.md)) |
| `not` | Brackets before a comparison; `not not a` needs them too |
| `and`; `or` | Each with itself; `and` with `or` needs brackets |
| `if c then a else b` | Loosest; brackets round `b` if it has an operator other than a sign or `^`, but `else not b` is fine; none round `a` (below) |

`=>` is looser than all of them: everything after it is the function's ([functions as values](function-values.md)); after an operator or `else`, an unnamed function needs brackets. `@` joins the table in the phase that builds it.

- **Rule (the user's, Dec 4 2026): `->` sits below arithmetic and above comparisons, and an operator after its type needs brackets.** `a + b -> f64` converts the sum; `speed -> f64 < limit` compares the converted value; `i -> f64 * dt` is an error offering `(i -> f64) * dt`. **Why:** `a + b -> f64 * 2` could be read two ways, and Caracal writes such lines so only one is left; Swift's `as` sits in the same place, while Rust's `as`, tighter than `*`, makes `a * b as f64` convert only `b`, a known trap ([research](../research/PRECEDENCE.md)).
- **Choosing a value, `if c then a else b`:** the question first, brackets after `else`, several in a row, numbers of two types, and sides giving nothing: [choices](choices.md).
- **Why (the user's):** as in maths, an expression with two possible readings is always written so only one is left. Python's single ladder answers every mix, but nobody remembers the rare ones, and a misread line in a simulation gives a plausible wrong number with no warning.

## Comparisons chain one way

**Rule (the user's, Dec 1 2026): comparisons chain as in Python, but only when they all point the same way.**

```
if 0 < x ≤ 1 then          # x in (0, 1]: 0 < x and x ≤ 1
if xMin ≤ x < xMax then    # fine
if a == b == c then        # fine: all equal
if a < b > c then          # error: the comparisons point opposite ways; write a < b and b > c
```

- **A chain is all `<` and `≤`, all `>` and `≥`, or all `==`;** anything else is an error with that hint. Each middle value is worked out once, as in Python.
- **Rule (the user's, Dec 4 2026): `in` never chains;** beside another comparison it needs brackets. `a < b in r` is an error offering `(a < b) in r` or `a < b and b in r`; `(x in r) == expected` is fine. **Why:** each line means one thing, and it avoids Python's trap, where `found in hits == True` chains to `found in hits and hits == True`, always false; one number's bounds, `0 < x ≤ 1`, is `x in 0 <.. 1` now. Allowing chains later breaks no program.
- **Why:** intervals read as on paper, while the mixed chains Python allows (`a < b > c`) are almost always mistakes. Rust and Zig refuse every chain, which refuses the interval too ([parser research](../research/PARSER_AND_ERRORS.md)).

## Brackets: boxes, sets and dictionaries

```
particles: List[Particle] = []                # [ ] : a box's label, what it holds
primes := {2, 3, 5, 7}                        # { } : a set, as on paper
constants := {"g" => 9.81, "c" => 3e8}        # { } with => : a dictionary
constants["g"]                                # [ ] : looking something up
```

- **`[ ]` labels a box** (`List[Particle]`, `Pair[f64]`) and an explicit blank (`biggest[T](a: T, b: T)`), as in Python 3.12. It also indexes; a label is a type and an index is a value, so they never mix.
- **Rule (the user's, Dec 1 2026): indexing is `list[i]`, never `list_i`.** `_` can't index: `a_x` would mean the name `a_x` or `a` at `x` depending on whether some `x` exists, `timeout_ms` would turn into an index, and anything past one name (`list_(i+1)`, `grid_(i, j)`) needs brackets anyway.
- **Later, in Caracal's editor support: `list[i]` may be *shown* as a subscript, `listᵢ`,** while the file keeps `[i]`, so code can look typeset without the ambiguity. Fortress showed code as typeset maths, `a[i]` as aᵢ ([check](../research/COMPARE_JULIA_NIM.md)).
- **`{ }` is a set,** maths' set notation, and **a dictionary is a set of key ↦ value pairs.** Python's `{"g": 9.81}` can't work here, because `:` means "is of type".

**Why not `<T>`:** `<` and `>` are "less than" and "greater than", and formulas are full of them.
