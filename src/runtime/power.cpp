#include "runtime/runtime.h"

namespace runtime {

namespace {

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
}

} // namespace runtime
