#include "test.h"

#include "build_helpers.h"

#include <cstdint>
#include <string>

// `wrap(...)` (docs/design/wrapping.md): the whole-number sums written inside its brackets go round instead of stopping
// the program, each built at -O0 and -O2.

TEST(wrapGoesRoundAtEveryTypesEdge) {
    const ProgramRun run = buildAndRun("wrapEdges", R"(a: u8 = 255
b: i8 = -128
c: i16 = 32767
d: i32 = -2147483648
e: u32 = 3
f: i64 = 9223372036854775807
g: u64 = 18446744073709551615
h: u16 = 65535
print(wrap(a + 1))
print(wrap(b - 1))
print(wrap(c + 1))
print(wrap(d - 1))
print(wrap(e - 5))
print(wrap(f + 1))
print(wrap(g + 1))
print(wrap(h * h))
)");
    CHECK_EQUAL(run.output,
                textLines({"0", "127", "-32768", "2147483647", "4294967294", "-9223372036854775808", "0", "1"}));
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// The smallest i8 has no positive twin, so it comes back as itself; LLVM's own division by -1 would be undefined.
TEST(wrapGoesRoundWhenNegatingAndDividing) {
    const ProgramRun run = buildAndRun("wrapNegate", R"(b: i8 = -128
minusOne: i8 = -1
seven: i8 = -7
print(wrap(-b))
print(wrap(b // minusOne))
print(wrap(b % minusOne))
print(wrap(seven // minusOne))
print(wrap(seven // 2))
smallest: i64 = -9223372036854775808
wide := -1
print(wrap(smallest // wide))
)");
    CHECK_EQUAL(run.output, textLines({"-128", "-128", "0", "7", "-4", "-9223372036854775808"}));
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

TEST(wrapGoesRoundInPowersAndConversions) {
    const ProgramRun run = buildAndRun("wrapPowers", R"(a: u8 = 3
b: i8 = -3
n := 3
k := 64
print(wrap(a^6))
print(wrap(b^5))
print(wrap(n^k))
print(wrap(fastPower(n, k)))
print(wrap(2^k))
big := 300
print(wrap(big -> u8))
print(wrap(-big -> u8))
print(wrap(-1 * n -> u64))
print(wrap(a -> i64))
)");
    std::uint64_t power = 1;
    for (int count = 0; count < 64; ++count) {
        power *= 3;
    }
    const std::string threes = std::to_string(static_cast<std::int64_t>(power));
    CHECK_EQUAL(run.output, textLines({"217", "13", threes, threes, "0", "44", "212", "18446744073709551613", "3"}));
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// A written number too big for its type goes round with the sum it is in, as 300 and 44 are one number mod 256 (the
// user's choice): the golden ratio's hash constant is past an i64's largest.
TEST(wrapTakesWrittenNumbersOfAnySize) {
    const ProgramRun run = buildAndRun("wrapWritten", R"(small: u8 = 200
print(wrap(small + 300))
print(wrap(300 - small))
print(wrap(small * -3))
print(wrap(300 -> u8))
print(wrap(200 -> i8))
print(wrap(200 + 100 -> u8))
h := 12345
print(wrap(h * 0x9E3779B97F4A7C15))
const low := wrap(300 -> u8)
print(low)
)");
    const std::uint64_t hash = 12345 * 0x9E3779B97F4A7C15ULL;
    CHECK_EQUAL(run.output, textLines({"244", "100", "168", "44", "-56", "44",
                                       std::to_string(static_cast<std::int64_t>(hash)), "44"}));
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

TEST(wrapMakesARandomNumberGenerator) {
    const ProgramRun run = buildAndRun("wrapRandom", R"(state: u64 = 42
for _ in 0 ..< 1000 do state = wrap(state * 6364136223846793005 + 1442695040888963407)
print(state)
)");
    std::uint64_t state = 42;
    for (int count = 0; count < 1000; ++count) {
        state = state * 6364136223846793005U + 1442695040888963407U;
    }
    CHECK_EQUAL(run.output, std::to_string(state) + "\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// Only the text inside the brackets: a called function keeps its checks, and so does the rest of the line.
TEST(wrapDoesntReachIntoCalledFunctions) {
    const ProgramRun run = buildAndRun("wrapCalled", R"(next(n: u8) -> u8 := n + 1
a: u8 = 255
print(wrap(next(a + 1)))
print(wrap(next(a)))
)");
    CHECK_EQUAL(run.output, "1\n");
    CHECK_EQUAL(run.errors, textLines({"error at run time: 255 + 1 doesn't fit in u8", " --> program.car:1:24 in next",
                                       "called from program.car:4:12"}));
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
}

TEST(wrapEndsAtItsClosingBracket) {
    const ProgramRun run = buildAndRun("wrapEnds", R"(a: u8 = 255
print(wrap(wrap(a + 1) - 1))
print(wrap(a + 2) + a)
)");
    CHECK_EQUAL(run.output, "255\n");
    CHECK_EQUAL(run.errors, runtimeError("1 + 255 doesn't fit in u8", 3, 19));
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
}

// What has no answer to go round to still stops the program.
TEST(wrapStillStopsWhereThereIsNoAnswer) {
    const ProgramRun zero = buildAndRun("wrapZero", "n := 0\nprint(wrap(5 // n))\n");
    CHECK_EQUAL(zero.errors, runtimeError("division by zero", 2, 14));
    const ProgramRun huge = buildAndRun("wrapFloor", "x := 1e30\nprint(wrap(floor(x)))\n");
    CHECK_EQUAL(huge.errors, runtimeError("1e30 doesn't fit in i64", 2, 12));
    const ProgramRun negative = buildAndRun("wrapNegativePower", "k := -3\nprint(wrap(10^k))\n");
    CHECK_EQUAL(negative.exitCode, runtimeErrorExitCode);
}
