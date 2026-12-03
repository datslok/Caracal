#include "test.h"

#include "build_helpers.h"

#include <string>

// Every number type built and run, each at -O0 and -O2 (build_helpers.h): its sums, its overflow checks naming the
// type, unsigned comparisons and printing (docs/design/numbers.md).

namespace {

constexpr unsigned long runtimeErrorExitCode = 101;

std::string runtimeError(const std::string& message, int line, int column) {
    return "error at run time: " + message + "\n --> program.car:" + std::to_string(line) + ":" +
           std::to_string(column) + "\n";
}

} // namespace

TEST(everyWholeTypeAddsAndPrints) {
    const ProgramRun run = buildAndRun("wholeTypes", R"(a: i8 = -100
b: i16 = 30000
c: i32 = -2000000000
d: u8 = 250
e: u16 = 65000
f: u32 = 4000000000
print(a - 28)
print(b + 2767)
print(c - 147483648)
print(d + 5)
print(e + 535)
print(f + 294967295)
)");
    CHECK_EQUAL(run.output, "-128\n32767\n-2147483648\n255\n65535\n4294967295\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

TEST(aU64PrintsPastTheLargestI64) {
    const ProgramRun run = buildAndRun("u64Print", R"(big: u64 = 9223372036854775807
big += 1
print(big)
print(big / 2)
)");
    CHECK_EQUAL(run.output, "9223372036854775808\n4.611686018427388e18\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// Written whole numbers are exact at any size while compiling; only the final value must fit (docs/design/numbers.md).
TEST(eachTypesWholeRangeCanBeWritten) {
    const ProgramRun run = buildAndRun("wholeRange", R"(biggest: u64 = 18446744073709551615
lowest: i64 = -9223372036854775808
print(biggest)
print(lowest)
print(9223372036854775807 + 1 - 1)
)");
    CHECK_EQUAL(run.output, "18446744073709551615\n-9223372036854775808\n9223372036854775807\n");
    CHECK_EQUAL(run.exitCode, 0);
}

TEST(aU8OverflowNamesItsType) {
    const ProgramRun run = buildAndRun("u8Overflow", R"(x: u8 = 255
x += 1
)");
    CHECK_EQUAL(run.errors, runtimeError("255 + 1 doesn't fit in u8", 2, 3));
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
}

TEST(anUnsignedNumberCantGoBelowZero) {
    const ProgramRun run = buildAndRun("u32Below", R"(x: u32 = 3
x -= 5
)");
    CHECK_EQUAL(run.errors, runtimeError("3 - 5 doesn't fit in u32", 2, 3));
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
}

TEST(aU64OverflowPrintsItsNumbersUnsigned) {
    const ProgramRun run = buildAndRun("u64Overflow", R"(x: u64 = 9223372036854775807
y := x * 2 + 1
print(y)
print(y + 1)
)");
    CHECK_EQUAL(run.output, "18446744073709551615\n");
    CHECK_EQUAL(run.errors, runtimeError("18446744073709551615 + 1 doesn't fit in u64", 4, 9));
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
}

TEST(anI16MultiplicationOverflows) {
    const ProgramRun run = buildAndRun("i16Overflow", R"(grow(n: i16) -> i16 := n * 2
print(grow(16383))
print(grow(16384))
)");
    CHECK_EQUAL(run.output, "32766\n");
    CHECK_EQUAL(run.errors, textLines({"error at run time: 16384 * 2 doesn't fit in i16",
                                       " --> program.car:1:26 in grow", "called from program.car:3:7"}));
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
}

TEST(negatingTheSmallestI8Overflows) {
    const ProgramRun run = buildAndRun("i8Negate", R"(x: i8 = -128
print(-x)
)");
    CHECK_EQUAL(run.errors, runtimeError("-(-128) doesn't fit in i8", 2, 7));
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
}

TEST(smallSignedTypesFloorDivide) {
    const ProgramRun run = buildAndRun("i16Floor", R"(a: i16 = -7
print(a // 2)
print(a % 2)
smallest: i16 = -32768
print(smallest % -1)
print(smallest // -1)
)");
    CHECK_EQUAL(run.output, "-4\n1\n0\n");
    CHECK_EQUAL(run.errors, runtimeError("-32768 // -1 doesn't fit in i16", 6, 16));
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
}

TEST(unsignedTypesFloorDivide) {
    const ProgramRun run = buildAndRun("u32Floor", R"(a: u32 = 4000000007
print(a // 2)
print(a % 4)
zero: u32 = 0
print(a % zero)
)");
    CHECK_EQUAL(run.output, "2000000003\n3\n");
    CHECK_EQUAL(run.errors, runtimeError("division by zero", 5, 9));
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
}

// 200 as a signed byte is -56, so a signed comparison would put it below 100.
TEST(unsignedNumbersCompareUnsigned) {
    const ProgramRun run = buildAndRun("u8Compare", R"(a: u8 = 200
b: u8 = 100
if a > b:
    print(1)
if b < a:
    print(2)
)");
    CHECK_EQUAL(run.output, "1\n2\n");
}

TEST(wholeDivisionGivesAnF64) {
    const ProgramRun run = buildAndRun("i32Divide", R"(a: i32 = 7
print(a / 2)
)");
    CHECK_EQUAL(run.output, "3.5\n");
}

// An f32 holds whole numbers exactly only up to 2^24, so 16777216 + 1 rounds back: in f64 it wouldn't.
TEST(f32SumsRoundAsF32) {
    const ProgramRun run = buildAndRun("f32Sum", R"(x: f32 = 16777216
y := x + 1.0
if y == x:
    print(1)
third: f32 = 1 / 3
if third * 3.0 == 1.0:
    print(2)
)");
    CHECK_EQUAL(run.output, "1\n2\n");
}

// An f32 prints its own shortest digits, no type mark, an exponent from 10^8 up (docs/design/numbers.md).
TEST(anF32PrintsItsOwnShortestDigits) {
    const ProgramRun run = buildAndRun("f32Print", R"(x: f32 = 0.1
print(x)
print(x * 3)
big: f32 = 123456789.0
print(big)
)");
    CHECK_EQUAL(run.output, "0.1\n0.3\n1.2345679e8\n");
    CHECK_EQUAL(run.exitCode, 0);
}

/*
 * A written number meeting an f32 is rounded once, to the nearest f32. Each of these lies just past the halfway
 * point between two f32s, 1 + 2^-24 and 2^60 + 2^36, so it rounds up; read through an f64 first, it lands on that
 * point and rounds to the even f32 below (docs/design/numbers.md).
 */
TEST(aWrittenF32IsRoundedOnce) {
    const ProgramRun run = buildAndRun("f32Reading", R"(x: f32 = 1.00000005960464477539062501
print(x)
w: f32 = -1.00000005960464477539062501
print(w)
y: f32 = 1152921573326323713
print(y)
z: f32 = 1_152_921_504_606_846_976 + 68_719_476_737
print(z)
)");
    CHECK_EQUAL(run.output, "1.0000001\n-1.0000001\n1.1529216e18\n1.1529216e18\n");
    CHECK_EQUAL(run.exitCode, 0);
}

/*
 * Decimals of written numbers are worked out in the type they meet, step by step, as the program would (the user's
 * rule, docs/design/numbers.md): 0.1 * 0.1 is one f32 multiplication, not an f64 one rounded to f32 (0.01).
 */
TEST(writtenDecimalsAreWorkedOutInTheirType) {
    const ProgramRun run = buildAndRun("f32Folding", R"(x: f32 = 0.1 * 0.1
print(x)
a: f32 = 0.1
print(a * 0.1)
y: f32 = 0.1 + 2.3
print(y)
print(0.1 + 0.2)
)");
    CHECK_EQUAL(run.output, "0.010000001\n0.010000001\n2.3999999\n0.30000000000000004\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// `//` and `%` on f32s, at run time and worked out while compiling, as Python's on decimals.
TEST(f32sFloorDivideAndTakeRemainders) {
    const ProgramRun run = buildAndRun("f32FloorDivide", R"(a: f32 = 7.5
b: f32 = 2.0
print(a // b)
print(a % b)
print(-a // b)
print(-a % b)
c: f32 = -7.5 // 2.0
print(c)
d: f32 = -7.5 % 2.0
print(d)
)");
    CHECK_EQUAL(run.output, "3.0\n1.5\n-4.0\n0.5\n-4.0\n0.5\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// Whole numbers of any two types compare by their true values (docs/design/numbers.md): C's rule would make -1 equal
// a u64's largest as bits, and put -1 above 255 when a u8 meets an i8. The false comparisons print nothing.
TEST(wholeNumbersOfAnyTwoTypesCompareByTrueValue) {
    const ProgramRun run = buildAndRun("mixedCompare", R"(big: u64 = 18446744073709551615
neg: i64 = -1
if neg < big: print(1)
if big > neg: print(2)
if neg != big: print(3)
if big >= neg: print(4)
if neg <= big: print(5)
if neg == big: print(90)
if big < neg: print(91)
byte: u8 = 255
tiny: i8 = -1
if tiny < byte: print(6)
if byte > tiny: print(7)
if tiny == byte: print(92)
count: u32 = 4000000000
if neg < count: print(8)
five: u64 = 5
also: i64 = 5
if five == also: print(9)
if also >= five: print(10)
small: i8 = -100
if small < also: print(11)
same: u32 = 255
if byte == same: print(12)
word: u32 = 1
minus: i32 = -1
if minus < word: print(13)
if minus > word: print(93)
if neg < byte < big: print(14)
)");
    CHECK_EQUAL(run.output, "1\n2\n3\n4\n5\n6\n7\n8\n9\n10\n11\n12\n13\n14\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// A written number out of the typed side's range is compared by its true value, with a warning; one beyond 64 bits
// too, and one in the middle of a chain, which compares with the next as written numbers do.
TEST(aWrittenNumberOutOfRangeComparesByTrueValue) {
    const std::string trueAbove = "always-true-or-false: always true: a u8 is at most 255";
    const std::string trueBelow = "always-true-or-false: always true: a u8 is at least 0";
    const std::string falseAbove = "always-true-or-false: always false: a u8 is at most 255";
    const std::string falseBelow = "always-true-or-false: always false: a u8 is at least 0";
    const ProgramRun run = buildAndRun(
        "outOfRangeCompare", R"(lives: u8 = 3
if lives < 300: print(1)
if 300 > lives: print(2)
if lives != -1: print(3)
if lives < 100000000000000000000: print(4)
if lives < 300 < 400: print(5)
if -1 < lives: print(6)
if lives == -1: print(90)
if lives > 300: print(91)
if 300 <= lives: print(92)
)",
        {trueAbove, trueAbove, trueBelow, trueAbove, trueAbove, trueBelow, falseBelow, falseAbove, falseAbove});
    CHECK_EQUAL(run.output, "1\n2\n3\n4\n5\n6\n");
    CHECK_EQUAL(run.exitCode, 0);
}
