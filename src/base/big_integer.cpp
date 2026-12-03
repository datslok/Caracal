#include "base/big_integer.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <format>
#include <limits>
#include <utility>

namespace base {

namespace {

using Pieces = std::vector<std::uint32_t>;

constexpr unsigned pieceBits = 32;
constexpr std::uint64_t pieceBase = std::uint64_t{1} << pieceBits;
// toString's step: the most decimal digits one piece holds.
constexpr std::uint32_t billion = 1'000'000'000;
constexpr int digitsPerBillion = 9;

void trim(Pieces& size) {
    while (!size.empty() && size.back() == 0) {
        size.pop_back();
    }
}

Pieces piecesOf(std::uint64_t value) {
    Pieces size = {static_cast<std::uint32_t>(value), static_cast<std::uint32_t>(value >> pieceBits)};
    trim(size);
    return size;
}

std::uint32_t bitLengthOf(const Pieces& size) {
    if (size.empty()) {
        return 0;
    }
    return static_cast<std::uint32_t>((size.size() - 1) * pieceBits + std::bit_width(size.back()));
}

bool bitAt(const Pieces& size, std::uint32_t bit) {
    const std::size_t piece = bit / pieceBits;
    return piece < size.size() && ((size[piece] >> (bit % pieceBits)) & 1) != 0;
}

std::strong_ordering compareSizes(const Pieces& left, const Pieces& right) {
    if (left.size() != right.size()) {
        return left.size() <=> right.size();
    }
    for (std::size_t index = left.size(); index-- > 0;) {
        if (left[index] != right[index]) {
            return left[index] <=> right[index];
        }
    }
    return std::strong_ordering::equal;
}

Pieces addSizes(const Pieces& left, const Pieces& right) {
    Pieces sum(std::max(left.size(), right.size()) + 1, 0);
    std::uint64_t carry = 0;
    for (std::size_t index = 0; index < sum.size(); ++index) {
        const std::uint64_t a = index < left.size() ? left[index] : 0;
        const std::uint64_t b = index < right.size() ? right[index] : 0;
        const std::uint64_t total = a + b + carry;
        sum[index] = static_cast<std::uint32_t>(total);
        carry = total >> pieceBits;
    }
    trim(sum);
    return sum;
}

// The larger size less the smaller; the caller orders them.
Pieces subtractSizes(const Pieces& larger, const Pieces& smaller) {
    Pieces difference(larger.size(), 0);
    std::int64_t borrow = 0;
    for (std::size_t index = 0; index < larger.size(); ++index) {
        const std::int64_t b = index < smaller.size() ? smaller[index] : 0;
        std::int64_t piece = static_cast<std::int64_t>(larger[index]) - b - borrow;
        borrow = piece < 0 ? 1 : 0;
        piece += borrow * static_cast<std::int64_t>(pieceBase);
        difference[index] = static_cast<std::uint32_t>(piece);
    }
    trim(difference);
    return difference;
}

Pieces multiplySizes(const Pieces& left, const Pieces& right) {
    Pieces product(left.size() + right.size(), 0);
    for (std::size_t i = 0; i < left.size(); ++i) {
        std::uint64_t carry = 0;
        for (std::size_t j = 0; j < right.size(); ++j) {
            const std::uint64_t total = static_cast<std::uint64_t>(left[i]) * right[j] + product[i + j] + carry;
            product[i + j] = static_cast<std::uint32_t>(total);
            carry = total >> pieceBits;
        }
        product[i + right.size()] = static_cast<std::uint32_t>(carry);
    }
    trim(product);
    return product;
}

// size * factor + addend, in place: reading digits.
void multiplyAdd(Pieces& size, std::uint32_t factor, std::uint32_t addend) {
    std::uint64_t carry = addend;
    for (std::uint32_t& piece : size) {
        const std::uint64_t total = static_cast<std::uint64_t>(piece) * factor + carry;
        piece = static_cast<std::uint32_t>(total);
        carry = total >> pieceBits;
    }
    if (carry != 0) {
        size.push_back(static_cast<std::uint32_t>(carry));
    }
}

// Divides in place by one piece and gives the remainder: printing digits.
std::uint32_t divideByPiece(Pieces& size, std::uint32_t divisor) {
    std::uint64_t remainder = 0;
    for (std::size_t index = size.size(); index-- > 0;) {
        const std::uint64_t current = (remainder << pieceBits) | size[index];
        size[index] = static_cast<std::uint32_t>(current / divisor);
        remainder = current % divisor;
    }
    trim(size);
    return static_cast<std::uint32_t>(remainder);
}

void shiftLeftOne(Pieces& size, bool lowBit) {
    std::uint32_t carry = lowBit ? 1 : 0;
    for (std::uint32_t& piece : size) {
        const std::uint32_t next = piece >> (pieceBits - 1);
        piece = (piece << 1) | carry;
        carry = next;
    }
    if (carry != 0) {
        size.push_back(carry);
    }
}

struct SizeDivision {
    Pieces quotient;
    Pieces remainder;
};

// Long division a bit at a time: plain rather than fast, as numbers this large are rare and bounded by a setting.
SizeDivision divideSizes(const Pieces& dividend, const Pieces& divisor) {
    SizeDivision result{.quotient = Pieces(dividend.size(), 0), .remainder = {}};
    for (std::uint32_t bit = bitLengthOf(dividend); bit-- > 0;) {
        shiftLeftOne(result.remainder, bitAt(dividend, bit));
        if (compareSizes(result.remainder, divisor) != std::strong_ordering::less) {
            result.remainder = subtractSizes(result.remainder, divisor);
            result.quotient[bit / pieceBits] |= std::uint32_t{1} << (bit % pieceBits);
        }
    }
    trim(result.quotient);
    return result;
}

// The 64 bits of size from the given bit up.
std::uint64_t bitsFrom(const Pieces& size, std::uint32_t start) {
    std::uint64_t bits = 0;
    for (std::uint32_t bit = 0; bit < 64; ++bit) {
        if (bitAt(size, start + bit)) {
            bits |= std::uint64_t{1} << bit;
        }
    }
    return bits;
}

bool anyBitBelow(const Pieces& size, std::uint32_t end) {
    for (std::uint32_t bit = 0; bit < end; ++bit) {
        if (bitAt(size, bit)) {
            return true;
        }
    }
    return false;
}

int digitValue(char character) {
    if (character >= '0' && character <= '9') {
        return character - '0';
    }
    if (character >= 'a' && character <= 'f') {
        return character - 'a' + 10;
    }
    return character - 'A' + 10;
}

} // namespace

BigInteger BigInteger::fromUnsigned(std::uint64_t value) {
    return fromMagnitude(false, piecesOf(value));
}

std::optional<BigInteger> BigInteger::fromDigits(std::string_view digits, unsigned radix, std::uint32_t maxBits) {
    Pieces size;
    for (const char character : digits) {
        if (character == '_') {
            continue;
        }
        multiplyAdd(size, radix, static_cast<std::uint32_t>(digitValue(character)));
        trim(size);
        if (bitLengthOf(size) > maxBits) {
            return std::nullopt;
        }
    }
    return fromMagnitude(false, std::move(size));
}

bool BigInteger::isNegative() const {
    return pieces.empty() ? small < 0 : negative;
}

BigInteger::Pieces BigInteger::magnitude() const {
    if (!pieces.empty()) {
        return pieces;
    }
    // Unsigned arithmetic, so the smallest int64's size needs no int64 of its own.
    const auto bits = static_cast<std::uint64_t>(small);
    return piecesOf(small < 0 ? 0 - bits : bits);
}

BigInteger BigInteger::fromMagnitude(bool negative, Pieces size) {
    trim(size);
    if (size.size() <= 2) {
        std::uint64_t value = 0;
        for (std::size_t index = size.size(); index-- > 0;) {
            value = (value << pieceBits) | size[index];
        }
        constexpr auto largest = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
        if (!negative && value <= largest) {
            return BigInteger(static_cast<std::int64_t>(value));
        }
        if (negative && value <= largest + 1) {
            return BigInteger(static_cast<std::int64_t>(0 - value));
        }
    }
    BigInteger result;
    result.negative = negative;
    result.pieces = std::move(size);
    return result;
}

BigInteger BigInteger::operator-() const {
    if (pieces.empty() && small != std::numeric_limits<std::int64_t>::min()) {
        return BigInteger(-small);
    }
    return fromMagnitude(!isNegative(), magnitude());
}

BigInteger operator+(const BigInteger& left, const BigInteger& right) {
    std::int64_t sum = 0;
    if (left.pieces.empty() && right.pieces.empty() && !__builtin_add_overflow(left.small, right.small, &sum)) {
        return BigInteger(sum);
    }
    const bool leftNegative = left.isNegative();
    const BigInteger::Pieces a = left.magnitude();
    const BigInteger::Pieces b = right.magnitude();
    if (leftNegative == right.isNegative()) {
        return BigInteger::fromMagnitude(leftNegative, addSizes(a, b));
    }
    if (compareSizes(a, b) == std::strong_ordering::less) {
        return BigInteger::fromMagnitude(!leftNegative, subtractSizes(b, a));
    }
    return BigInteger::fromMagnitude(leftNegative, subtractSizes(a, b));
}

BigInteger operator-(const BigInteger& left, const BigInteger& right) {
    return left + -right;
}

BigInteger operator*(const BigInteger& left, const BigInteger& right) {
    std::int64_t product = 0;
    if (left.pieces.empty() && right.pieces.empty() && !__builtin_mul_overflow(left.small, right.small, &product)) {
        return BigInteger(product);
    }
    return BigInteger::fromMagnitude(left.isNegative() != right.isNegative(),
                                     multiplySizes(left.magnitude(), right.magnitude()));
}

// Divides the sizes, then steps the quotient one further from zero where the signs differ and something is left, so
// it rounds down as Python's does; the remainder then takes the divisor's sign.
BigInteger::FloorDivision BigInteger::floorDivision(const BigInteger& left, const BigInteger& right) {
    const std::int64_t a = left.small;
    const std::int64_t b = right.small;
    if (left.pieces.empty() && right.pieces.empty() && !(a == std::numeric_limits<std::int64_t>::min() && b == -1)) {
        const bool stepDown = a % b != 0 && ((a < 0) != (b < 0));
        return {.quotient = BigInteger(a / b - (stepDown ? 1 : 0)),
                .remainder = BigInteger(a % b + (stepDown ? b : 0))};
    }
    const bool leftNegative = left.isNegative();
    const bool rightNegative = right.isNegative();
    const Pieces divisor = right.magnitude();
    SizeDivision sizes = divideSizes(left.magnitude(), divisor);
    if (leftNegative != rightNegative && !sizes.remainder.empty()) {
        sizes.quotient = addSizes(sizes.quotient, {1});
        sizes.remainder = subtractSizes(divisor, sizes.remainder);
    }
    return {.quotient = fromMagnitude(leftNegative != rightNegative, std::move(sizes.quotient)),
            .remainder = fromMagnitude(rightNegative, std::move(sizes.remainder))};
}

BigInteger floorDivide(const BigInteger& left, const BigInteger& right) {
    return BigInteger::floorDivision(left, right).quotient;
}

BigInteger floorRemainder(const BigInteger& left, const BigInteger& right) {
    return BigInteger::floorDivision(left, right).remainder;
}

bool operator==(const BigInteger& left, const BigInteger& right) {
    return left.small == right.small && left.negative == right.negative && left.pieces == right.pieces;
}

std::strong_ordering operator<=>(const BigInteger& left, const BigInteger& right) {
    if (left.pieces.empty() && right.pieces.empty()) {
        return left.small <=> right.small;
    }
    const bool leftNegative = left.isNegative();
    if (leftNegative != right.isNegative()) {
        return leftNegative ? std::strong_ordering::less : std::strong_ordering::greater;
    }
    const std::strong_ordering sizes = compareSizes(left.magnitude(), right.magnitude());
    return leftNegative ? 0 <=> sizes : sizes;
}

std::uint32_t BigInteger::bitLength() const {
    return bitLengthOf(magnitude());
}

std::uint64_t BigInteger::lowBits() const {
    if (pieces.empty()) {
        return static_cast<std::uint64_t>(small);
    }
    const std::uint64_t low = bitsFrom(pieces, 0);
    return negative ? 0 - low : low;
}

// Past 64 bits: the top 64, with a lowest bit standing for every bit below them, round once to a double's 53 exactly
// as the whole number would; scaling back by a power of two is then exact.
double BigInteger::toDouble() const {
    if (pieces.empty()) {
        return static_cast<double>(small);
    }
    const std::uint32_t below = bitLengthOf(pieces) - 64;
    const std::uint64_t top = bitsFrom(pieces, below) | (anyBitBelow(pieces, below) ? 1 : 0);
    const double size = std::ldexp(static_cast<double>(top), static_cast<int>(below));
    return negative ? -size : size;
}

std::string BigInteger::toString() const {
    if (pieces.empty()) {
        return std::to_string(small);
    }
    Pieces rest = pieces;
    std::vector<std::uint32_t> groups;
    while (!rest.empty()) {
        groups.push_back(divideByPiece(rest, billion));
    }
    std::string text = negative ? "-" : "";
    text += std::to_string(groups.back());
    for (std::size_t index = groups.size() - 1; index-- > 0;) {
        text += std::format("{:0{}}", groups[index], digitsPerBillion);
    }
    return text;
}

} // namespace base
