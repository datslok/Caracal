#pragma once

#include <compare>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace base {

/*
 * A whole number of any size, exact: written numbers' values while compiling, where only the final value must fit
 * its type (docs/design/numbers.md). A value that fits in an int64 is kept as one, so ordinary numbers cost nothing
 * more; a larger one keeps its size as 32-bit pieces, lowest first. Cost grows with the digits a number has.
 */
class BigInteger {
public:
    BigInteger() = default;
    BigInteger(std::int64_t value) : small(value) {}

    static BigInteger fromUnsigned(std::uint64_t value);
    // The digits' value in base 2 to 16, underscores skipped; nothing once it would need more than maxBits.
    static std::optional<BigInteger> fromDigits(std::string_view digits, unsigned radix, std::uint32_t maxBits);

    BigInteger operator-() const;
    friend BigInteger operator+(const BigInteger& left, const BigInteger& right);
    friend BigInteger operator-(const BigInteger& left, const BigInteger& right);
    friend BigInteger operator*(const BigInteger& left, const BigInteger& right);
    // Python's `//` and `%`: the quotient rounds down, the remainder takes the divisor's sign. Never by zero.
    friend BigInteger floorDivide(const BigInteger& left, const BigInteger& right);
    friend BigInteger floorRemainder(const BigInteger& left, const BigInteger& right);

    friend bool operator==(const BigInteger& left, const BigInteger& right);
    friend std::strong_ordering operator<=>(const BigInteger& left, const BigInteger& right);

    bool isZero() const {
        return pieces.empty() && small == 0;
    }
    // Bits in the number's size, the sign aside: 0 for zero, 8 for 255 and for -255.
    std::uint32_t bitLength() const;
    // Its value modulo 2^64: how a value that fits a 64-bit type, signed or not, is held in it.
    std::uint64_t lowBits() const;
    // The nearest double, ties to even, as written decimals are read; infinity past the largest.
    double toDouble() const;
    std::string toString() const;

private:
    using Pieces = std::vector<std::uint32_t>;

    struct FloorDivision;
    static FloorDivision floorDivision(const BigInteger& left, const BigInteger& right);

    // Its sign and size as pieces, for the arithmetic of numbers past an int64.
    bool isNegative() const;
    Pieces magnitude() const;
    // From a sign and size, kept as an int64 when it fits.
    static BigInteger fromMagnitude(bool negative, Pieces size);

    // Used only while pieces is empty.
    std::int64_t small = 0;
    bool negative = false;
    // The size of a number past an int64, without leading zero pieces; empty otherwise.
    Pieces pieces;
};

BigInteger floorDivide(const BigInteger& left, const BigInteger& right);
BigInteger floorRemainder(const BigInteger& left, const BigInteger& right);

struct BigInteger::FloorDivision {
    BigInteger quotient;
    BigInteger remainder;
};

} // namespace base
