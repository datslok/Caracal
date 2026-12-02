#include "test.h"

#include "runtime/runtime.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <format>
#include <limits>
#include <random>

// The runtime's C++, compiled by GCC as the compiler uses it (docs/architecture/runtime.md). Expected values are
// Python 3.13's own answers.

namespace {

constexpr double infinity = std::numeric_limits<double>::infinity();
constexpr double notANumber = std::numeric_limits<double>::quiet_NaN();

// Equal to the last bit, so 0.0 and -0.0 differ, and any nan equals any nan.
bool same(double actual, double expected) {
    if (std::isnan(expected)) {
        return std::isnan(actual);
    }
    return std::bit_cast<std::uint64_t>(actual) == std::bit_cast<std::uint64_t>(expected);
}

// A decimal whose exponent is `below` under the given one's (stopping at the subnormals), its sign and digits from
// the random bits.
double withExponentBelow(double reference, std::uint64_t below, std::uint64_t randomBits) {
    constexpr std::uint64_t exponentBits = std::uint64_t{0x7FF} << 52;
    const std::uint64_t exponent = (std::bit_cast<std::uint64_t>(reference) & exponentBits) >> 52;
    const std::uint64_t lowered = exponent > below ? exponent - below : 0;
    return std::bit_cast<double>((randomBits & ~exponentBits) | (lowered << 52));
}

struct DivisionCase {
    double dividend;
    double divisor;
    double floorQuotient;
    double remainder;
};

// Each row: Python's a // b and a % b.
constexpr DivisionCase pythonDivisions[] = {
    {.dividend = 7.5, .divisor = 2.0, .floorQuotient = 3.0, .remainder = 1.5},
    {.dividend = -7.5, .divisor = 2.0, .floorQuotient = -4.0, .remainder = 0.5},
    {.dividend = 7.5, .divisor = -2.0, .floorQuotient = -4.0, .remainder = -0.5},
    {.dividend = -7.5, .divisor = -2.0, .floorQuotient = 3.0, .remainder = -1.5},
    {.dividend = -7.0, .divisor = 3.0, .floorQuotient = -3.0, .remainder = 2.0},
    {.dividend = 6.0, .divisor = 3.0, .floorQuotient = 2.0, .remainder = 0.0},
    {.dividend = -6.0, .divisor = 3.0, .floorQuotient = -2.0, .remainder = 0.0},
    {.dividend = 6.0, .divisor = -3.0, .floorQuotient = -2.0, .remainder = -0.0},
    {.dividend = 0.0, .divisor = 5.0, .floorQuotient = 0.0, .remainder = 0.0},
    {.dividend = -0.0, .divisor = 5.0, .floorQuotient = -0.0, .remainder = 0.0},
    {.dividend = 0.0, .divisor = -5.0, .floorQuotient = -0.0, .remainder = -0.0},
    {.dividend = 1e308, .divisor = 1e-308, .floorQuotient = infinity, .remainder = 3.498445546245627e-309},
    {.dividend = 5.0, .divisor = infinity, .floorQuotient = 0.0, .remainder = 5.0},
    {.dividend = -5.0, .divisor = infinity, .floorQuotient = -1.0, .remainder = infinity},
    {.dividend = 5.0, .divisor = -infinity, .floorQuotient = -1.0, .remainder = -infinity},
    {.dividend = infinity, .divisor = 5.0, .floorQuotient = notANumber, .remainder = notANumber},
    {.dividend = notANumber, .divisor = 2.0, .floorQuotient = notANumber, .remainder = notANumber},
    {.dividend = 0.1, .divisor = 0.01, .floorQuotient = 10.0, .remainder = 3.469446951953614e-18},
    {.dividend = 1.0, .divisor = 0.1, .floorQuotient = 9.0, .remainder = 0.09999999999999995},
    {.dividend = -1e-300, .divisor = 1e300, .floorQuotient = -1.0, .remainder = 1e300},
    {.dividend = 5e-324, .divisor = 5e-324, .floorQuotient = 1.0, .remainder = 0.0},
    {.dividend = 1e300, .divisor = 3.0, .floorQuotient = 3.3333333333333335e+299, .remainder = 0.0},
    {.dividend = 2.5e-310, .divisor = 1e-312, .floorQuotient = 250.0, .remainder = 3.85e-322},
    // The quotient left by the remainder is just under a whole number, so it is snapped up.
    {.dividend = 0.004296489039376227,
     .divisor = -4.948271844122332e-16,
     .floorQuotient = -8682807199608.0,
     .remainder = -6.679949641295905e-17},
    {.dividend = -4.319051085328815e-12,
     .divisor = 8.080356092385813e-19,
     .floorQuotient = -5345125.0,
     .remainder = 2.5050255628001255e-19},
};

} // namespace

TEST(decimalFloorDivisionAndRemainderFollowPython) {
    for (const DivisionCase& row : pythonDivisions) {
        const double quotient = runtime::caracalFloorDivide(row.dividend, row.divisor);
        const double remainder = runtime::caracalRemainder(row.dividend, row.divisor);
        if (!same(quotient, row.floorQuotient) || !same(remainder, row.remainder)) {
            CHECK_EQUAL(
                std::format("{} // {} = {}, % = {}", row.dividend, row.divisor, quotient, remainder),
                std::format("{} // {} = {}, % = {}", row.dividend, row.divisor, row.floorQuotient, row.remainder));
        }
    }
}

// Where Python raises, a decimal zero divisor follows IEEE, as `/` does (docs/design/numbers.md).
TEST(aDecimalZeroDivisorGivesInfOrNan) {
    CHECK(same(runtime::caracalFloorDivide(5.0, 0.0), infinity));
    CHECK(same(runtime::caracalFloorDivide(-5.0, 0.0), -infinity));
    CHECK(same(runtime::caracalFloorDivide(5.0, -0.0), -infinity));
    CHECK(same(runtime::caracalFloorDivide(0.0, 0.0), notANumber));
    CHECK(same(runtime::caracalRemainder(5.0, 0.0), notANumber));
    CHECK(same(runtime::caracalRemainder(0.0, -0.0), notANumber));
}

// fmod is exact, so the C library's must agree to the bit: random bit patterns reach every exponent, subnormals,
// inf and nan; pairs a few exponents apart test the common case.
TEST(fmodMatchesTheCLibraryToTheBit) {
    std::mt19937_64 random(20261202);
    int mismatches = 0;
    for (int round = 0; round < 200'000 && mismatches < 5; ++round) {
        const double dividend = std::bit_cast<double>(random());
        double divisor = std::bit_cast<double>(random());
        if (round % 2 == 0) {
            divisor = withExponentBelow(dividend, random() % 64, random());
        }
        const double actual = runtime::caracalFmod(dividend, divisor);
        const double expected = std::fmod(dividend, divisor);
        if (!same(actual, expected)) {
            ++mismatches;
            CHECK_EQUAL(std::format("fmod({:a}, {:a}) = {:a}", dividend, divisor, actual),
                        std::format("fmod({:a}, {:a}) = {:a}", dividend, divisor, expected));
        }
    }
}
