# Powers

Part of [Caracal's design](../DESIGN.md): `^` and the superscripts that write it (`x²`, [names.md](names.md)),
how it reads in a formula ([syntax.md](syntax.md)). Moved from [numbers.md](numbers.md), whose rules it follows.

- **Rule (the user's, Dec 3 2026): a whole number to a whole power stays whole, so a negative power of a whole number is an error;** a decimal takes any power:

  | Base | Power | Result |
  |---|---|---|
  | decimal | any whole number | a decimal: `2.0^-1` is `0.5`, `x⁻¹` for a decimal `x` |
  | decimal | a decimal | a decimal: `x^0.5` is `√(x)` |
  | whole | 0 or more | whole: `2^10` is `1024`, stopping if it overflows |
  | whole | a negative number written in the code | a decimal, an `f64` (see the rule below): `10^-3` is `0.001`, `n^-1` is `0.5` for `n := 2` |
  | whole | a variable that is negative at run time | an error: with `k := -3`, `10^k` stops, "make the base a decimal"; `10.0^k` is `0.001` |

  A written number still takes the type it meets: with `x: f64 = 2`, `x^-1` is `0.5`; `t * 10^-3` with an `f32` `t` is the `f32` nearest 0.001 times `t`. **Why:** a value's type is fixed while compiling, so Python's way, a float only when the power turns out negative, can't be had for a variable; whole powers such as `n^2` stay exact for counting, and a decimal base is one `.0` away, as the message says. Always giving a decimal, as `/` does, would make `n^2` inexact above 2⁵³; Fortran's `2^-1` of `0` is silently wrong. Nim and Zig refuse ([research](../research/NUMBER_RULES.md)).
- **Rule (the user's, Dec 4 2026): a whole number to a negative power written in the code is a decimal,** as a whole number meeting a decimal becomes one (numbers.md): `y := 10^-3` is the `f64` nearest 0.001, the same as `1e-3`; `n^-2` is `1.0 / n²` correctly rounded. Julia does the same for written powers. **Why:** the `-` is in plain sight, so the answer can't be whole, and `10^-3` is how maths, Python and agents write it. It replaces refusing `10^-3` with "write 1e-3 or 10.0^-3" (Dec 3), which kept `^` one meaning however the power was written; the price is that `10^-3` works while `10^k` with `k = -3` stops. Giving a decimal for every signed exponent type, so `10^k` worked too, was weighed: `2^i` in a loop over an `i64` would quietly become a decimal.
- **Rule (the user's, Dec 4 2026): a decimal power is correctly rounded,** the one nearest `f64` or `f32` to the true value, the same bits on every machine: `1.1^2.5` is the nearest `f64` to 1.26906…. LLVM libc's `pow` and `powf` compute it for now, as headers under our own name (`caracalPower`), so LLVM neither rewrites it nor folds it with the compiling machine's C library; our own replaces it later, swapped in once it matches LLVM's bit for bit and is as fast (ROADMAP.md, "Later"). **Why:** only one right answer exists, so rule 9 holds by nature and the exact shortcuts stay equal (`x^2` is `x*x`, `x^0.5` is `sqrt`); measured, it costs about 1.4× the Windows `pow` per true decimal power (14 ns against 9–10), and `powf` is faster on CPUs with FMA, while Windows' gave a different last digit in 0.5% of cases ([research](../research/POWERS.md)). Correct rounding is also what lets ours replace LLVM's without changing any program's output. Our own routine within half an ULP, Julia's way, and writing our own correctly rounded one first were weighed.
  **Kept since Dec 28 2026,** by the fix below. Before, `x³` missed the nearest `f64` in 1110 of 200,000 numbers, `x⁵` in 982, and `2.5^1e30` was `-inf` ([measured](../research/POWERS.md), §8 and §9).
- **Decimal powers are fixed before the README's table of times** (the user's choice, Dec 28 2026), in this order: the powers, lasting tests against exact arithmetic, the benchmark again; FMA chosen while running waits for the step tuning our maths functions. Researched first, a plan before anything is built: a general power that is right, and one of its own for small whole powers, kept only if a trial shows it's worth it. **Why:** the planets' row would say "slower because it's exact" while it isn't, and the fix may change its time.
- **The fix** (the user's go, Dec 28 2026, after [the trial](../research/POWERS.md), §9): LLVM's maths headers from its newest source, pinned to one commit, as no release has the correct `pow`; a release again once one does, the compiler itself staying on its release. Then small whole powers of our own, twice as fast in the planets, asking LLVM's where they can't tell; how far up they go is measured when built, and `f32` is tried first. LLVM's fix alone was weighed: simpler, but the planets would be slower than before it.
- **Rule (the user's, Dec 4 2026): a decimal to a written whole power is correctly rounded too, never quietly multiplied;** speed is asked for by name, with a function for whole powers by repeated squaring (`fastPower(x, 3)`, its name the user's choice, Dec 6 2026: it says why you'd pick it and warns it isn't the exact `^`; Rust's and Zig's `powi` says neither):

  ```
  a := x^3                 # the nearest f64 to x³; the same as x^3.0 and x³
  b := fastPower(x, 3)     # x*x*x, about 14 times faster, may be a last digit off
  ```

  Only exact shortcuts are taken quietly: `x^2` is `x*x`, `x^-1` is `1/x`, `x^0.5` is `sqrt`, each one rounding, so equal to the correctly rounded power. **Why:** one rule however the power is written; Julia's `x^3` as `x*x*x` missed the nearest cube in 26% of cases measured, so `x^3` and `x^3.0` would differ. The fast function squares (`x⁸` is `((x²)²)²`, 3 multiplications, not 7), faster than multiplying one by one but less close, as each squaring doubles the error so far: a few last digits off, more for big powers ([measured](../research/MATHS_FUNCTIONS.md), Dec 8 2026; it was thought closer); its order is fixed, so its answer is the same on every machine. No fast decimal power: LLVM's quicker settings measured no faster ([research](../research/POWERS.md)).
- **Rule (the user's, Dec 4 2026): the exponent may be any whole type, and the answer has the base's type;** a decimal exponent has a decimal base's type, as `f32 * f64` is an error: with `n: u8 = 3` and `k: i64 = 4`, `n^k` is the `u8` 81; with `x: f32`, `x^k` and `x^2.5` are `f32`; `x^y` with `y: f64` is an error, "write `(x -> f64)^y`". **Why:** the exponent says how many times, so its type shouldn't matter and widens to 64 bits for free; a decimal exponent changes the answer's digits, the hidden choice `*` refuses. Rust's one exponent type (`u32`) would ask for `n^(k -> u32)` for nothing (Julia and Mojo take any whole type, [research](../research/POWERS.md)).
- **Rule (the user's, Dec 4 2026): a whole exponent past what the decimal type holds exactly rounds to it, but keeps its sign's oddness;** exact up to 2⁵³ (9,007,199,254,740,992) for `f64`, 16,777,216 for `f32`, which every counter reaches first:

  ```
  k: i64 = 9007199254740993     # 2⁵³ + 1, odd
  (-2.0)^k                       # -inf, as in maths; k -> f64 alone is even, which would give +inf
  ```

  Past the limit only a base within about 370 smallest steps of ±1 (`f64`) can be off, by at most that many steps; any other base gives exactly 0 or infinity either way. **Why:** every decimal past 2⁵³ is even, so rounding the exponent alone, Python's and C++'s way, gives the wrong sign for every negative base and odd exponent; the check costs nothing below the limit. The price: past it, `x^k` and `x^(k -> f64)` may differ in sign. Exact for every exponent waits for our own `pow` (ROADMAP.md, "Later").
