# Consts

Part of [Caracal's design](../DESIGN.md). `const` names a value worked out while compiling; the rest of definitions is in [syntax](syntax.md). Research: [CONSTANTS.md](../research/CONSTANTS.md).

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

**The user's go, Dec 30 2026: a `const` struct may leave a field to its default,** worked out as if written there ([arguments](arguments.md)):

```
const normal := 2.0
Disc := struct
    x: f64
    radius: f64 = normal
    height: f64 = radius * 2
    check radius > 0

const disc := Disc(1)       # Disc(x = 1.0, radius = 2.0, height = 4.0)
```

- **A default may use other consts and the fields above it,** in any order in the file, in a function's own `const` and in a struct with a blank too.
- **The struct's `check` meets the values filled in,** so a default breaking it is an error while compiling.
- **A default calling a function of the program's own is refused in a `const`,** named in the message, as `const other := Disc(1, half(3))` is.
- **A `const` needs another through a default only if it leaves that field out:** with `radius: f64 = size`, `const size := Ball(1, 3).radius` is fine, and `const size := Ball(1).radius` is worked out from itself, an error.

**Why:** a default acts as if the caller had written it, and a `const` as its value written in its place, so both rules together already say it.

**As built (Dec 29 and 30 2026), told to the user, not reviewed:**

- **A `check` that would stop the program is told too,** as a broken one: "`Half`'s check stops here: division by zero".
- **A `check` that never comes to its call of the program's own function is worked out,** `check n > 5 or isFine(n)` with `n` 6: only a call it comes to is refused.
- **A struct whose blank waits is checked for each kind it meets:** `const p := Pair(16777216, 16777217)` holds as an `i64` pair, and `x: Pair[f32] = p` breaks `check a < b`, as both numbers are one `f32`.
- **A default calling a method or an operator of the program's own is refused too,** as any call of its functions.
- **A default needing a list, or stopping, is told at the const:** "`share`'s default stops here: division by zero". Structs built in each other's defaults go at most 100 deep in a const, told as not built yet.
- **A formula may use numbers with a type, comparisons, `not`, `and`, `or` and `if`,** `const k := h * 2` after `const h: f32 = 9.81`; one that would stop the program is an error, "200 + 200 doesn't fit in u8".
