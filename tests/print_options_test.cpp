#include "test.h"

#include "build_helpers.h"

#include "runtime/runtime.h"

#include <array>
#include <bit>
#include <charconv>
#include <cstdint>
#include <limits>
#include <random>
#include <string>

// `print` of several values, and its options `decimals` and `width` (docs/design/numbers.md), built and run, each at
// -O0 and -O2 (build_helpers.h); then the digits themselves against C++'s own std::to_chars.

TEST(printTakesSeveralValuesWithASpaceBetween) {
    const ProgramRun run = buildAndRun("printSeveral", R"(x := 2.5
n := 3
h: f32 = 0.1
top: u64 = 18446744073709551615
print(x, n)
print(1, -2, true, h, top, nan)
print(n, (1, x), n)
)");
    CHECK_EQUAL(run.output, "2.5 3\n1 -2 true 0.1 18446744073709551615 nan\n3 (1, 2.5) 3\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// The true value's digits, correctly rounded, a tie to the even digit, zeros kept; whole numbers stay whole.
TEST(decimalsSetsTheDigitsAfterThePoint) {
    const ProgramRun run = buildAndRun("printDecimals", R"(y := 2.5
print(y, decimals = 2)
print(2.675, 0.125, 0.375, decimals = 2)
print(y, 3.5, decimals = 0)
print((1, y, (third := 1 / 3, yes := true)), decimals = 3)
print(3, inf, -inf, nan, decimals = 2)
print(1e22, 1e-9, -0.001, decimals = 2)
h: f32 = 0.1
print(h, decimals = 10)
print(0.9999, decimals = 2)
decimals := 1
print(y, decimals = decimals)
print(y, decimals)
)");
    const std::string first = "2.50\n2.67 0.12 0.38\n2 4\n(1, 2.500, (third := 0.333, yes := true))\n3 inf -inf nan\n";
    const std::string second = "10000000000000000000000.00 0.00 -0.00\n0.1000000015\n1.00\n2.5\n2.5 1\n";
    CHECK_EQUAL(run.output, first + second);
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// Each value pushed right to at least that many characters; a longer one is printed whole, never cut.
TEST(widthLinesColumnsUp) {
    const ProgramRun run = buildAndRun("printWidth", R"(x := 17.678
print(0.25, 3.5, 3.2, decimals = 2, width = 6)
print(1.25, x, 10.0, width = 6, decimals = 2)
print(1, true, -7, 2.5, width = 5)
print(123456, 1, width = 3)
w: u8 = 4
print(7, width = w)
print(7, width = 0)
)");
    const std::string table = "  0.25   3.50   3.20\n  1.25  17.68  10.00\n";
    CHECK_EQUAL(run.output, table + "    1  true    -7   2.5\n123456   1\n   7\n7\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// An option out of its range while running stops the program before anything of the line is printed.
TEST(anOptionOutOfRangeStopsTheProgram) {
    const ProgramRun negative = buildAndRun("printNegativeDecimals", R"(d := -3
print(1.5, decimals = d)
)");
    CHECK_EQUAL(negative.output, "");
    CHECK_EQUAL(negative.errors, runtimeError("-3 isn't in 0 .. 1074, which `decimals` takes", 2, 23));
    CHECK_EQUAL(negative.exitCode, runtimeErrorExitCode);
    const ProgramRun wide = buildAndRun("printTooWide", R"(w: u64 = 18446744073709551615
print(1, 2, width = w)
)");
    CHECK_EQUAL(wide.output, "");
    CHECK_EQUAL(wide.errors, runtimeError("18446744073709551615 isn't in 0 .. 1000, which `width` takes", 2, 21));
}

namespace {

std::string fixedText(double value, int decimals) {
    std::array<char, runtime::cellTextBytes> text;
    const int length = runtime::caracalFormatFixed(value, decimals, text.data());
    return std::string(text.data(), static_cast<std::size_t>(length));
}

std::string libraryText(double value, int decimals) {
    std::array<char, runtime::cellTextBytes> text;
    const std::to_chars_result written =
        std::to_chars(text.data(), text.data() + text.size(), value, std::chars_format::fixed, decimals);
    return std::string(text.data(), written.ptr);
}

} // namespace

TEST(fixedDigitsMatchTheLibraryOnRandomDecimals) {
    std::mt19937_64 random(20261208);
    for (int round = 0; round < 20000; ++round) {
        const double anySize = std::bit_cast<double>(random());
        const double everyday = static_cast<double>(static_cast<std::int64_t>(random() >> 34)) / 1024.0;
        const int decimals = static_cast<int>(random() % 20);
        if (anySize == anySize) {
            REQUIRE_EQUAL(fixedText(anySize, decimals), libraryText(anySize, decimals));
        }
        // Over 1024, so many are exact ties.
        REQUIRE_EQUAL(fixedText(everyday, decimals % 10), libraryText(everyday, decimals % 10));
    }
}

TEST(fixedDigitsMatchTheLibraryAtTheEdges) {
    const double smallest = std::numeric_limits<double>::denorm_min();
    const double largest = std::numeric_limits<double>::max();
    const double smallestNormal = std::numeric_limits<double>::min();
    for (const double value : {0.0, -0.0, smallest, -smallest, smallestNormal, largest, -largest, 0.5, 1.5, 0x1p52,
                               0x1p53, 0x1p-1, 9.995, 999999999.9999999, 1e9, 1e18}) {
        for (const int decimals : {0, 1, 2, 8, 9, 10, 18, 323, 324, 1073, 1074}) {
            CHECK_EQUAL(fixedText(value, decimals), libraryText(value, decimals));
        }
    }
}
