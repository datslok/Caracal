#include "runtime/decimal_bits.h"
#include "runtime/runtime.h"

namespace runtime {

namespace {

// Shifting a remainder below 2^53 left by 11 keeps it below 2^64.
constexpr int shiftPerStep = 11;

// |x| as a whole number of units 2^(scale - 1075): the hidden bit joined for normal numbers; a subnormal has the
// smallest normal's scale, 1.
struct Scaled {
    Bits whole;
    int scale;
};

Scaled scaledOf(Bits magnitudeBits) {
    const int field = exponentField(magnitudeBits);
    if (field == 0) {
        return {.whole = magnitudeBits, .scale = 1};
    }
    return {.whole = (magnitudeBits & digitBits) | hiddenBit, .scale = field};
}

// The inverse of scaledOf for a whole number below 2^53: shifted up to the hidden bit while the scale allows, else
// it stays subnormal.
Bits magnitudeBitsOf(Bits whole, int scale) {
    const int shift = __builtin_clzll(whole) - (63 - digitBitCount);
    const int allowed = shift < scale - 1 ? shift : scale - 1;
    whole <<= allowed;
    scale -= allowed;
    if (whole < hiddenBit) {
        return whole;
    }
    return (static_cast<Bits>(scale) << digitBitCount) | (whole & digitBits);
}

double copySign(double magnitude, double signOf) {
    return decimalOf((bitsOf(magnitude) & ~signBit) | (bitsOf(signOf) & signBit));
}

} // namespace

extern "C" {

/*
 * Exact: the remainder is always representable, so it is worked out on whole numbers. The dividend's digits are
 * reduced modulo the divisor's, then shifted up 11 bits at a time and reduced again until both share a scale, as long
 * division does (LLVM libc's FMod.h and musl's fmod work this way, docs/research/PRINT_DECIMALS.md).
 */
double caracalFmod(double dividend, double divisor) {
    const Bits dividendBits = bitsOf(dividend);
    const Bits sign = dividendBits & signBit;
    const Bits dividendMagnitude = dividendBits & ~signBit;
    const Bits divisorMagnitude = bitsOf(divisor) & ~signBit;
    const bool undefined =
        divisorMagnitude == 0 || exponentField(dividendMagnitude) == 0x7FF || divisorMagnitude > exponentBits;
    if (undefined) {
        return (dividend * divisor) / (dividend * divisor);
    }
    if (dividendMagnitude < divisorMagnitude) {
        return dividend;
    }
    const Scaled top = scaledOf(dividendMagnitude);
    const Scaled bottom = scaledOf(divisorMagnitude);
    Bits rest = top.whole % bottom.whole;
    for (int scale = top.scale; scale > bottom.scale && rest != 0;) {
        const int step = scale - bottom.scale < shiftPerStep ? scale - bottom.scale : shiftPerStep;
        rest = (rest << step) % bottom.whole;
        scale -= step;
    }
    if (rest == 0) {
        return decimalOf(sign);
    }
    return decimalOf(sign | magnitudeBitsOf(rest, bottom.scale));
}

/*
 * CPython's float_divmod: the remainder from fmod moved to the divisor's sign, the quotient from what is left, then
 * snapped to the nearest whole number, as it "may not be an exact integral value". A zero divisor gives
 * floor(dividend / divisor), as IEEE does for `/`.
 */
double caracalFloorDivide(double dividend, double divisor) {
    if (divisor == 0) {
        return __builtin_floor(dividend / divisor);
    }
    const double remainder = caracalFmod(dividend, divisor);
    double quotient = (dividend - remainder) / divisor;
    if (remainder != 0 && (divisor < 0) != (remainder < 0)) {
        quotient -= 1.0;
    }
    if (quotient == 0) {
        return copySign(0.0, dividend / divisor);
    }
    const double floored = __builtin_floor(quotient);
    return quotient - floored > 0.5 ? floored + 1.0 : floored;
}

double caracalRemainder(double dividend, double divisor) {
    const double remainder = caracalFmod(dividend, divisor);
    if (remainder == 0) {
        return copySign(0.0, divisor);
    }
    if ((divisor < 0) != (remainder < 0)) {
        return remainder + divisor;
    }
    return remainder;
}

/*
 * The f32 forms through the f64 ones: an f32 is exact as an f64, fmod is exact, and an f64 sum rounded to an f32 is
 * the f32 sum, as 53 bits hold 2 * 24 + 2 (Figueroa's double rounding bound, from memory), so the remainder is what an
 * f32's own steps give. The quotient is whole and rounds to the nearest f32, exact below 2^24.
 */
float caracalFloorDivideF32(float dividend, float divisor) {
    return static_cast<float>(caracalFloorDivide(dividend, divisor));
}

float caracalRemainderF32(float dividend, float divisor) {
    return static_cast<float>(caracalRemainder(dividend, divisor));
}
}

} // namespace runtime
