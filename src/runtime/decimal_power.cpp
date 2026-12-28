// Decimal powers, correctly rounded by LLVM libc, small whole ones by our own (the user's choices,
// docs/design/powers.md).

#include "runtime/llvm_libc.h"
#include "runtime/magnitude.h"
#include "runtime/runtime.h"
#include "runtime/small_power.h"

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

// A small power our own way, else that of the exponent as the decimal type, nearest; an odd exponent past the exact
// wholes rounded to an even decimal, so it gives the sign back to a negative base, -0.0 and -inf too (the user's rule,
// docs/design/powers.md).
template <typename Decimal, typename Whole>
Decimal powerOfWhole(Decimal base, Whole exponent, Decimal (*power)(Decimal, Decimal)) {
    Decimal small;
    if (smallPower(base, magnitudeOf(exponent), exponent < 0, &small)) [[likely]] {
        return small;
    }
    const Decimal result = power(base, static_cast<Decimal>(exponent));
    if ((exponent & 1) == 0 || !__builtin_signbit(base) || result != result) {
        return result;
    }
    return magnitudeOf(exponent) > exactWholes<Decimal> ? -result : result;
}

} // namespace

extern "C" {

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
