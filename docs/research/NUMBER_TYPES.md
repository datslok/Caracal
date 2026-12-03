# Number types

Research for building every number type, `i8` to `u64` and `f32` (ROADMAP.md, phase 3), beside [NUMBER_RULES.md](NUMBER_RULES.md). Checked Dec 3 2026; anything unchecked is marked.

## 1. Negating an unsigned number

`-x` where `x` is a `u8`, whose answer fits only when `x` is 0.

| Language | `-x` on an unsigned value | Source |
|---|---|---|
| **Rust** | A compile error, E0600 "cannot apply unary operator `-` to type `u8`", with the note "unsigned values cannot be negated"; `wrapping_neg()` wraps | [Rust's test](https://rust.googlesource.com/rust/+/HEAD/tests/ui/numbers-arithmetic/unary-negation-unsigned-integer-error.stderr) |
| **Swift** | A compile error: prefix `-` comes from `SignedNumeric`, which the unsigned types don't adopt; `0 &- x` wraps | [SignedNumeric](https://developer.apple.com/documentation/swift/signednumeric) |
| **Zig** | Has `-%x`, wrapping negation; whether plain `-x` on a `u8` is a compile error *(unconfirmed)* | [Zig 0.1.1 docs](https://ziglang.org/documentation/0.1.1) |
| **C, Go** | Wraps silently: `-x` is `2⁸ - x` | *(from memory)* |

Decided: a compile error, as Rust and Swift do ([numbers.md](../design/numbers.md)).

## 2. Printing an f32

- **Shortest digits for f32 too:** Schubfach works for any binary format; the float case needs the same steps with 64-bit products where the double needs 128; Java's `Float.toString` uses it, beside `DoubleToDecimal` ([PRINT_DECIMALS.md](PRINT_DECIMALS.md)) *(from memory; checked when built)*. Ryu has a float version, `f2s`, beside `d2s` ([ulfjack/ryu](https://github.com/ulfjack/ryu)) *(from memory)*.
- **What others print for `0.1` as an f32:** `0.1` in Rust, Swift, Julia (`0.1f0`) and Java, all shortest-digits *(from memory)*; C's `printf("%g")` widens to double first and shows `0.100000001`.
- **So for Caracal:** the existing double printer's steps, at f32's size, with its own table of powers of ten from the same generator; the layout rules (`.0`, exponent limits, `inf`, `nan`) shared. Open, for the user when it is built: whether a printed f32 shows its type, as Julia's `0.1f0` does, or reads `0.1` like an f64.
