# Wrapping

Part of [Caracal's design](../DESIGN.md), split from [numbers.md](numbers.md), whose rule it is the exception to: a whole-number result that doesn't fit stops the program.

- **Rule (the user's, Dec 3 2026): `wrap(...)` around a formula makes its whole-number sums wrap around** instead of stopping, as an odometer goes from 999999 to 0, maths' "mod 2⁶⁴":

  ```
  state = wrap(state * 6364136223846793005 + 1442695040888963407)   # a random number generator
  ```

  It reaches the text inside its brackets, not the functions called from there, as C#'s `unchecked(...)` does; `wrap` is a built-in name, like `print`. **Why:** one plain word reads like Python and like maths, so a line shows on its face that it wraps, and people and agents can search for it; it costs nothing, since inside it the checks are simply left out, which also lets a tight loop vectorize again. Zig's `*%` and Swift's `&*` are cryptic to Python readers and easy to misread as `%`, one per operator; a wrapping type, as Rust's `Wrapping<u64>`, hides it from the line ([research](../research/NUMBER_RULES.md)).
- **Rule (the user's, Dec 8 2026): inside `wrap`, a written number too big for its type goes round too,** with `+`, `-` and `*`, as a power's base and in `300 -> u8`; with `//`, `%` and `/` it stays an error:

  ```
  small: u8 = 200
  wrap(small + 300)                # 244, as 500 mod 256 is
  wrap(h * 0x9E3779B97F4A7C15)     # a hash constant past the largest i64, with an i64 h
  wrap(small // 300)               # an error: 300 is too large for a u8
  ```

  **Why:** 300 and 44 are the same number mod 256, so the answer is the true one, gone round, which is what `wrap` was asked for; hash constants often pass the largest i64, the default type. Dividing doesn't work mod 256 (`200 // 300` is 0, `200 // 44` is 4), so there it would be a wrong answer. An error everywhere was weighed: it catches a typo, 300 for 30, but refuses what the writer asked for. There must be a type inside the brackets to go round in: `y: u8 = wrap(200 + 100)` is an error, `wrap(200 + 100 -> u8)` is 44.
- **What else follows inside `wrap`:** a decimal is untouched; a signed type's smallest `// -1` is itself; dividing by zero, a negative power and `floor` of a decimal too large still stop the program, having no answer to go round to; `-x` on an unsigned number is still an error, as `wrap(0 - x)` says it.
