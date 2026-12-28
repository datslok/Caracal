# Powers, `^`

Research for phase 3's step "Powers, `^`" (ROADMAP.md), following [NUMBER_RULES.md](NUMBER_RULES.md) §4: how to compute a decimal power with no C library, a decimal to a whole power, mixed types, whole-number overflow, and the special cases. Checked Dec 4 2026 against source code and official docs; anything unchecked is marked *(unconfirmed)*.

## 1. A decimal power with no C library: LLVM libc

- **LLVM's C library aims for every maths function correctly rounded,** in every rounding mode, so its "outputs are consistent across all platforms", tested against MPFR and CORE-MATH ([libc math](https://github.com/llvm/llvm-project/blob/main/libc/docs/math/index.md)). Correctly rounded means the one nearest number to the true answer, so any two correct implementations agree bit for bit.
- **`pow` (f64) is correctly rounded on LLVM's `main`, not in the release we build with** (found Dec 28 2026, §8): a fast path, Ziv's test, and a 128-bit fallback `pow_accurate` when the test can't decide; exact results and halfway cases are detected ([pow.h](https://github.com/llvm/llvm-project/blob/main/libc/src/__support/math/pow.h)). A `pow_fast` variant is under 1 ULP (at most 0.75 seen).
- **`powf` is correctly rounded by default** (`double_eval`: worked in f64, round-to-odd, exact cases detected); a smaller version only with `LIBC_MATH_SKIP_ACCURATE_PASS` ([powf.h](https://github.com/llvm/llvm-project/blob/main/libc/src/__support/math/powf.h)).
- **`sin`, `cos`, `log`, `exp` have the same accurate pass;** `sqrt` is exact by IEEE ([sqrt.h](https://github.com/llvm/llvm-project/blob/main/libc/src/__support/FPUtil/sqrt.h)). Relevant to the step "maths functions the milestone needs".
- **Usable as headers alone:** `libc/shared/math.h` re-exports each function from `src/__support/math/`. LLVM does exactly this itself: `APFloat.cpp` sets its own namespace and `LIBC_MATH_NO_ERRNO | LIBC_MATH_NO_EXCEPT`, then includes `shared/math.h` ([APFloat.cpp](https://github.com/llvm/llvm-project/blob/main/llvm/lib/Support/APFloat.cpp), [the shared library](https://github.com/llvm/llvm-project/blob/main/libc/src/math/docs/add_math_function.md)).
- **What it needs:** errno and fenv by default ([libc_common.h](https://github.com/llvm/llvm-project/blob/main/libc/shared/libc_common.h)), both turned off by those two flags; the rounding mode is read with a volatile-float trick, or pinned by `LIBC_MATH_HAS_ASSUME_ROUND_NEAREST_ONLY` ([rounding_mode.h](https://github.com/llvm/llvm-project/blob/main/libc/src/__support/FPUtil/rounding_mode.h)). Whether its `hdr/` includes compile freestanding on Windows: *(unconfirmed)*.
- **FMA:** `pow` takes another path without FMA, with wider error bounds; the result is still correctly rounded, so the same bits *(follows from correct rounding; no cross-target test found)*.
- **Size:** `pow.h` 506 lines, `pow_utils.h` 605, `pow_accurate_128.h` 190, a 128-entry double-double table, plus shared constants; `powf` about 1200 lines with a 128-entry triple-double table ([folder](https://github.com/llvm/llvm-project/tree/main/libc/src/__support/math)). Speed: published only for float functions, e.g. `expf` 9 cycles against glibc's 7; for `pow` none *(unconfirmed)*.
- **Not in MSYS2's LLVM package:** no `shared/math` headers under `ucrt64` or `clang64` (checked Dec 4 2026); they'd come from LLVM's source at our version.
- **Getting them** (checked Dec 4 2026): the `llvmorg-23.1.3` release has only the whole source, `llvm-project-23.1.3.src.tar.xz`, 179 MB, its SHA-256 published on GitHub; no `libc` archive. A shallow sparse git clone of `libc/` at the tag's commit (`0d261d1c…`) downloads 12.6 MB in about 4 s for the three folders the headers use: 6.2 MB of folder listings, the whole repository's, which a shallow fetch always takes (`--filter=tree:0` saves nothing), and 6.5 MB of their 1,658 files. The whole `libc/` folder is 45 MB, 7,755 files, about 8 s to fetch.
- **What `pow` and `powf` need** (checked Dec 4 2026, Clang 23.1.3, the runtime's flags): 149 headers, about 600 KB, all inside `libc/` (`src/__support/`, `hdr/`, `include/llvm-libc-macros/`, `include/llvm-libc-types/`), and only the compiler's own `stddef.h`, `stdint.h`, `stdbool.h`. Freestanding they need `LIBC_FULL_BUILD` (LLVM's own error numbers and macros, not the system's) and `LIBC_ERRNO_MODE_UNDEFINED`, included from `src/__support/math/`: `shared/libc_common.h` forces the system's `<errno.h>`. The bitcode then calls nothing outside but LLVM's intrinsics (`sqrt`, `roundeven`, `fmuladd`). GCC compiles the same headers hosted.
- **`llvm.fmuladd`** (checked Dec 4 2026): Clang contracts `a*b + c` by default, and LLVM libc's own build keeps that, adding `-mfma` on processors with FMA ([LLVMLibCCompileOptionRules.cmake](https://github.com/llvm/llvm-project/blob/0d261d1ca552c95a8f007e061c787ac7132fbcbc/libc/cmake/modules/LLVMLibCCompileOptionRules.cmake)): it tests "FMA everywhere" or "none". Our runtime's bitcode is built for x86-64-v2, so the no-FMA path, with 164 `llvm.fmuladd` left in `pow` and `powf`; a program compiled for an FMA processor fuses 142 of them, a mix LLVM never tests.
  - **Measured:** fused, unfused and `-ffp-contract=off` gave the same bits on 30 million inputs each for `pow` and `powf` (ordinary, near 1 with huge powers, any bit pattern, whole powers); a planted difference (Windows' `pow` in one place) was caught on 138,267 of a million. Speed alike: `pow` 16.6 ns all three, `powf` 5.6–5.7 ns.
  - **So:** `-ffp-contract=off` for the runtime costs nothing measured and makes the bits independent of the processor by construction, not only by test. GCC's build of it, for folding, targets plain x86-64, which has no FMA to fuse with; the flag there too keeps that true if the target ever rises.

**Others, for comparison:**

- **CORE-MATH** (MIT): correctly rounded `pow` and `powf`, but "only care[s] about correct rounding for regular numbers", not NaN, infinities or zero ([CORE-MATH](https://core-math.gitlabpages.inria.fr/)); glibc 2.42 and 2.44 took about 40 of its functions, not `pow`. The paper: Hubrecht, Jeannerod, Zimmermann, ARITH 2023, speed "close to" usual libraries ([HAL](https://hal-insu.archives-ouvertes.fr/GRID5000/hal-04159652v1)).
- **musl / ARM's `pow`:** at most 0.54 ULP, a table-driven log then exp; its pieces differ with and without FMA, so results can differ between CPUs ([pow.c](https://git.musl-libc.org/cgit/musl/plain/src/math/pow.c)); `powf` 0.82 ULP ([powf.c](https://git.musl-libc.org/cgit/musl/plain/src/math/powf.c)).

## 2. LLVM rewriting `pow`

- **Without fast-maths flags** LLVM rewrites `pow(1, y)` → 1, `pow(x, ±0)` → 1, `pow(x, 1)` → x, `pow(x, -1)` → 1/x, `pow(x, 2)` → x·x, `pow(x, 0.5)` → `sqrt` guarded for `-inf` and `-0`, `pow(10, x)` → `exp10`, `pow(2ⁿ, x)` → `exp2` ([SimplifyLibCalls.cpp](https://github.com/llvm/llvm-project/blob/main/llvm/lib/Transforms/Utils/SimplifyLibCalls.cpp)). The identities equal a correctly rounded `pow`; the `exp10` and `exp2` ones hand the work to another function.
- **Folding written numbers uses the compiler machine's own C library:** `ConstantFoldBinaryFP` calls the host's `pow`, for `pow`, `powf` and `llvm.pow`, and `powf` is worked in f64 then rounded, rounding twice ([ConstantFolding.cpp](https://github.com/llvm/llvm-project/blob/main/llvm/lib/Analysis/ConstantFolding.cpp)). So the answer would depend on where Caracal was built, against rule 9.
- **`llvm.pow`** "returns the same value as a corresponding libm pow" ([LangRef](https://github.com/llvm/llvm-project/blob/main/llvm/docs/LangRef.md)). `llvm.powi` isn't reproducible at all ([NUMBER_RULES.md](NUMBER_RULES.md) §4).
- **A function under its own name is left alone:** the rewrites fire only on names LLVM's library info knows, or on the intrinsics *(from reading the code; not tested)*.

## 3. A decimal to a whole power

| Language | `x^3`, whole exponent | Same bits as `x^3.0`? |
|---|---|---|
| Julia | 0, 1, 2 written out; up to about 2¹³ "compensated squaring" keeping each product exact as a high and low pair; 3 is `x*x*x` "to keep compatibility with literal_pow"; beyond, log and exp ([pow.jl](https://raw.githubusercontent.com/JuliaLang/julia/master/base/special/pow.jl)) | yes: a whole-valued decimal exponent takes the same path |
| Rust | `powi(i32)` is `llvm.powi`, plain squaring ([powidf2.c](https://raw.githubusercontent.com/llvm/llvm-project/main/compiler-rt/lib/builtins/powidf2.c)) | no: "not guaranteed to agree" ([f64](https://raw.githubusercontent.com/rust-lang/rust/master/library/std/src/num/f64.rs)) |
| Nim | 0–3 written out, then squaring; a decimal exponent calls C's `pow` ([math.nim](https://raw.githubusercontent.com/nim-lang/Nim/devel/lib/pure/math.nim)) | no |
| Mojo | 2 and 3 written out, then plain squaring; a whole-valued decimal below 2³¹ also squares ([simd.mojo](https://raw.githubusercontent.com/modular/modular/main/Mojo/stdlib/std/simd.mojo)) | yes |
| Python, C++, Swift Numerics | the exponent made a double, then C's `pow` ([floatobject.c](https://raw.githubusercontent.com/python/cpython/main/Objects/floatobject.c), [cppreference](https://en.cppreference.com/w/cpp/numeric/math/pow.html), [Double+Real.swift](https://raw.githubusercontent.com/apple/swift-numerics/main/Sources/RealModule/Double+Real.swift)) | yes |
| Zig, Odin | no decimal-to-whole power; `pow` takes one type ([pow.zig](https://raw.githubusercontent.com/ziglang/zig/master/lib/std/math/pow.zig), [math_basic.odin](https://raw.githubusercontent.com/odin-lang/Odin/master/core/math/math_basic.odin)) | — |

- **Julia's `literal_pow`** for a written exponent: 0 → `one(x)`, 1 → `x`, 2 → `x*x`, 3 → `x*x*x`, -1 → `inv(x)`, -2 → `inv(x)` squared ([intfuncs.jl](https://raw.githubusercontent.com/JuliaLang/julia/master/base/intfuncs.jl)). `x*x*x` rounds twice, so it can differ from the correctly rounded cube by one ULP.
- **Exact rewrites:** x·x, 1/x and `sqrt` are each one correctly rounded step, so they equal a correctly rounded `pow(x, 2)`, `pow(x, -1)` and `pow(x, 0.5)` (`-0` and `-inf` aside for `sqrt`); `x*x*x` doesn't.

## 4. Mixed types

- **Exponent type:** Julia takes any integer type, the result the base's ([intfuncs.jl](https://raw.githubusercontent.com/JuliaLang/julia/master/base/intfuncs.jl)); Mojo any integer type, the base's ([simd.mojo](https://raw.githubusercontent.com/modular/modular/main/Mojo/stdlib/std/simd.mojo)); Nim `Natural`, the base's ([math.nim](https://raw.githubusercontent.com/nim-lang/Nim/devel/lib/pure/math.nim)); Rust only `u32` for whole numbers and `i32` for `powi` ([uint_macros.rs](https://raw.githubusercontent.com/rust-lang/rust/master/library/core/src/num/uint_macros.rs)); Zig the same type for both ([powi.zig](https://raw.githubusercontent.com/ziglang/zig/master/lib/std/math/powi.zig)).
- **A whole base, a decimal power (`2^0.5`):** Julia, Nim, Python, C++ and Fortran give a decimal; Mojo refuses, "an integer cannot be raised to a floating point power; use a floating point base"; Rust and Zig can't express it.
- **Compound `^=`:** Julia and Python rebind, so `n ^= 0.5` makes `n` a decimal ([manual](https://raw.githubusercontent.com/JuliaLang/julia/master/doc/src/manual/mathematical-operations.md), [longobject.c](https://raw.githubusercontent.com/python/cpython/main/Objects/longobject.c)); Mojo's `__ipow__` keeps the type, taking only `Int`.

## 5. Whole-number overflow

- **Rust `checked_pow`:** `exp == 0` gives 1; a power-of-two base known while compiling is a checked shift; otherwise square and multiply with `checked_mul` on each, the last multiply apart so nothing is squared needlessly; `strict_pow` panics ([uint_macros.rs](https://raw.githubusercontent.com/rust-lang/rust/master/library/core/src/num/uint_macros.rs)).
- **Zig `powi`:** first y = 0 → 1, x = 1 → 1, x = −1 → ±1, x = 0 → 0; for |x| ≥ 2 an exponent at least the bit width overflows at once, so the loop runs at most about 6 squarings; then `@mulWithOverflow` on each ([powi.zig](https://raw.githubusercontent.com/ziglang/zig/master/lib/std/math/powi.zig)).
- **Julia:** `^` wraps; `checked_pow` checks every multiply, with "a perceptible performance penalty" ([checked.jl](https://raw.githubusercontent.com/JuliaLang/julia/master/base/checked.jl)).
- None uses a table of largest exponents per base.

## 6. Special cases

- **`0^0` is 1** for whole numbers and decimals in Julia, Rust, Zig, Nim, Mojo and Python (Python: "v**0 is 1, even 0**0"); Swift Numerics' `pow(Double, Double)` gives NaN. IEEE 754's `pown` and C's Annex F give 1; only `powr` calls it invalid.
- **C's Annex F** ([cppreference](https://en.cppreference.com/w/c/numeric/math/pow)): `pow(x, ±0)` is 1 even for NaN `x`, `pow(1, y)` is 1 even for NaN `y`, `pow(-1, ±inf)` is 1; a negative base to a non-whole power is NaN, so `(-8)^(1/3)` is NaN while `(-2)^3.0` is -8; `pow(±0, y)` for a negative odd whole `y` is ±inf, other negative `y` +inf.
- **IEEE 754-2019** has three: `pow`, `pown` (a whole exponent, defined for negative bases) and `powr` (refuses negative bases and `0^0`, `inf^0`, `1^inf`) ([background](https://grouper.ieee.org/groups/msc/ANSI_IEEE-Std-754-2019/background/power.txt)); an erratum on `pow(+1, qNaN)` and `pow(inf, 0)` ([errata](https://speleotrove.com/misc/IEEE754-errata-2019.html)).
- **Fortran:** a whole number to a negative whole power is `1/(x**ABS(y))` in whole division, so `2**(-3)` is 0 ([F2018](https://j3-fortran.org/doc/year/18/18-007r1.pdf) §10.1.5.2).

## 7. Measured (Dec 4 2026)

LLVM libc at `llvmorg-23.1.3` (our LLVM), Clang 23.1.3 `-O2`, `LIBC_MATH_NO_ERRNO | LIBC_MATH_NO_EXCEPT`, each function called through a non-inlined wrapper; 2²⁰ inputs ten times, bases uniform in [0.5, 100], powers in [−3, 3]; "Windows" is the `pow` MinGW's UCRT64 links. One run on the user's machine, so a guide, not a benchmark suite.

| Per call | plain x86-64 | with FMA (`-march=native`) |
|---|---|---|
| `x*x`, for scale | 1.0 ns | 1.0 ns |
| LLVM libc `pow` | 14.4 ns | 13.4 ns |
| Windows `pow` | 9.3 ns | 10.0 ns |
| LLVM libc `powf` | 10.0 ns | 5.4 ns |
| Windows `powf` | 6.7 ns | 6.4 ns |

- **Last-bit differences out of 2²⁰:** Windows' `pow` against LLVM's 5,613 (0.5%), read then as Windows' misses, though LLVM's misses more (§8); `powf` 103; `x*x*x` against the correctly rounded cube 275,441 (26%).
- **LLVM's faster settings gain nothing for `pow`:** `LIBC_MATH_SKIP_ACCURATE_PASS` (may miss the nearest) 14.7 and 13.6 ns, `LIBC_MATH_ASSUME_ROUND_NEAREST_ONLY` 15.8 and 13.6 ns, both 14.5 and 13.7, all within noise of the correctly rounded 14.4 and 13.4; same last-bit counts on these inputs. `powf` with the skip: 12.6 ns plain (slower), 4.4 ns with FMA. So correct rounding's cost is in its careful fast path, not the rarely run 128-bit check.

## What it means for Caracal

- **Correctly rounded powers make rule 9 free:** the one nearest number is the same on every system, CPU and build, and equals the exact rewrites (x·x, 1/x, `sqrt`). LLVM libc gives that as headers, LLVM's own code, under our own function names so LLVM neither rewrites nor folds them with the host's library.
- **Decided** (the user's choice, Dec 4 2026, [powers.md](../design/powers.md)): correctly rounded, LLVM libc's now, our own later; `x^3` correctly rounded too, with a fast whole-power function by name.
- **Decided too:** any whole exponent type, the answer the base's type.
- **A whole base with a decimal power** follows the rule that a whole number meeting a decimal becomes that decimal's type (the user's choice, Dec 4 2026): `n^0.5` is an `f64`, as Julia gives.

## 8. Our powers miss the nearest (Dec 28 2026)

Found while asking why the planets lose to C++. 200,000 numbers uniform in [0, 10), each answer against Python's exact fractions:

| Not the nearest `f64` | `x³` | `x⁵` |
|---|---|---|
| Ours, x86-64-v2 | 1110 | 982 |
| Ours, built with FMA | 1106 | 974 |
| Windows' `pow` | 95 | not tried |

- **An example:** 6.796823049002196³ gives 313.9914992230795 in a built program; the nearest is 313.99149922307953, which `fastPower` gives.
- **Why:** §1 was read from LLVM's `main`. The `pow.h` we pin, 23.1.3's, ends after its fast path, with no Ziv's test and no `pow_accurate`. With and without FMA it gives different bits, so rule 9 fails on another processor too.
- **`powf` wasn't checked.** `sin` was: 0 of 200,000 wrong against 200-bit maths, and the same bits with FMA and without on 5 million. `cos` wasn't.
- **An idea for small whole powers, not tried:** a decimal is a 53-bit whole number times a power of two, so its cube has at most 159 bits and can be worked out exactly and rounded once; `x⁵` needs 265.

## 9. The fix, tried (Dec 28 2026)

The pin then, 23.1.3, against LLVM's `main` of Dec 28 2026, the pin since (`c0d4a97f99`), both built with Clang 23.1.3 for x86-64-v2 and v3. The truth is MPFR 4.2.1's correctly rounded answer (`gmpy2`, in the trial only), compared bit for bit, a million numbers a row but for the last. v2 and v3 miss about as often.

| `f64` answers not the nearest | Ours now | LLVM's newest | Windows |
|---|---|---|---|
| `x³`, `x⁵`, `x^n`, `x^y` in everyday sizes | 5,300 to 5,500 each | 0 | 500 to 550 |
| `x^-n`, n from 2 to 40 | 12,229 | 0 | 526 |
| `10^y` | 17,462 | 0 | 495 |
| Near 1, to a huge power | 142,265 | 0 | 242 |
| Any bits to any bits | 357,103 | 0 | 4 |
| Exact or halfway answers, 30,759 of them | 803 | 0 | 594 |

- **Ours is plainly wrong for huge exponents,** in a built program: `2.5^1e30` prints `-inf` for `inf`, and `2.5^-1e30` prints `2.931620664205113e-258` for `0.0`.
- **`powf`** misses 12 of 7,894 exact or halfway answers (`72361^1.5`) and 1 of a million `x^±1.5`, `x^2.5`; the newest none. **`sin`** misses 496 of 3 million without FMA, the first seen near 1e-307; the newest none. `cos`, `sinf` and `cosf` miss none in either.
- **The newest's only difference from MPFR:** 7 `f64` and 104 `f32` powers of a `nan` to the power 0 gave `nan`, not 1: signalling `nan`s, by the code; MPFR has one kind of `nan`.
- **No release has it:** `pow` became correctly rounded on `main` on Sep 19 2026 ([#222827](https://github.com/llvm/llvm-project/pull/222827)), `powf`'s exact cases on Oct 5 ([#226588](https://github.com/llvm/llvm-project/pull/226588)); 23.1.8's `pow.h` (Dec 15) is 23.1.3's to the byte.
- **It fits our build:** the runtime's own flags, nothing asked from outside; GCC's build and Clang's gave the same bits on 5 million each of `pow`, `powf`, `sin` and `cos`. The code and tables of `decimal_power.cpp` grow from 23.6 to 39.9 KB.

**Small whole powers of our own:** the power carried as two decimals, a value and its error, rounded once; where the error can't tell which side of the middle it is, the newest `pow` is asked. `x^n` for n = 3 to 8, 12, -2, -3 and -6: 0 of 1,750,000 wrong each, with FMA and without; asked 0 times in a million everyday numbers. It replaces §8's idea of whole numbers. `f32` wasn't tried.

| Time a call (laptop) | v2, as now | with FMA |
|---|---|---|
| `x*x*x`, not the nearest | 1.0 ns | not tried |
| Our own `x³`, `x⁵`, `x⁸`, `x¹²` | 6.5, 12.1, 11.7, 17.1 ns | 2.7, 3.7, 4.8, 6.6 ns |
| Our own `x⁻³` | 13.4 ns | 5.4 ns |
| `pow(x, 3)`: pinned, newest | 23.5, 25.6 ns | 21.8, 18.6 ns |
| `powf(x, 3)`: pinned, newest | 20.5, 14.3 ns | 17.0, 11.3 ns |
| Windows' `pow(x, 3)` | 16.9 ns | |

**The planets, a pair of bodies, in C++ with each cube:** `r*r*r` 4.9 ns, Windows' `pow` 19.3, ours now 25.2, the newest 31.0, our own cube 12.3 (8.7 with FMA).
