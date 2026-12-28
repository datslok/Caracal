#pragma once

// Small whole powers, `x^3`, correctly rounded and quicker than the general power (docs/design/powers.md): multiplied
// out with more digits than the answer has, and rounded once. Where those digits can't tell which side of the middle
// between two decimals the power lies on, it says so, and the caller asks the general power.

namespace runtime {

// The largest powers it takes, `x^8`, `x^-6` and an f32's of either sign: where it stays quicker, measured in
// docs/research/SMALL_POWERS.md. The room for error below is worked out for these.
constexpr unsigned long long largestSmallPower = 8;
constexpr unsigned long long largestSmallNegativePower = 6;
constexpr unsigned long long largestSmallPowerF32 = 128;

// A number as the nearest f64 and what that leaves out, together about 106 bits.
struct SplitDecimal {
    double value;
    double rest;
};

// Dekker's product, exact: each number cut into halves of 26 bits, as x86-64-v2 has no fused multiply-add.
inline SplitDecimal exactProduct(double left, double right) {
    constexpr double cutter = 0x1p27 + 1;
    const double product = left * right;
    const double leftCut = cutter * left;
    const double rightCut = cutter * right;
    const double leftHigh = leftCut - (leftCut - left);
    const double rightHigh = rightCut - (rightCut - right);
    const double leftLow = left - leftHigh;
    const double rightLow = right - rightHigh;
    const double highError = leftHigh * rightHigh - product;
    return {.value = product, .rest = ((highError + leftHigh * rightLow) + leftLow * rightHigh) + leftLow * rightLow};
}

// The value made the nearest f64 to the two together again; the rest is far smaller than the value.
inline SplitDecimal settled(double value, double rest) {
    const double sum = value + rest;
    return {.value = sum, .rest = rest - (sum - value)};
}

inline SplitDecimal squareOf(SplitDecimal number) {
    const SplitDecimal product = exactProduct(number.value, number.value);
    return settled(product.value, product.rest + 2 * (number.value * number.rest));
}

inline SplitDecimal timesBase(SplitDecimal number, double base) {
    const SplitDecimal product = exactProduct(number.value, base);
    return settled(product.value, product.rest + number.rest * base);
}

inline SplitDecimal oneOver(SplitDecimal number) {
    const double quotient = 1 / number.value;
    const SplitDecimal back = exactProduct(quotient, number.value);
    return {.value = quotient, .rest = quotient * (((1 - back.value) - back.rest) - quotient * number.rest)};
}

inline double squareOf(double number) {
    return number * number;
}

inline double timesBase(double number, double base) {
    return number * base;
}

// The base's power from its square, the exponent 2 or more: its bits from the second highest down, so each step squares
// or multiplies by the base itself.
template <typename Number>
Number raisedFromSquare(Number square, double base, unsigned long long exponent) {
    Number raised = square;
    unsigned long long bit = 1ULL << (62 - __builtin_clzll(exponent));
    while (true) {
        if ((exponent & bit) != 0) {
            raised = timesBase(raised, base);
        }
        bit >>= 1;
        if (bit == 0) {
            return raised;
        }
        raised = squareOf(raised);
    }
}

// Whether the power, 1 over it if negative, was worked out into `power`. Every step together is off by under 2^-99 of
// it. Near an f64's ends the products' parts would leave its range; a nan is never equal.
inline bool smallPower(double base, unsigned long long exponent, bool negative, double* power) {
    if (exponent < 2 || exponent > (negative ? largestSmallNegativePower : largestSmallPower)) {
        return false;
    }
    SplitDecimal raised = raisedFromSquare(exactProduct(base, base), base, exponent);
    if (negative) {
        raised = oneOver(raised);
    }
    const double size = __builtin_fabs(raised.value);
    const double unsure = size * 0x1p-96;
    const double low = raised.value + (raised.rest - unsure);
    const double high = raised.value + (raised.rest + unsure);
    *power = low;
    return low == high && size > 1e-250 && size < 1e250;
}

// An f32's in one f64, 29 bits to spare: each step is off by 2^-53 of the power, all of them by under 2^-45. Past an
// f64's range the power is far past an f32's too, or a nan, never equal.
inline bool smallPower(float base, unsigned long long exponent, bool negative, float* power) {
    if (exponent < 2 || exponent > largestSmallPowerF32) {
        return false;
    }
    const double wide = base;
    double raised = raisedFromSquare(wide * wide, wide, exponent);
    if (negative) {
        raised = 1 / raised;
    }
    const double unsure = raised * 0x1p-45;
    // Not the lower end itself: of a power too small even for an f64, -0 less -0 is +0.
    *power = static_cast<float>(raised);
    return static_cast<float>(raised - unsure) == static_cast<float>(raised + unsure);
}

} // namespace runtime
