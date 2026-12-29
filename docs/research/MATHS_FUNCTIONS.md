# Maths functions: `sqrt`, `sin`, `cos`, `floor`, `round`, `trunc`, `clamp`, `fastPower`

Research for phase 3's step "maths functions the milestone needs" (Dec 6 2026). Already decided elsewhere: `floor`, `round` and `trunc` return whole numbers, as `->` never turns a decimal into one ([numbers.md](../design/numbers.md)); `√` means `sqrt` ([names.md](../design/names.md)); decimal powers are correctly rounded through LLVM libc ([powers.md](../design/powers.md)); `x^0.5` is `sqrt`; the fast whole-power function waits for its name here.

## 1. Rounding ties: what `round(2.5)` gives

| Language | `round(2.5)`, `round(-2.5)` | Other modes | Digits |
|---|---|---|---|
| Python | 2, -2: "rounding is done toward the even choice (so … round(0.5) and round(-0.5) are 0, and round(1.5) is 2)" ([functions](https://docs.python.org/3/library/functions.html#round)) | none | `round(x, 2)`; "round(2.675, 2) gives 2.67" |
| numpy | even: `np.round([.5, 1.5, 2.5, 3.5, 4.5])` is `[0., 2., 2., 4., 4.]` ([round](https://numpy.org/doc/stable/reference/generated/numpy.round.html)) | none | `decimals` |
| Julia | even: "ties (fractional values of 0.5) being rounded to the nearest even integer" ([math](https://docs.julialang.org/en/v1/base/math/)) | `RoundNearestTiesAway` ("C/C++ round behaviour"), `RoundNearestTiesUp` | `digits=` keyword |
| Rust | 3, -3: "If a value is half-way between two integers, round away from 0.0"; `round_ties_even` for even ([f64](https://doc.rust-lang.org/std/primitive.f64.html)) | by method name | none |
| C, C++ | away from zero *(from memory)* | `nearbyint` follows the current mode | none |

- **Ties to even is IEEE 754's default rounding** and has no bias: halves go up as often as down, so sums of rounded values don't drift *(from memory)*. Ties away is what school teaches.
- **On the machine:** both are one SSE4.1 `roundsd` on x86-64-v2, which Caracal targets ([building.md](../design/building.md)); LLVM has `llvm.roundeven` and `llvm.round` *(from memory; LangRef not read, its page too long for the fetch)*.

## 2. Whole numbers from decimals: what doesn't fit

- **Python:** `round(x)` with no digits "is an integer"; `math.floor` delegates to `__floor__`, "which should return an Integral value" ([math](https://docs.python.org/3/library/math.html)). Python's int grows, so only `nan` and `inf` fail *(from memory: ValueError and OverflowError)*.
- **Julia:** `round(Int, 1.7)` is 2; "An InexactError will be thrown if the value is not representable by T"; `floor(T, x)` alike; `unsafe_trunc` returns "an arbitrary value" ([math](https://docs.julialang.org/en/v1/base/math/)). Plain `floor(x)` stays a float.
- **Rust:** `floor`, `round`, `trunc` return `f64`; `as` saturates: "NaN will return 0", out of range "will saturate to the maximum value" ([reference](https://doc.rust-lang.org/reference/expressions/operator-expr.html#numeric-cast)).
- **Swift's `Int(x)` traps when out of range; Zig's `@intFromFloat` is checked illegal behaviour** *(both from memory; their pages didn't load)*.
- **LLVM's `fptosi` gives poison when the value doesn't fit; `llvm.fptosi.sat` saturates** *(from memory)*, so the check is the compiler's, as for `->` between whole types.

## 3. `sqrt` of a negative number, and of a whole number

| Language | `sqrt(-1.0)` |
|---|---|
| Python | ValueError: "will raise ValueError for invalid operations like sqrt(-1.0)" ([math](https://docs.python.org/3/library/math.html)) |
| Julia | DomainError: "sqrt was called with a negative real argument but will only return a complex result if called with a complex argument" ([math](https://docs.julialang.org/en/v1/base/math/)) |
| numpy | nan: "negative elements returning nan" ([sqrt](https://numpy.org/doc/stable/reference/generated/numpy.sqrt.html)) |
| Rust | nan: "Returns NaN if self is a negative number other than -0.0" ([f64](https://doc.rust-lang.org/std/primitive.f64.html)) |
| C, IEEE 754 | nan, the invalid flag raised *(from memory)* |

- **Whole-number square roots:** Python's `math.isqrt`, "the floor of the exact square root of n" ([math.integer](https://docs.python.org/3/library/math.integer.html)); Julia's `isqrt`. `sqrt(2)` of a whole number gives a float in Python and Julia *(from memory)*.
- **`sqrt` is exact by IEEE,** one `sqrtsd` instruction, the same bits everywhere ([POWERS.md](POWERS.md)).

## 4. `sin` and `cos`: correctly rounded, at what cost

- **LLVM libc marks `sin`, `cos` and `sincos` correctly rounded,** f32 and f64: "`✓` indicates correctly rounded for all four rounding modes" ([status](https://libc.llvm.org/headers/math.html); the row read through a summary, so checked again below by measurement).
- **All are headers in our pinned copy** (`llvmorg-23.1.3`): `sin.h`, `cos.h`, `sincos.h`, `sinf.h`, `cosf.h`, `sincosf.h` in `src/__support/math/`. `sin.h` runs a fast pass, then Ziv's test, then `sin_accurate` with 128-bit range reduction when the test can't decide.
- **CORE-MATH has correctly rounded binary64 `sin` and `cos` with proofs;** glibc 2.42 and 2.44 took other functions of it, not these ([CORE-MATH](https://core-math.gitlabpages.inria.fr/)).
- **LLVM libc's published figures** (Ryzen 1700, glibc as reference): `cosf` 13 clocks throughput against glibc's 32; latency 53 against 59 ([index](https://github.com/llvm/llvm-project/blob/main/libc/docs/math/index.md)). No f64 figures published.

### Measured (Dec 6 2026)

As for `pow` ([POWERS.md](POWERS.md) §7): LLVM libc at `llvmorg-23.1.3`, Clang 23.1.3 `-O2 -ffp-contract=off`, `LIBC_MATH_NO_ERRNO | LIBC_MATH_NO_EXCEPT`, each call through a non-inlined wrapper, 2²⁰ inputs uniform in [−10, 10] ten times; "Windows" is MinGW's UCRT64. One run on the user's machine: a guide.

| Per call | plain x86-64 | with FMA (`-march=native`) | plain, inputs in [−10⁶, 10⁶] |
|---|---|---|---|
| `x*x`, for scale | 2.5 ns | 2.5 ns | 2.4 ns |
| LLVM libc `sin`, `cos` | 15.2, 15.0 ns | 6.2, 6.2 ns | 25.4, 25.1 ns |
| Windows `sin`, `cos` | 8.9, 8.4 ns | 8.7, 8.4 ns | 8.7, 8.3 ns |
| LLVM libc `sinf`, `cosf` | 5.5, 6.2 ns | 2.5, 2.5 ns | 5.4, 6.2 ns |
| Windows `sinf`, `cosf` | 8.4, 8.6 ns | 8.3, 8.6 ns | 8.4, 9.0 ns |

- **Windows' answers differ in the last bit** for 31,962 `sin` and 32,999 `cos` inputs of 2²⁰ (3%), 1,280 `sinf` and 1,317 `cosf` (0.1%): Windows' aren't correctly rounded. LLVM's give the same bits with FMA and without.
- **So:** correctly rounded `sin` costs about 1.7 times Windows' on plain x86-64, and is faster than it where FMA is (x86-64-v3, processors from about 2013 *(from memory)*); `sinf` is faster either way. Large angles cost more (25 ns): reducing them exactly is the work.
- **Skipping the accurate pass gains about 10%:** with `LIBC_MATH_SKIP_ACCURATE_PASS` in `LIBC_MATH` (a bare define does nothing: `sin.h` reads `LIBC_MATH_HAS_SKIP_ACCURATE_PASS`, set from that bit), `sin` and `cos` take 13.7 and 13.8 ns plain, 5.6 and 5.7 ns with FMA, against 15.2 and 14.9, 6.2 and 6.2; `cos` then misses the nearest on 2 inputs of 2²⁰ more. As for `pow`, the cost is the careful fast path, not the rare accurate one.

## 5. `clamp`

| Language | Form | `low > high` | NaN |
|---|---|---|---|
| Rust | `x.clamp(min, max)`; `clamp_to(range)` "nightly-only experimental" ([Ord](https://doc.rust-lang.org/std/cmp/trait.Ord.html#method.clamp)) | "Panics if `min > max`" | NaN in gives NaN; a NaN bound panics (summary of [f64](https://doc.rust-lang.org/std/primitive.f64.html#method.clamp)) |
| C++ | `std::clamp(v, lo, hi)` | "the behavior is undefined" | "If `NaN` is avoided, `T` can be a floating-point type" ([cppreference](https://en.cppreference.com/w/cpp/algorithm/clamp)) |
| Kotlin | `x.coerceIn(lo, hi)` and `x.coerceIn(range)`: `10.coerceIn(1..100)` | "will fail with IllegalArgumentException" | a NaN end throws ([coerceIn](https://kotlinlang.org/api/core/kotlin-stdlib/kotlin.ranges/coerce-in.html)) |
| Julia | `clamp(x, lo, hi)`, and `clamp(x::Integer, r::AbstractUnitRange)` | no rule; an example gives `[6, 6, 10]` | not said ([math](https://docs.julialang.org/en/v1/base/math/#Base.clamp)) |
| Swift | `x.clamped(to: 0...255)` *(from memory; page gone)* | a range can't be made backwards *(from memory)* | |
| numpy | `np.clip(a, a_min, a_max)` | "No check is performed"; all `a_max` ([clip](https://numpy.org/doc/stable/reference/generated/numpy.clip.html)) | |
| Odin | builtin `clamp(v, minimum, maximum)` ([builtin](https://pkg.odin-lang.org/base/builtin/)) | not said | |
| GLSL | `clamp(x, minVal, maxVal)` ([Khronos](https://registry.khronos.org/OpenGL-Refpages/gl4/html/clamp.xhtml)) | | |
| Mojo | `clamp(val, lower_bound, upper_bound)` on SIMD ([clamp](https://mojolang.org/docs/std/math/math/clamp/)) | | |
| Python | none: no `math.clamp` | | |

- **Two shapes:** three numbers (C++, GLSL, Julia, Odin, Rust), or a value and a range (Kotlin, Swift, Julia's for whole numbers, Rust's experimental one).

## 6. A whole power by repeated squaring

- **Rust `powi(self, n: i32)`:** "generally faster than using `powf`"; "results are not guaranteed to agree"; precision "non-deterministic", varying by platform and version ([f64](https://doc.rust-lang.org/std/primitive.f64.html#method.powi)).
- **Julia `power_by_squaring(x_, p::Integer; mul=*)`,** internal, no docstring; `literal_pow` for a written exponent ([intfuncs.jl](https://github.com/JuliaLang/julia/blob/master/base/intfuncs.jl)).
- **Mojo** `pow(base: SIMD, exp: Int)` ([pow](https://mojolang.org/docs/std/math/math/pow/)); **Zig** `std.math.powi` for whole numbers *(from memory; page empty)*; **Odin** none but `pow2_f64`; **Python** `math.pow` converts to float.
- Caracal's own squaring loop already exists for whole numbers (`power-whole`): the decimal one is the same loop on decimals, so its bits are fixed by Caracal, not by a platform, unlike Rust's.
- **Measured (Dec 8 2026):** how far from the true power, in steps between neighbouring f64s, mean and (worst); exact fractions as the truth, x uniform in [0.6, 1.9], 20,000 of them (3,000 for 100, 200 for 1000):

  | n | squaring | one by one | x⁻ⁿ as 1/(xⁿ) | x⁻ⁿ as (1/x)ⁿ |
  |---|---|---|---|---|
  | 3 | 0.34 (1.3) | 0.34 (1.3) | 0.43 (2.2) | 0.86 (3.1) |
  | 8 | 1.1 (4.7) | 0.64 (3.7) | 1.2 (6.4) | 2.4 (10.6) |
  | 16 | 2.3 (9.7) | 0.94 (5.8) | 2.3 (11.9) | 4.7 (20.7) |
  | 100 | 14 (60) | 2.5 (13) | 14 (65) | 30 (134) |
  | 1000 | 155 (610) | 7.6 (38) | 157 (623) | 286 (1243) |

  Each squaring doubles the error so far, so squaring is faster (x¹⁰⁰: 8 multiplications, not 99) but less close. 1/(xⁿ) is about twice as close as (1/x)ⁿ, but gives 0 once xⁿ is past the largest f64: 10⁻³¹⁰ comes out 0.0, not 1e-310.

## 7. Imported or built in

- **Python:** `from math import sqrt`; **Mojo:** `from std.math import floor` ([math](https://mojolang.org/docs/std/math/math/)); **Odin:** `import "core:math"`, but `clamp`, `min`, `max` builtin ([builtin](https://pkg.odin-lang.org/base/builtin/)); **Rust:** methods, no import; **Julia:** `sqrt`, `sin`, `floor` in `Base`, no import *(from memory)*.
- Caracal's design examples already write `sqrt(length / g)` and `plot(t, sin(t))` with no import ([functions.md](../design/functions.md), [plotting.md](../design/plotting.md)).

## What it means for Caracal

- **Correctly rounded `sin` and `cos` keep rule 9 at a small price:** the same bits on every machine, as `pow`; 15 ns where Windows takes 9, and faster than Windows with FMA. `sqrt`, `floor`, `round`, `trunc` are single exact instructions, no choice to make.
- **Open for the user, one at a time:** `round`'s ties; a decimal too big or `nan` for a whole number; `sqrt(-1.0)`; `clamp`'s shape and its `low > high`; the fast power's name; built in or imported.

## 8. The sine with FMA, in the benchmark (Dec 28 2026)

The area under a sine, one strip, quick runs on the laptop, best of 5: Caracal 24.9 ns; the same exact sine built with FMA 13.7, the same bits; C++ with Windows' `sin` 7.6. So FMA chosen while running, built since (below), gives up nothing; a `fastSin` by name, left open in [maths.md](../design/maths.md), would be for the rest, and waits (the user's choice, Dec 28 2026, [powers.md](../design/powers.md)).

### Chosen while running (Dec 29 2026)

A trial on the laptop, 3 million angles from 0 to π, best of 9 rounds, twice; LLVM libc at our pin, Clang 23.1.3, each call to a function in another file.

| ns a call | x86-64-v2 | v2 with FMA | x86-64-v3 | Chosen while running | Windows |
|---|---|---|---|---|---|
| `sin` | 15.8 | 8.2 | 8.3 | 8.1 | 4.3 |
| `sinf` | 3.9 | 2.8 | 2.8 | 3.0 | not timed |

- **The same bits:** `sin` and `cos` of every finite f32, and of 480 million f64s, half of them any bits, half within ±20: none differ.
- **FMA alone is as quick as all of v3,** so only FMA is asked for.
- **How to ask,** as LLVM's own runtime does ([x86.c](https://github.com/llvm/llvm-project/blob/llvmorg-23.1.3/compiler-rt/lib/builtins/cpu_model/x86.c)): `cpuid` for FMA, AVX and `xgetbv` itself, then `xgetbv` for whether the system keeps AVX's registers when it switches programs. LLVM sets FMA by the processor's bit alone and AVX by both; we ask for both.
- **In a Caracal program,** 100 million strips under a sine: 1.89 s before, 1.01 s after, the same answer; the program 40.4 KB before, 49.7 KB after.
