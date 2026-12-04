#include "runtime/llvm_libc.h"
#include "runtime/runtime.h"

namespace runtime {

namespace {

// Every whole number up to 2^(digits) is exact as the decimal type, the hidden bit included; past it every decimal is
// even.
template <typename Decimal>
constexpr unsigned long long exactWholes = 0;
template <>
constexpr unsigned long long exactWholes<double> = 1ULL << __DBL_MANT_DIG__;
template <>
constexpr unsigned long long exactWholes<float> = 1ULL << __FLT_MANT_DIG__;

// The power of the exponent as the decimal type, nearest; an odd exponent past the exact wholes rounded to an even
// decimal, so it gives the sign back to a negative base, -0.0 and -inf too (the user's rule, docs/design/powers.md).
// The magnitude is taken after the odd test, so the most negative i64, which is even, never reaches it.
template <typename Decimal, typename Whole>
Decimal powerOfWhole(Decimal base, Whole exponent, Decimal (*power)(Decimal, Decimal)) {
    const Decimal result = power(base, static_cast<Decimal>(exponent));
    if ((exponent & 1) == 0 || !__builtin_signbit(base) || result != result) {
        return result;
    }
    const unsigned long long magnitude =
        exponent < 0 ? 0ULL - static_cast<unsigned long long>(exponent) : static_cast<unsigned long long>(exponent);
    return magnitude > exactWholes<Decimal> ? -result : result;
}

// Past 63 doublings even a base of 2 leaves every 64-bit type, so larger exponents need no loop (Zig's early exit).
constexpr unsigned long long widestFittingExponent = 63;

/*
 * Squaring and multiplying, each step checked (Rust's checked_pow, docs/research/POWERS.md): at most six rounds.
 * Every value met on the way is at most the answer's size, so one that leaves 64 bits or the type means the answer
 * does too. The last square is skipped, as nothing would use it. The base is neither 0, 1 nor -1.
 */
template <typename Whole>
int powerWithin(Whole base, unsigned long long exponent, Whole smallest, Whole largest, Whole* power) {
    if (exponent > widestFittingExponent) {
        return 0;
    }
    Whole result = 1;
    Whole square = base;
    while (true) {
        if ((exponent & 1) != 0) {
            if (__builtin_mul_overflow(result, square, &result) || result < smallest || result > largest) {
                return 0;
            }
        }
        exponent >>= 1;
        if (exponent == 0) {
            *power = result;
            return 1;
        }
        if (__builtin_mul_overflow(square, square, &square)) {
            return 0;
        }
    }
}

} // namespace

extern "C" {

// 0, 1 and -1 never grow, so any exponent, however large, gives them at once; x^0 is 1, 0^0 too, as in Python.
int caracalWholePower(long long base, unsigned long long exponent, long long smallest, long long largest,
                      long long* power) {
    if (exponent == 0 || base == 1) {
        *power = 1;
        return 1;
    }
    if (base == 0) {
        *power = 0;
        return 1;
    }
    if (base == -1) {
        *power = (exponent & 1) != 0 ? -1 : 1;
        return 1;
    }
    return powerWithin(base, exponent, smallest, largest, power);
}

int caracalUnsignedPower(unsigned long long base, unsigned long long exponent, unsigned long long largest,
                         unsigned long long* power) {
    if (exponent == 0 || base <= 1) {
        *power = exponent == 0 ? 1 : base;
        return 1;
    }
    return powerWithin(base, exponent, 0ULL, largest, power);
}

double caracalPower(double base, double exponent) {
    return caracal_llvm_libc::math::pow(base, exponent);
}

float caracalPowerF32(float base, float exponent) {
    return caracal_llvm_libc::math::powf(base, exponent);
}

double caracalPowerWhole(double base, long long exponent) {
    return powerOfWhole(base, exponent, caracalPower);
}

double caracalPowerUnsigned(double base, unsigned long long exponent) {
    return powerOfWhole(base, exponent, caracalPower);
}

float caracalPowerWholeF32(float base, long long exponent) {
    return powerOfWhole(base, exponent, caracalPowerF32);
}

float caracalPowerUnsignedF32(float base, unsigned long long exponent) {
    return powerOfWhole(base, exponent, caracalPowerF32);
}
}

} // namespace runtime
