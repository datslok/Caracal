#pragma once

namespace runtime {

// Without its sign: the most negative i64 has one too, in a u64.
template <typename Whole>
unsigned long long magnitudeOf(Whole exponent) {
    const auto bits = static_cast<unsigned long long>(exponent);
    return exponent < 0 ? 0ULL - bits : bits;
}

} // namespace runtime
