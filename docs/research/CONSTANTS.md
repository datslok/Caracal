# Constants: the type a `const` has

Research for phase 3's step `const`, worked out while compiling (ROADMAP.md). How constants are worked out, overflow and loops: [NUMBER_RULES.md](NUMBER_RULES.md), section 5. Checked Dec 4 2026 against official docs; anything unchecked is marked *(unconfirmed)*.

## The question

`const g := 9.81`, then `y: f32 = g * t` with `t: f32`. Is `g` an `f64`, so the line mixes types, or does it act as `9.81` written there would, and become an `f32`?

## Untyped constants: Go, Odin, Zig

| Language | A constant without a type | Precision | A typed one |
|---|---|---|---|
| **Go** | "untyped"; takes a type "implicitly when used in a variable declaration or an assignment statement or as an operand in an expression"; otherwise its default type, `int` or `float64` | "exact values of arbitrary precision and do not overflow"; at least 256 bits | `const g float32 = 9.81`: "all constants take the type specified" |
| **Odin** | `x :: 9.81` untyped; "untyped integers will implicitly convert to any numeric type", untyped floats to any with fractions | *(unconfirmed)* | `y : int : 123` |
| **Zig** | `const g = 9.81;` is a `comptime_float`, `const n = 4;` a `comptime_int`; "float literals coerce to any floating point type" | `comptime_float` has the precision of `f128`; integer literals "have no size limitation" | `const x: i32 = add(12, 34);` |

- **Go** ([spec, "Constants"](https://go.dev/ref/spec#Constants)): "It is an error if the constant value cannot be represented as a value of the respective type"; the spec's "Representability" example is `1024` for a `byte`.
- **Zig** ([docs, "Float Literals", "Primitive Types", "Namespace Level Variables"](https://ziglang.org/documentation/master/)): namespace-level names "are order-independent and lazily analyzed". Whether `g * y` with `y: f32` rounds `g` once from its f128 value *(unconfirmed)*; the error for `300` meeting a `u8` *(unconfirmed)*.
- **Odin** ([overview, "Constant declarations", "Untyped types"](https://odin-lang.org/docs/overview/)).
- **Rust and Swift** give every constant one type: Rust's `const` must write it, Swift infers it once *(from memory)*.

## What it means for Caracal

- Caracal already treats a written number as untyped until it meets a type: a whole one exact, a decimal rounded once to the type it meets and worked out step by step in it (numbers.md). An untyped `const` is that same value with a name; the checker already carries a written number's value in each type it may meet.
- Unlike Go and Zig, a decimal formula of constants wouldn't be worked out exactly or in f128: Caracal's rule is step by step in the type met, so a formula moved into a `const` keeps its bits.
