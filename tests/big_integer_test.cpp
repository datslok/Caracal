#include "test.h"

#include "base/big_integer.h"

#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>

// The exact whole numbers written numbers are worked out in while compiling (docs/design/numbers.md): each step around
// the edge of an int64, where a value moves between its two forms.

namespace {

using base::BigInteger;
using base::floorDivide;
using base::floorRemainder;

constexpr std::uint32_t noLimit = 1u << 20;
constexpr std::int64_t largestInt64 = std::numeric_limits<std::int64_t>::max();
constexpr std::int64_t smallestInt64 = std::numeric_limits<std::int64_t>::min();

BigInteger twoTo(int power) {
    BigInteger value = 1;
    for (int step = 0; step < power; ++step) {
        value = value * 2;
    }
    return value;
}

BigInteger number(const std::string& digits) {
    return BigInteger::fromDigits(digits, 10, noLimit).value_or(BigInteger(-12345));
}

} // namespace

TEST(digitsAreReadInAnyBase) {
    CHECK_EQUAL(number("1_000").toString(), "1000");
    CHECK_EQUAL(BigInteger::fromDigits("ff", 16, noLimit)->toString(), "255");
    CHECK_EQUAL(BigInteger::fromDigits("FF_FF", 16, noLimit)->toString(), "65535");
    CHECK_EQUAL(BigInteger::fromDigits("1010", 2, noLimit)->toString(), "10");
    CHECK_EQUAL(BigInteger::fromDigits("777", 8, noLimit)->toString(), "511");
    CHECK_EQUAL(number("18446744073709551615").toString(), "18446744073709551615");
    CHECK_EQUAL(number("340282366920938463463374607431768211456").toString(),
                "340282366920938463463374607431768211456");
}

TEST(digitsPastTheLimitAreRefused) {
    CHECK(BigInteger::fromDigits("255", 10, 8).has_value());
    CHECK(!BigInteger::fromDigits("256", 10, 8).has_value());
    CHECK(BigInteger::fromDigits("18446744073709551615", 10, 64).has_value());
    CHECK(!BigInteger::fromDigits("18446744073709551616", 10, 64).has_value());
}

TEST(sumsCrossTheEdgeOfAnInt64AndComeBack) {
    const BigInteger largest = largestInt64;
    CHECK_EQUAL((largest + 1).toString(), "9223372036854775808");
    CHECK(largest + 1 - 1 == largest);
    CHECK(BigInteger(smallestInt64) - 1 + 1 == BigInteger(smallestInt64));
    CHECK_EQUAL((BigInteger(smallestInt64) - 1).toString(), "-9223372036854775809");
    CHECK_EQUAL((-BigInteger(smallestInt64)).toString(), "9223372036854775808");
    CHECK(-(-BigInteger(smallestInt64)) == BigInteger(smallestInt64));
    CHECK_EQUAL((twoTo(70) - twoTo(70)).toString(), "0");
    CHECK((twoTo(70) - twoTo(70)).isZero());
    CHECK_EQUAL((BigInteger(5) - twoTo(64)).toString(), "-18446744073709551611");
    CHECK_EQUAL((-twoTo(64) + twoTo(65)).toString(), "18446744073709551616");
}

TEST(productsGrowPastAnInt64) {
    CHECK_EQUAL(twoTo(128).toString(), "340282366920938463463374607431768211456");
    CHECK_EQUAL((twoTo(64) * -twoTo(64)).toString(), "-340282366920938463463374607431768211456");
    CHECK_EQUAL((BigInteger(-3) * BigInteger(7)).toString(), "-21");
    CHECK_EQUAL((BigInteger(largestInt64) * 2).toString(), "18446744073709551614");
}

TEST(floorDivisionRoundsDownAsPythonDoes) {
    CHECK_EQUAL(floorDivide(-7, 2).toString(), "-4");
    CHECK_EQUAL(floorRemainder(-7, 2).toString(), "1");
    CHECK_EQUAL(floorDivide(7, -2).toString(), "-4");
    CHECK_EQUAL(floorRemainder(7, -2).toString(), "-1");
    CHECK_EQUAL(floorDivide(-7, -2).toString(), "3");
    CHECK_EQUAL(floorRemainder(-7, -2).toString(), "-1");
    CHECK_EQUAL(floorDivide(smallestInt64, -1).toString(), "9223372036854775808");
    CHECK_EQUAL(floorRemainder(smallestInt64, -1).toString(), "0");
}

TEST(floorDivisionOfLargeNumbers) {
    const BigInteger dividend = twoTo(100) + 5;
    CHECK_EQUAL(floorDivide(dividend, twoTo(90)).toString(), "1024");
    CHECK_EQUAL(floorRemainder(dividend, twoTo(90)).toString(), "5");
    CHECK_EQUAL(floorDivide(-dividend, twoTo(90)).toString(), "-1025");
    CHECK(floorRemainder(-dividend, twoTo(90)) == twoTo(90) - 5);
    CHECK(floorRemainder(dividend, -twoTo(90)) == 5 - twoTo(90));
    CHECK_EQUAL(floorDivide(twoTo(100), 3).toString(), "422550200076076467165567735125");
    CHECK_EQUAL(floorRemainder(twoTo(100), 3).toString(), "1");
}

TEST(numbersCompareByValue) {
    CHECK(-twoTo(70) < -twoTo(69));
    CHECK(-twoTo(69) < BigInteger(smallestInt64));
    CHECK(BigInteger(smallestInt64) < 0);
    CHECK(BigInteger(largestInt64) < twoTo(63));
    CHECK(twoTo(63) < twoTo(64));
    CHECK(twoTo(64) > BigInteger(-1));
    CHECK(BigInteger::fromUnsigned(std::numeric_limits<std::uint64_t>::max()) == twoTo(64) - 1);
}

TEST(bitLengthIsTheSizeWithoutTheSign) {
    CHECK_EQUAL(BigInteger(0).bitLength(), 0u);
    CHECK_EQUAL(BigInteger(255).bitLength(), 8u);
    CHECK_EQUAL(BigInteger(-255).bitLength(), 8u);
    CHECK_EQUAL(BigInteger(smallestInt64).bitLength(), 64u);
    CHECK_EQUAL(twoTo(64).bitLength(), 65u);
}

TEST(lowBitsAreTheValueModuloTwoToThe64) {
    CHECK_EQUAL(BigInteger(-1).lowBits(), std::numeric_limits<std::uint64_t>::max());
    CHECK_EQUAL((twoTo(64) - 1).lowBits(), std::numeric_limits<std::uint64_t>::max());
    CHECK_EQUAL((twoTo(64) + 3).lowBits(), 3u);
    CHECK_EQUAL((-(twoTo(64) + 3)).lowBits(), std::numeric_limits<std::uint64_t>::max() - 2);
}

TEST(aDoubleIsTheNearestTiesToEven) {
    CHECK_EQUAL((twoTo(64) - 1).toDouble(), 18446744073709551616.0);
    CHECK_EQUAL((twoTo(53) + 1).toDouble(), 9007199254740992.0);
    // Halfway between two doubles past 64 bits: to the even one; a bit further, up.
    CHECK_EQUAL((twoTo(65) + twoTo(12)).toDouble(), std::ldexp(1.0, 65));
    CHECK_EQUAL((twoTo(65) + twoTo(12) + 1).toDouble(), std::ldexp(1.0, 65) + std::ldexp(1.0, 13));
    CHECK_EQUAL((-twoTo(100)).toDouble(), -std::ldexp(1.0, 100));
    CHECK(std::isinf(twoTo(1100).toDouble()));
}
