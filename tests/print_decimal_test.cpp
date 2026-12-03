#include "test.h"

#include "runtime/runtime.h"

#include <bit>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <format>
#include <limits>
#include <random>
#include <string>

// Printing a decimal (docs/design/numbers.md, "Printing a decimal"): Schubfach's shortest digits, checked against
// C++'s own std::to_chars, then the decided form, checked against Python's repr with the exponent written short.

namespace {

// The shortest digits as C++'s library finds them: its scientific form read back into digits and an exponent.
template <typename Decimal>
runtime::ShortestDecimal libraryShortest(Decimal value) {
    char text[64];
    const std::to_chars_result written = std::to_chars(text, text + sizeof text, value, std::chars_format::scientific);
    const std::string scientific(text, written.ptr);
    const std::size_t e = scientific.find('e');
    std::string digits = scientific.substr(0, e);
    std::erase(digits, '.');
    const int exponent = std::stoi(scientific.substr(e + 1)) - static_cast<int>(digits.size() - 1);
    runtime::ShortestDecimal shortest = {.digits = std::stoull(digits), .exponent = exponent};
    while (shortest.digits % 10 == 0) {
        shortest.digits /= 10;
        ++shortest.exponent;
    }
    return shortest;
}

std::string described(runtime::ShortestDecimal decimal) {
    return std::format("{}e{}", decimal.digits, decimal.exponent);
}

// Counts the values whose digits differ from the library's, reporting the first few.
template <typename Decimal>
class Comparison {
public:
    void check(Decimal value) {
        const runtime::ShortestDecimal ours = runtime::shortestDecimal(value);
        const runtime::ShortestDecimal expected = libraryShortest(value);
        if (ours.digits == expected.digits && ours.exponent == expected.exponent) {
            return;
        }
        if (++mismatches <= 5) {
            CHECK_EQUAL(std::format("{:a}: {}", value, described(ours)),
                        std::format("{:a}: {}", value, described(expected)));
        }
    }

    int mismatches = 0;
};

std::string printed(double value) {
    char text[runtime::decimalTextBytes];
    const int length = runtime::caracalFormatDecimal(value, text);
    return std::string(text, static_cast<std::size_t>(length));
}

std::string printed(float value) {
    char text[runtime::decimalTextBytes];
    const int length = runtime::caracalFormatF32(value, text);
    return std::string(text, static_cast<std::size_t>(length));
}

} // namespace

// Random bit patterns reach every exponent; the shortest digits are unique, so the two must agree to the digit.
TEST(shortestDigitsMatchTheLibraryOnRandomDecimals) {
    std::mt19937_64 random(20261202);
    Comparison<double> comparison;
    for (int round = 0; round < 300'000; ++round) {
        const double value = std::abs(std::bit_cast<double>(random()));
        if (std::isfinite(value) && value != 0) {
            comparison.check(value);
        }
    }
    CHECK_EQUAL(comparison.mismatches, 0);
}

// The awkward places: the smallest subnormals, where the method's interval is widest; each power of two, where the
// gap below is half the gap above; whole numbers; the neighbours of each power of ten.
TEST(shortestDigitsMatchTheLibraryAtTheEdges) {
    Comparison<double> comparison;
    for (std::uint64_t bits = 1; bits <= 20'000; ++bits) {
        comparison.check(std::bit_cast<double>(bits));
    }
    for (std::uint64_t exponent = 1; exponent < 0x7FF; ++exponent) {
        const double power = std::bit_cast<double>(exponent << 52);
        comparison.check(power);
        comparison.check(std::nextafter(power, 0.0));
        comparison.check(std::nextafter(power, std::numeric_limits<double>::infinity()));
    }
    for (int whole = 1; whole <= 20'000; ++whole) {
        comparison.check(whole);
    }
    for (int exponent = -323; exponent <= 308; ++exponent) {
        const std::string written = std::format("1e{}", exponent);
        double power = 0;
        std::from_chars(written.data(), written.data() + written.size(), power);
        comparison.check(power);
        comparison.check(std::nextafter(power, 0.0));
        comparison.check(std::nextafter(power, std::numeric_limits<double>::infinity()));
    }
    comparison.check(std::numeric_limits<double>::max());
    comparison.check(std::numeric_limits<double>::min());
    CHECK_EQUAL(comparison.mismatches, 0);
}

TEST(aWholeDecimalKeepsItsPointZero) {
    CHECK_EQUAL(printed(1.0), "1.0");
    CHECK_EQUAL(printed(100.0), "100.0");
    CHECK_EQUAL(printed(-1234.5), "-1234.5");
    CHECK_EQUAL(printed(1e15), "1000000000000000.0");
    CHECK_EQUAL(printed(9007199254740992.0), "9007199254740992.0");
    CHECK_EQUAL(printed(9999999999999998.0), "9999999999999998.0");
}

TEST(decimalsPrintTheShortestDigitsThatReadBack) {
    CHECK_EQUAL(printed(0.1), "0.1");
    CHECK_EQUAL(printed(0.1 + 0.2), "0.30000000000000004");
    CHECK_EQUAL(printed(1.0 / 3.0), "0.3333333333333333");
    CHECK_EQUAL(printed(123456.789), "123456.789");
    CHECK_EQUAL(printed(-9.81), "-9.81");
    CHECK_EQUAL(printed(0.0001), "0.0001");
    CHECK_EQUAL(printed(0.00012345), "0.00012345");
}

// Below 0.0001 and from 10^16 up, written short: `1e16`, never C's `1e+16` (the user's choices).
TEST(extremesTakeAShortExponent) {
    CHECK_EQUAL(printed(1e16), "1e16");
    CHECK_EQUAL(printed(1.5e16), "1.5e16");
    CHECK_EQUAL(printed(1e17), "1e17");
    CHECK_EQUAL(printed(9223372036854775808.0), "9.223372036854776e18");
    CHECK_EQUAL(printed(1.23e20), "1.23e20");
    CHECK_EQUAL(printed(1.5e300), "1.5e300");
    CHECK_EQUAL(printed(std::numeric_limits<double>::max()), "1.7976931348623157e308");
    CHECK_EQUAL(printed(1e-5), "1e-5");
    CHECK_EQUAL(printed(1e-7), "1e-7");
    CHECK_EQUAL(printed(6.674e-11), "6.674e-11");
    CHECK_EQUAL(printed(std::numeric_limits<double>::min()), "2.2250738585072014e-308");
    CHECK_EQUAL(printed(5e-324), "5e-324");
    CHECK_EQUAL(printed(1e-323), "1e-323");
}

TEST(zerosInfinitiesAndNotANumberHaveTheirWords) {
    CHECK_EQUAL(printed(0.0), "0.0");
    CHECK_EQUAL(printed(-0.0), "-0.0");
    CHECK_EQUAL(printed(std::numeric_limits<double>::infinity()), "inf");
    CHECK_EQUAL(printed(-std::numeric_limits<double>::infinity()), "-inf");
    CHECK_EQUAL(printed(std::numeric_limits<double>::quiet_NaN()), "nan");
    CHECK_EQUAL(printed(-std::numeric_limits<double>::quiet_NaN()), "nan");
}

// The longest text, a minus sign, 17 digits, a point and a three-digit exponent, fits the buffer.
TEST(theLongestDecimalFitsItsBuffer) {
    CHECK_EQUAL(printed(-2.2250738585072014e-308), "-2.2250738585072014e-308");
    CHECK(printed(-0.00012345678901234567).size() < runtime::decimalTextBytes);
}

// An f32 by its own shortest digits (docs/design/numbers.md, "Printing a decimal"); every f32 is checked by the slow
// suite every_f32.
TEST(f32ShortestDigitsMatchTheLibraryOnRandomDecimals) {
    std::mt19937 random(20261203);
    Comparison<float> comparison;
    for (int round = 0; round < 300'000; ++round) {
        const float value = std::abs(std::bit_cast<float>(static_cast<std::uint32_t>(random())));
        if (std::isfinite(value) && value != 0) {
            comparison.check(value);
        }
    }
    CHECK_EQUAL(comparison.mismatches, 0);
}

TEST(f32ShortestDigitsMatchTheLibraryAtTheEdges) {
    Comparison<float> comparison;
    for (std::uint32_t bits = 1; bits <= 20'000; ++bits) {
        comparison.check(std::bit_cast<float>(bits));
    }
    for (std::uint32_t exponent = 1; exponent < 0xFF; ++exponent) {
        const float power = std::bit_cast<float>(exponent << 23);
        comparison.check(power);
        comparison.check(std::nextafter(power, 0.0f));
        comparison.check(std::nextafter(power, std::numeric_limits<float>::infinity()));
    }
    for (int whole = 1; whole <= 20'000; ++whole) {
        comparison.check(static_cast<float>(whole));
    }
    // From 1e-44: 1e-45 is the smallest f32, its neighbour below zero, which has no shortest digits.
    for (int exponent = -44; exponent <= 38; ++exponent) {
        const std::string written = std::format("1e{}", exponent);
        float power = 0;
        std::from_chars(written.data(), written.data() + written.size(), power);
        comparison.check(power);
        comparison.check(std::nextafter(power, 0.0f));
        comparison.check(std::nextafter(power, std::numeric_limits<float>::infinity()));
    }
    comparison.check(std::numeric_limits<float>::max());
    comparison.check(std::numeric_limits<float>::min());
    CHECK_EQUAL(comparison.mismatches, 0);
}

TEST(f32PrintsLikeAnyDecimal) {
    CHECK_EQUAL(printed(0.1f), "0.1");
    CHECK_EQUAL(printed(1.0f / 3.0f), "0.33333334");
    CHECK_EQUAL(printed(-9.81f), "-9.81");
    CHECK_EQUAL(printed(1.0f), "1.0");
    CHECK_EQUAL(printed(0.0001f), "0.0001");
    CHECK_EQUAL(printed(1e-5f), "1e-5");
}

// Plain up to 8 digits before the point, where an f32's whole numbers stop being exact (the user's choice).
TEST(f32TakesAnExponentFromTenToTheEight) {
    CHECK_EQUAL(printed(16777216.0f), "16777216.0");
    CHECK_EQUAL(printed(16777217.0f), "16777216.0");
    CHECK_EQUAL(printed(99999990.0f), "99999990.0");
    CHECK_EQUAL(printed(1e8f), "1e8");
    CHECK_EQUAL(printed(123456789.0f), "1.2345679e8");
    CHECK_EQUAL(printed(3e15f), "3e15");
    CHECK_EQUAL(printed(std::numeric_limits<float>::max()), "3.4028235e38");
    CHECK_EQUAL(printed(std::numeric_limits<float>::min()), "1.1754944e-38");
    CHECK_EQUAL(printed(std::numeric_limits<float>::denorm_min()), "1e-45");
}

TEST(f32ZerosInfinitiesAndNotANumberHaveTheirWords) {
    CHECK_EQUAL(printed(0.0f), "0.0");
    CHECK_EQUAL(printed(-0.0f), "-0.0");
    CHECK_EQUAL(printed(std::numeric_limits<float>::infinity()), "inf");
    CHECK_EQUAL(printed(-std::numeric_limits<float>::infinity()), "-inf");
    CHECK_EQUAL(printed(std::numeric_limits<float>::quiet_NaN()), "nan");
}
