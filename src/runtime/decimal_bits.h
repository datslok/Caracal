#pragma once

// An f64's bits, for code that works on them directly (docs/architecture/runtime.md). No includes: freestanding.

namespace runtime {

using Bits = unsigned long long;

inline constexpr int digitBitCount = 52;
inline constexpr Bits digitBits = (Bits{1} << digitBitCount) - 1;
inline constexpr Bits hiddenBit = Bits{1} << digitBitCount;
inline constexpr Bits exponentBits = Bits{0x7FF} << digitBitCount;
inline constexpr Bits signBit = Bits{1} << 63;

inline Bits bitsOf(double value) {
    return __builtin_bit_cast(Bits, value);
}

inline double decimalOf(Bits bits) {
    return __builtin_bit_cast(double, bits);
}

// The biased exponent, 0 for zero and the subnormals, 0x7FF for inf and nan.
inline int exponentField(Bits bits) {
    return static_cast<int>((bits & exponentBits) >> digitBitCount);
}

} // namespace runtime
