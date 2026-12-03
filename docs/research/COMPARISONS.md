# Comparing numbers of two types by their true values

How to build the decided rule (docs/design/numbers.md): whole numbers of any two types, and a whole number against a decimal, compare by their true values. Researched Dec 3 2026.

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

So Python compares by exact value: the claim in numbers.md holds.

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
