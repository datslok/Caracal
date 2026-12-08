#pragma once

/*
 * The code Caracal's programs carry beyond their own lines (docs/architecture/runtime.md): freestanding C++ with no
 * C library and no includes. Clang compiles it to LLVM bitcode that lowering merges into each program using it; GCC
 * compiles the same files into the compiler, so folding written numbers gives exactly what the program would.
 * Each function a program calls is extern "C", so lowering finds it by its plain name.
 */

namespace runtime {

// A printed decimal's longest text, "-2.2250738585072014e-308" (24 bytes), with room to spare.
inline constexpr int decimalTextBytes = 32;

// value = digits 10^exponent, with no trailing zeros in the digits.
struct ShortestDecimal {
    unsigned long long digits;
    int exponent;
};

// The shortest digits that read back to a positive, finite value; the closest of them when several are as short
// (Schubfach's method, docs/architecture/runtime.md).
ShortestDecimal shortestDecimal(double positive);
ShortestDecimal shortestDecimal(float positive);

extern "C" {

// The decimal as `print` shows it (docs/design/numbers.md): `3.0`, `0.1`, `1e16`, `1e-5`, `inf`, `nan`; written to
// the text, at most decimalTextBytes, and its length returned.
int caracalFormatDecimal(double value, char* text);

// An f32 the same way, an exponent from 10^8 up rather than 10^16 (docs/design/numbers.md).
int caracalFormatF32(float value, char* text);

// Python's `//` on decimals: a // b rounded down, so (a // b) * b + a % b is a, as near as decimals allow. A zero
// divisor follows IEEE: floor(a / 0.0), so inf, -inf or nan (docs/design/numbers.md).
double caracalFloorDivide(double dividend, double divisor);

// Python's `%` on decimals: the remainder takes the divisor's sign; by a zero divisor, nan.
double caracalRemainder(double dividend, double divisor);

// C's fmod, exact: the remainder of dividend / divisor taking the dividend's sign.
double caracalFmod(double dividend, double divisor);

// `//` and `%` on f32s, as the f64 ones.
float caracalFloorDivideF32(float dividend, float divisor);
float caracalRemainderF32(float dividend, float divisor);

// A whole number against a decimal by their true values, never rounding the whole number first, as Python compares
// them (docs/design/comparisons.md): one of the orders below, unordered when the decimal is nan.
int caracalCompareWholeDecimal(long long whole, double decimal);
int caracalCompareUnsignedDecimal(unsigned long long whole, double decimal);

// base^exponent for a whole type from smallest to largest (docs/design/powers.md): 1 and the power written to *power
// if it fits, 0 if not. The exponent is never negative: lowering stops the program first.
int caracalWholePower(long long base, unsigned long long exponent, long long smallest, long long largest,
                      long long* power);
int caracalUnsignedPower(unsigned long long base, unsigned long long exponent, unsigned long long largest,
                         unsigned long long* power);

// A decimal to a decimal power, correctly rounded: the one nearest decimal to the true value, by LLVM libc
// (docs/design/powers.md), so the same bits on every machine and in folding.
double caracalPower(double base, double exponent);
float caracalPowerF32(float base, float exponent);

// A decimal to a whole power, correctly rounded while the exponent is exact as a decimal (to 2^53, 2^24 in an f32);
// past that it rounds, but an odd one still gives a negative base its sign (the user's rule, docs/design/powers.md).
double caracalPowerWhole(double base, long long exponent);
double caracalPowerUnsigned(double base, unsigned long long exponent);
float caracalPowerWholeF32(float base, long long exponent);
float caracalPowerUnsignedF32(float base, unsigned long long exponent);

// The same by repeated squaring (`fastPower`, docs/design/maths.md): always the same multiplications in the same
// order, so the same bits everywhere, but maybe a few last digits off; a negative power is 1 over the positive one.
double caracalFastPowerWhole(double base, long long exponent);
double caracalFastPowerUnsigned(double base, unsigned long long exponent);
float caracalFastPowerWholeF32(float base, long long exponent);
float caracalFastPowerUnsignedF32(float base, unsigned long long exponent);

// Sines and cosines, correctly rounded by LLVM libc (docs/design/maths.md): the same bits on every machine and in
// folding.
double caracalSine(double x);
float caracalSineF32(float x);
double caracalCosine(double x);
float caracalCosineF32(float x);
}

// The answers of the comparisons above: the whole number is less than, equal to or greater than the decimal. Lowering
// turns them into true or false, so each comparison is one test of the answer.
inline constexpr int orderLess = -1;
inline constexpr int orderEqual = 0;
inline constexpr int orderGreater = 1;
inline constexpr int orderUnordered = 2;

} // namespace runtime
