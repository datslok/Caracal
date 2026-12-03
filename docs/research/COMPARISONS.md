# Comparing numbers of two types by their true values

How to build the decided rule ([comparisons.md](../design/comparisons.md)): whole numbers of any two types, and a whole number against a decimal, compare by their true values. Researched Dec 3 2026.

## Whole against whole: Swift

Swift's standard library compares any two integer types correctly since Swift 4 (SE-0104), in `Integers.swift`, section "Heterogeneous comparison" ([source](https://github.com/swiftlang/swift/blob/main/stdlib/public/core/Integers.swift); [SE-0104](https://github.com/swiftlang/swift-evolution/blob/main/proposals/0104-improved-integers.md)). For `lhs < rhs`:

- **Same signedness:** the narrower side is widened to the wider type, exactly, and compared there.
- **Signed `lhs`, unsigned `rhs`:** if the signed type is strictly wider, `rhs` widens into it. Otherwise `lhs < 0 || Other(lhs) < rhs`: a negative signed value is below every unsigned one; a non-negative one fits the unsigned type.
- **Unsigned `lhs`, signed `rhs`:** the mirror, `rhs > 0 && lhs < Self(rhs)`.
- `==` has the same shape with `lhs >= 0 &&`; `!=`, `<=`, `>=` and `>` are built from `==` and `<`.

SE-0104 still refuses mixed arithmetic: "DOES NOT solve the integer promotion problem". Only comparisons mix.

**For Caracal:** the same cases, emitted while lowering. An equivalent, simpler form: widen both sides to a signed type one bit wider than either needs (`u64` against `i64` in `i65`, which LLVM handles as a two-register compare *(from memory)*). Same-sign pairs and mixed pairs narrower than 64 bits cost nothing beyond a widening; only `u64` against a signed type pays, one extra compare.

## Whole against decimal: Python

CPython's `float_richcompare` ([floatobject.c](https://github.com/python/cpython/blob/main/Objects/floatobject.c)) never converts the int first when that could round. Its comment: "we can falsely claim equality when low-order integer bits are lost by coercion to double". The steps:

- `inf` or `nan` against an int: compared as against 0, as any finite int lies between `-inf` and `inf`, and `nan` gives false (true for `!=`).
- Different signs: settled by the signs alone.
- An int of at most 48 bits: converted to a double, exactly, and compared plainly. (48, not 53: the code doesn't say why; any width up to 53 is exact.)
- Larger: compared by bit length first (`frexp` gives the float's); at the same length, a float with a fraction never equals the int, and its whole part is compared with the int as two ints.

So Python compares by exact value: the claim in comparisons.md holds.

**For Caracal** (no big ints at run time): with `n` an `i64` and `x` an `f64`:

- **Fast path:** if `|n| < 2⁵³`, `n -> f64` is exact; compare plainly. One check.
- **Slow path:** `x` is `nan`: false (`!=` true). `x ≥ 2⁶³`: `n < x`. `x < -2⁶³`: `n > x`. Otherwise `t = trunc(x)` fits an `i64` exactly; compare `n` with `t` as whole numbers, and if equal, `x`'s fraction (`x - t`, exact) decides. About ten instructions.
- `u64` the same with `0` and `2⁶⁴` as the bounds; an `f32` widens to `f64` exactly first.

Written once as a C++ function in the runtime, compiled to bitcode, LLVM inlines it; testable on its own.

## Written numbers out of the typed side's range

`lives: u8` then `lives < 300`: by true value always true; `lives < -1` always false. Today it's an error ("can't mix"), as a written number must fit the type it meets. Others:

- **Swift:** a literal takes the other side's type, so `300` against a `UInt8` is a compile error *(from memory)*.
- **Clang and GCC:** allowed, with a warning that the comparison is always true or false (`-Wtautological-constant-out-of-range-compare`, `-Wtype-limits`) *(from memory)*.
- **Python:** no sized ints, so the question doesn't arise.

## An f32 against an f64

Every `f32` is exactly an `f64`, so widening it compares by true value at the cost of one instruction. The surprise is `==`: the `f32` nearest 0.1 is 0.10000000149011612 as an `f64`, not the `f64` nearest 0.1.

- **Julia:** promotes the `Float32` to `Float64`; `0.1 == 0.1f0` is false ([Simon Byrne, JuliaCon 2018](https://simonbyrne.github.io/talks/juliacon2018), [Julia discourse](https://discourse.julialang.org/t/converting-float32-values-back-to-float64-without-introducing-nonzero-digits-at-the-end/113810)).
- **numpy:** upcasts to float64; `np.float32(0.1) == 0.1` is false ([numpy-discussion](https://mail.python.org/pipermail/numpy-discussion/2012-November/064463.html), [Stack Overflow](https://kiwix.lema.org/stackoverflow.com_en_all_2023-11/questions/44900912/numpy-s-float32-and-float-comparisons)).
- **C, C++:** the `float` becomes a `double` *(from memory)*, the same answer.
- **Rust, Swift:** an error until one side converts *(from memory)*.

## Written numbers inside the range, always true or false

`lives: u8` then `lives >= 0` or `lives <= 255`: the number fits, but every value gives the same answer. The classic slip is a countdown `while i >= 0` on an unsigned `i`, which never ends on its own.

- **Rust:** the `unused_comparisons` lint, on by default, "comparison is useless due to type limits"; its documented example is a `u8` compared `>= 0`, and its tests flag `u > 255` on a `u8` and `128 > bar()` for an `i8` ([rustc_lint docs](https://doc.rust-lang.org/stable/nightly-rustc/rustc_lint/types/static.UNUSED_COMPARISONS.html), [tests](https://sources.debian.org/src/rustc/1.88.0%2Bdfsg1-1/tests/ui/lint/lint-type-limits.stderr)).
- **GCC:** `-Wtype-limits`, in `-Wextra`: "comparison of unsigned expression >= 0 is always true", and "always true due to limited range of data type" for small types ([GCC's tests](https://gnu.googlesource.com/gcc/+/refs/heads/master/gcc/testsuite/gcc.dg/Wtype-limits-Wextra.c)). Complaints come from macros, where one line serves many types.
- **Clang:** `-Wtautological-unsigned-zero-compare`, off by default and not in `-Wall` or `-Wextra`; Linux and Chromium found it noisy in range checks of enums and macros ([Clang's tests](https://llvm.googlesource.com/clang/+/refs/heads/master/test/Sema/tautological-unsigned-zero-compare.c), [cfe-commits](https://lists.llvm.org/pipermail/cfe-commits/Week-of-Mon-20180101/214075.html)).
- **For Caracal:** the noise comes from one line serving many types; Caracal's functions made once per type warn only when the line is always so for every type, which answers it.
