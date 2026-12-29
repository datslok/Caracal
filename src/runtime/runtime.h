#pragma once

/*
 * The code Caracal's programs carry beyond their own lines (docs/architecture/runtime.md): freestanding C++ with no
 * C library and no includes. Clang compiles it to bitcode or machine code that goes into each program using it; GCC
 * compiles the same files into the compiler, so folding written numbers gives exactly what the program would.
 * Each function a program calls is extern "C", so lowering finds it by its plain name.
 */

namespace runtime {

// A new list's first room in bytes, one cache line, and at least one element (the user's choice,
// docs/design/list-printing.md).
inline constexpr unsigned long long firstListRoomBytes = 64;

// A list longer than this prints as a summary, its first and last listSummaryEnds elements and its length; `all = true`
// prints all of it (the user's choice, docs/design/list-printing.md).
inline constexpr unsigned long long listSummaryPast = 1000;
inline constexpr unsigned long long listSummaryEnds = 3;
// The same limit for a list of structs, tuples or lists, where an element takes a line: about a screenful; and for each
// list inside another, so a huge grid shows its corners. A list of structs, tuples or lists prints on one line if it
// fits in listLineWidth characters (the user's choices, docs/design/list-printing.md).
inline constexpr unsigned long long rowSummaryPast = 50;
inline constexpr unsigned int listLineWidth = 80;

// A printed decimal's longest text, "-2.2250738585072014e-308" (24 bytes), with room to spare.
inline constexpr int decimalTextBytes = 32;

// The most digits after the point `print` takes: the smallest f64 has this many, so every f64 can be shown exactly.
inline constexpr int mostDecimals = 1074;
// The widest column `print` takes, far past any screen, so a width gone wrong can't fill a disk with spaces.
inline constexpr int mostWidth = 1000;
// The longest text caracalFixedCell writes: a sign, 309 digits, the point, mostDecimals and the ending, 1386 bytes,
// and the zeros too many it writes first and drops.
inline constexpr int cellTextBytes = 1400;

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

// The decimal with this many digits after the point, 0 to mostDecimals: the exact value's, rounded once, a tie to the
// even digit, never an exponent; inf, -inf and nan stay words. At most cellTextBytes; its length returned.
int caracalFormatFixed(double value, int decimals, char* text);

// A value as `print` with options lays it out (docs/design/numbers.md): pushed right to the width, then the ending
// character, unless it is 0; its length returned. One function for each kind of value, so a program carries only the
// printing it uses; Fixed for a decimal, an f32 widened, with its `decimals` given.
int caracalSignedCell(long long value, int width, int ending, char* text);
int caracalUnsignedCell(unsigned long long value, int width, int ending, char* text);
int caracalBoolCell(bool value, int width, int ending, char* text);
int caracalDecimalCell(double value, int width, int ending, char* text);
int caracalF32Cell(float value, int width, int ending, char* text);
int caracalFixedCell(double value, int decimals, int width, int ending, char* text);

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

// Whether `count` numbers in two lists are equal, a block at a time (docs/research/COMPARING_LISTS.md). Whole numbers
// and bools by their size in bits, decimals by `==`: nan is never equal, 0.0 is -0.0.
bool caracalSameWhole8(const unsigned char* left, const unsigned char* right, long long count);
bool caracalSameWhole16(const unsigned short* left, const unsigned short* right, long long count);
bool caracalSameWhole32(const unsigned int* left, const unsigned int* right, long long count);
bool caracalSameWhole64(const unsigned long long* left, const unsigned long long* right, long long count);
bool caracalSameF32(const float* left, const float* right, long long count);
bool caracalSameF64(const double* left, const double* right, long long count);

// Whether each of `count` numbers in `left` is smaller than its own in `right`, or as small, likewise; by nan none
// is.
bool caracalLessWhole8(const signed char* left, const signed char* right, long long count);
bool caracalLessWhole16(const short* left, const short* right, long long count);
bool caracalLessWhole32(const int* left, const int* right, long long count);
bool caracalLessWhole64(const long long* left, const long long* right, long long count);
bool caracalLessUnsigned8(const unsigned char* left, const unsigned char* right, long long count);
bool caracalLessUnsigned16(const unsigned short* left, const unsigned short* right, long long count);
bool caracalLessUnsigned32(const unsigned int* left, const unsigned int* right, long long count);
bool caracalLessUnsigned64(const unsigned long long* left, const unsigned long long* right, long long count);
bool caracalLessF32(const float* left, const float* right, long long count);
bool caracalLessF64(const double* left, const double* right, long long count);
bool caracalLessEqualWhole8(const signed char* left, const signed char* right, long long count);
bool caracalLessEqualWhole16(const short* left, const short* right, long long count);
bool caracalLessEqualWhole32(const int* left, const int* right, long long count);
bool caracalLessEqualWhole64(const long long* left, const long long* right, long long count);
bool caracalLessEqualUnsigned8(const unsigned char* left, const unsigned char* right, long long count);
bool caracalLessEqualUnsigned16(const unsigned short* left, const unsigned short* right, long long count);
bool caracalLessEqualUnsigned32(const unsigned int* left, const unsigned int* right, long long count);
bool caracalLessEqualUnsigned64(const unsigned long long* left, const unsigned long long* right, long long count);
bool caracalLessEqualF32(const float* left, const float* right, long long count);
bool caracalLessEqualF64(const double* left, const double* right, long long count);

// base^exponent for a whole type from smallest to largest (docs/design/powers.md): 1 and the power written to *power
// if it fits, 0 if not. The exponent is never negative: lowering stops the program first.
int caracalWholePower(long long base, unsigned long long exponent, long long smallest, long long largest,
                      long long* power);
int caracalUnsignedPower(unsigned long long base, unsigned long long exponent, unsigned long long largest,
                         unsigned long long* power);

// base^exponent mod 2^64, for a power inside `wrap(...)`: its low bits are right for every whole type.
unsigned long long caracalWrappedPower(unsigned long long base, unsigned long long exponent);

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

// What those choose between while the program runs (trigonometry.cpp): with fused multiply-adds (FMA), only for a
// processor that has them, and without, for every processor and for the compiler's folding.
double caracalSineFused(double x);
float caracalSineF32Fused(float x);
double caracalCosineFused(double x);
float caracalCosineF32Fused(float x);
double caracalSineUnfused(double x);
float caracalSineF32Unfused(float x);
double caracalCosineUnfused(double x);
float caracalCosineF32Unfused(float x);
}

// The answers of the comparisons above: the whole number is less than, equal to or greater than the decimal. Lowering
// turns them into true or false, so each comparison is one test of the answer.
inline constexpr int orderLess = -1;
inline constexpr int orderEqual = 0;
inline constexpr int orderGreater = 1;
inline constexpr int orderUnordered = 2;

} // namespace runtime
