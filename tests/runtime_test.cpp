#include "test.h"

#include "base/big_integer.h"
#include "runtime/llvm_libc.h"
#include "runtime/runtime.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <random>
#include <string>
#include <vector>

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

namespace {

// x86's long double holds 64 bits of digits, so every i64, u64 and f64 converts to it exactly: a slow, sure judge.
static_assert(std::numeric_limits<long double>::digits >= 64);

int exactOrder(long double whole, double decimal) {
    if (std::isnan(decimal)) {
        return runtime::orderUnordered;
    }
    const long double wide = decimal;
    return whole < wide ? runtime::orderLess : whole > wide ? runtime::orderGreater : runtime::orderEqual;
}

// Whole numbers where an f64 stops holding every one, at an i64's and a u64's ends, and decimals beside them.
constexpr std::int64_t exactLimit = std::int64_t{1} << 53;

} // namespace

// A whole number against a decimal by their true values, as Python compares them (docs/research/COMPARISONS.md):
// past 2^53 converting first would round, so 2^53 + 1 would equal 2^53 as a decimal.
TEST(aWholeNumberComparesWithADecimalExactly) {
    using runtime::caracalCompareUnsignedDecimal;
    using runtime::caracalCompareWholeDecimal;
    CHECK_EQUAL(caracalCompareWholeDecimal(exactLimit + 1, 0x1p53), runtime::orderGreater);
    CHECK_EQUAL(caracalCompareWholeDecimal(-exactLimit - 1, -0x1p53), runtime::orderLess);
    CHECK_EQUAL(caracalCompareWholeDecimal(exactLimit, 0x1p53), runtime::orderEqual);
    CHECK_EQUAL(caracalCompareWholeDecimal(1000, 999.5), runtime::orderGreater);
    CHECK_EQUAL(caracalCompareWholeDecimal(-1000, -999.5), runtime::orderLess);
    CHECK_EQUAL(caracalCompareWholeDecimal(std::numeric_limits<std::int64_t>::max(), 0x1p63), runtime::orderLess);
    CHECK_EQUAL(caracalCompareWholeDecimal(std::numeric_limits<std::int64_t>::min(), -0x1p63), runtime::orderEqual);
    CHECK_EQUAL(caracalCompareWholeDecimal(exactLimit + 1, infinity), runtime::orderLess);
    CHECK_EQUAL(caracalCompareWholeDecimal(exactLimit + 1, -infinity), runtime::orderGreater);
    CHECK_EQUAL(caracalCompareWholeDecimal(exactLimit + 1, notANumber), runtime::orderUnordered);
    CHECK_EQUAL(caracalCompareWholeDecimal(3, notANumber), runtime::orderUnordered);
    CHECK_EQUAL(caracalCompareWholeDecimal(0, -0.0), runtime::orderEqual);
    CHECK_EQUAL(caracalCompareUnsignedDecimal(std::numeric_limits<std::uint64_t>::max(), 0x1p64), runtime::orderLess);
    CHECK_EQUAL(caracalCompareUnsignedDecimal(std::uint64_t{1} << 63, 0x1p63), runtime::orderEqual);
    CHECK_EQUAL(caracalCompareUnsignedDecimal((std::uint64_t{1} << 63) + 1, 0x1p63), runtime::orderGreater);
    CHECK_EQUAL(caracalCompareUnsignedDecimal(exactLimit + 1, -1.0), runtime::orderGreater);
    CHECK_EQUAL(caracalCompareUnsignedDecimal(0, -0.5), runtime::orderGreater);
}

// Random whole numbers near the edges, against decimals near them and random bit patterns (every exponent, inf, nan),
// checked against long double's exact answer.
TEST(wholeAgainstDecimalMatchesTheExactAnswer) {
    std::mt19937_64 random(20261203);
    int mismatches = 0;
    for (int round = 0; round < 200'000 && mismatches < 5; ++round) {
        const std::uint64_t bits = random();
        const int shift = static_cast<int>(random() % 64);
        const std::int64_t whole = static_cast<std::int64_t>(bits) >> shift;
        const std::uint64_t unsignedWhole = bits >> shift;
        double decimal = std::bit_cast<double>(random());
        if (round % 2 == 0) {
            const double near = round % 4 == 0 ? static_cast<double>(whole) : static_cast<double>(unsignedWhole);
            decimal = std::nextafter(near, (random() & 1) ? infinity : -infinity);
            decimal = (random() & 1) ? decimal : near;
        }
        const int actual = runtime::caracalCompareWholeDecimal(whole, decimal);
        const int actualUnsigned = runtime::caracalCompareUnsignedDecimal(unsignedWhole, decimal);
        if (actual != exactOrder(whole, decimal) || actualUnsigned != exactOrder(unsignedWhole, decimal)) {
            ++mismatches;
            CHECK_EQUAL(std::format("{} {} {:a}: {} {}", whole, unsignedWhole, decimal, actual, actualUnsigned),
                        std::format("{} {} {:a}: {} {}", whole, unsignedWhole, decimal, exactOrder(whole, decimal),
                                    exactOrder(unsignedWhole, decimal)));
        }
    }
}

namespace {

// base^exponent exactly, or nothing once it passes 70 bits, beyond every whole type. 0, 1 and -1 never grow, so
// they are worked out from the exponent alone, however large.
std::optional<base::BigInteger> exactPower(std::int64_t whole, std::uint64_t exponent) {
    if (exponent == 0) {
        return base::BigInteger(1);
    }
    if (whole == 0 || whole == 1) {
        return base::BigInteger(whole);
    }
    if (whole == -1) {
        return base::BigInteger(exponent % 2 == 1 ? -1 : 1);
    }
    const base::BigInteger base(whole);
    base::BigInteger power(1);
    for (std::uint64_t step = 0; step < exponent; ++step) {
        power = power * base;
        if (power.bitLength() > 70) {
            return std::nullopt;
        }
    }
    return power;
}

struct WholeRange {
    std::int64_t smallest;
    std::int64_t largest;
};

constexpr WholeRange signedRanges[] = {
    {.smallest = -128, .largest = 127},
    {.smallest = -32768, .largest = 32767},
    {.smallest = std::numeric_limits<std::int32_t>::min(), .largest = std::numeric_limits<std::int32_t>::max()},
    {.smallest = std::numeric_limits<std::int64_t>::min(), .largest = std::numeric_limits<std::int64_t>::max()},
};

constexpr std::uint64_t unsignedLargest[] = {255, 65535, std::numeric_limits<std::uint32_t>::max(),
                                             std::numeric_limits<std::uint64_t>::max()};

// Exponents 0 to 70, then ones so large only 0, 1 and -1 survive them.
std::vector<std::uint64_t> exponentsToTry() {
    std::vector<std::uint64_t> exponents;
    for (std::uint64_t exponent = 0; exponent <= 70; ++exponent) {
        exponents.push_back(exponent);
    }
    for (const std::uint64_t huge :
         {std::uint64_t{1} << 32, (std::uint64_t{1} << 63) + 1, std::numeric_limits<std::uint64_t>::max()}) {
        exponents.push_back(huge);
    }
    return exponents;
}

// Bases from -300 to 300, and near each power of two and each type's ends, where overflow is decided.
std::vector<std::int64_t> basesToTry() {
    std::vector<std::int64_t> bases;
    for (std::int64_t base = -300; base <= 300; ++base) {
        bases.push_back(base);
    }
    for (int shift = 9; shift < 63; ++shift) {
        for (const std::int64_t near : {(std::int64_t{1} << shift) - 1, std::int64_t{1} << shift}) {
            bases.push_back(near);
            bases.push_back(-near);
        }
    }
    bases.push_back(std::numeric_limits<std::int64_t>::max());
    bases.push_back(std::numeric_limits<std::int64_t>::min());
    return bases;
}

std::string describeExact(const std::optional<base::BigInteger>& exact) {
    return exact ? exact->toString() : "too large";
}

// The signed power in each signed type holding the whole number; the number of wrong answers.
int signedMismatches(std::int64_t whole, std::uint64_t exponent, const std::optional<base::BigInteger>& exact) {
    int mismatches = 0;
    for (const WholeRange range : signedRanges) {
        if (whole < range.smallest || whole > range.largest) {
            continue;
        }
        long long power = 0;
        const bool fits = runtime::caracalWholePower(whole, exponent, range.smallest, range.largest, &power) != 0;
        const bool shouldFit =
            exact && *exact >= base::BigInteger(range.smallest) && *exact <= base::BigInteger(range.largest);
        if (fits != shouldFit || (fits && base::BigInteger(power) != *exact)) {
            ++mismatches;
            const std::string asked =
                std::format("{}^{} in [{}, {}]: ", whole, exponent, range.smallest, range.largest);
            CHECK_EQUAL(asked + std::format("{} {}", fits, power),
                        asked + std::format("{} {}", shouldFit, describeExact(exact)));
        }
    }
    return mismatches;
}

// The unsigned power in each unsigned type holding the whole number, which is at least 0.
int unsignedMismatches(std::uint64_t whole, std::uint64_t exponent, const std::optional<base::BigInteger>& exact) {
    int mismatches = 0;
    for (const std::uint64_t largest : unsignedLargest) {
        if (whole > largest) {
            continue;
        }
        unsigned long long power = 0;
        const bool fits = runtime::caracalUnsignedPower(whole, exponent, largest, &power) != 0;
        const bool shouldFit = exact && *exact <= base::BigInteger::fromUnsigned(largest);
        if (fits != shouldFit || (fits && base::BigInteger::fromUnsigned(power) != *exact)) {
            ++mismatches;
            const std::string asked = std::format("{}^{} up to {}: ", whole, exponent, largest);
            CHECK_EQUAL(asked + std::format("{} {}", fits, power),
                        asked + std::format("{} {}", shouldFit, describeExact(exact)));
        }
    }
    return mismatches;
}

} // namespace

// A whole power fits its type or reports it doesn't (docs/design/powers.md): every base of the 8-bit types and many
// of the wider ones, against the exact power, for every exponent up to 70 and some far past every type's width.
TEST(aWholePowerMatchesTheExactAnswerOrOverflows) {
    int mismatches = 0;
    for (const std::int64_t whole : basesToTry()) {
        for (const std::uint64_t exponent : exponentsToTry()) {
            const std::optional<base::BigInteger> exact = exactPower(whole, exponent);
            mismatches += signedMismatches(whole, exponent, exact);
            if (whole >= 0) {
                mismatches += unsignedMismatches(static_cast<std::uint64_t>(whole), exponent, exact);
            }
            if (mismatches >= 5) {
                return;
            }
        }
    }
}

namespace {

// A positive decimal from random bits: every exponent, subnormals, inf and nan.
template <typename Decimal, typename Bits>
Decimal positiveFromBits(Bits bits) {
    return std::abs(std::bit_cast<Decimal>(bits));
}

// LLVM libc's power against the one-step operations a correctly rounded power must equal (docs/research/POWERS.md
// section 3): x*x, 1/x and the square root are each rounded once by IEEE. Returns the number of wrong answers.
template <typename Decimal, typename Bits>
int powerMismatches(Decimal (*power)(Decimal, Decimal), std::mt19937_64& random) {
    int mismatches = 0;
    for (int round = 0; round < 200'000 && mismatches < 5; ++round) {
        const Decimal x = std::bit_cast<Decimal>(static_cast<Bits>(random()));
        const Decimal positive = positiveFromBits<Decimal>(static_cast<Bits>(random()));
        const struct {
            Decimal base, exponent, expected;
        } cases[] = {
            {.base = x, .exponent = 2, .expected = x * x},
            {.base = x, .exponent = -1, .expected = 1 / x},
            {.base = positive, .exponent = 0.5, .expected = std::sqrt(positive)},
        };
        for (const auto& one : cases) {
            const Decimal actual = power(one.base, one.exponent);
            if (!same(static_cast<double>(actual), static_cast<double>(one.expected))) {
                ++mismatches;
                CHECK_EQUAL(std::format("{:a}^{} = {:a}", one.base, one.exponent, actual),
                            std::format("{:a}^{} = {:a}", one.base, one.exponent, one.expected));
            }
        }
    }
    return mismatches;
}

double llvmPower(double base, double exponent) {
    return caracal_llvm_libc::math::pow(base, exponent);
}

float llvmPowerF32(float base, float exponent) {
    return caracal_llvm_libc::math::powf(base, exponent);
}

} // namespace

// LLVM libc's pow and powf, fetched pinned (tools/fetch_llvm_libc.py), compile in the compiler and round correctly.
TEST(llvmLibcPowersEqualTheExactOneStepOperations) {
    std::mt19937_64 random(20261204);
    powerMismatches<double, std::uint64_t>(llvmPower, random);
    powerMismatches<float, std::uint32_t>(llvmPowerF32, random);
}

// A whole exponent past what the decimal type holds exactly (2^53, 2^24) rounds to an even decimal, but an odd one
// still gives a negative base, -0.0 too, its sign (the user's rule, docs/design/powers.md); below, the plain power.
TEST(aWholeExponentPastTheExactRangeKeepsItsOddness) {
    const long long oddPast = (1LL << 53) + 1;
    CHECK(same(runtime::caracalPowerWhole(-2.0, oddPast), -infinity));
    CHECK(same(runtime::caracalPowerWhole(-2.0, oddPast + 1), infinity));
    CHECK(same(runtime::caracalPowerWhole(-0.5, oddPast), -0.0));
    CHECK(same(runtime::caracalPowerWhole(-0.5, -oddPast), -infinity));
    CHECK(same(runtime::caracalPowerWhole(-1.0, oddPast), -1.0));
    CHECK(same(runtime::caracalPowerWhole(-0.0, oddPast), -0.0));
    CHECK(same(runtime::caracalPowerWhole(2.0, oddPast), infinity));
    CHECK(same(runtime::caracalPowerWhole(notANumber, oddPast), notANumber));
    CHECK(same(runtime::caracalPowerWhole(-3.0, 3), -27.0));
    CHECK(same(runtime::caracalPowerWhole(1.2, 3), runtime::caracalPower(1.2, 3.0)));
    CHECK(same(runtime::caracalPowerWhole(-1.0, std::numeric_limits<long long>::min()), 1.0));
    CHECK(same(runtime::caracalPowerUnsigned(-1.0, std::numeric_limits<unsigned long long>::max()), -1.0));
    CHECK(same(runtime::caracalPowerUnsigned(-1.0, std::numeric_limits<unsigned long long>::max() - 1), 1.0));
    const long long oddPastF32 = (1LL << 24) + 1;
    CHECK(same(runtime::caracalPowerWholeF32(-1.0f, oddPastF32), -1.0));
    CHECK(same(runtime::caracalPowerWholeF32(-2.0f, oddPastF32), -infinity));
    CHECK(same(runtime::caracalPowerWholeF32(-1.0f, oddPastF32 + 1), 1.0));
    CHECK(same(runtime::caracalPowerUnsignedF32(-1.0f, oddPastF32), -1.0));
    CHECK(same(runtime::caracalPowerWholeF32(1.5f, 2), 2.25));
}
