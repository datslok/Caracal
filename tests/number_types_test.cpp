#include "test.h"

#include "build_helpers.h"

#include <string>

// Every number type built and run, each at -O0 and -O2 (build_helpers.h): its sums, its overflow checks naming the
// type, unsigned comparisons and printing (docs/design/numbers.md, docs/design/comparisons.md).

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
if a > b then
    print(1)
if b < a then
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
if y == x then
    print(1)
third: f32 = 1 / 3
if third * 3.0 == 1.0 then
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

// `inf`, `∞` and `nan` take the type they meet, as a written decimal does: as an f32 they are the f32's own.
TEST(infAndNanMeetAnF32) {
    const ProgramRun run = buildAndRun("f32InfNan", R"(a: f32 = inf
print(a)
b: f32 = -∞
print(b)
c: f32 = nan
print(c)
const huge := inf
d: f32 = huge
print(d)
)");
    CHECK_EQUAL(run.output, "inf\n-inf\nnan\ninf\n");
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

// Whole numbers of any two types compare by their true values (docs/design/comparisons.md): C's rule would make -1
// equal a u64's largest as bits, and put -1 above 255 when a u8 meets an i8. The false comparisons print nothing.
TEST(wholeNumbersOfAnyTwoTypesCompareByTrueValue) {
    const ProgramRun run = buildAndRun("mixedCompare", R"(big: u64 = 18446744073709551615
neg: i64 = -1
if neg < big then print(1)
if big > neg then print(2)
if neg != big then print(3)
if big >= neg then print(4)
if neg <= big then print(5)
if neg == big then print(90)
if big < neg then print(91)
byte: u8 = 255
tiny: i8 = -1
if tiny < byte then print(6)
if byte > tiny then print(7)
if tiny == byte then print(92)
count: u32 = 4000000000
if neg < count then print(8)
five: u64 = 5
also: i64 = 5
if five == also then print(9)
if also >= five then print(10)
small: i8 = -100
if small < also then print(11)
same: u32 = 255
if byte == same then print(12)
word: u32 = 1
minus: i32 = -1
if minus < word then print(13)
if minus > word then print(93)
if neg < byte < big then print(14)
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
if lives < 300 then print(1)
if 300 > lives then print(2)
if lives != -1 then print(3)
if lives < 100000000000000000000 then print(4)
if lives < 300 < 400 then print(5)
if -1 < lives then print(6)
if lives == -1 then print(90)
if lives > 300 then print(91)
if 300 <= lives then print(92)
)",
        {trueAbove, trueAbove, trueBelow, trueAbove, trueAbove, trueBelow, falseBelow, falseAbove, falseAbove});
    CHECK_EQUAL(run.output, "1\n2\n3\n4\n5\n6\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// An f32 and an f64 compare by true value, the f32 widened exactly (the user's choice, docs/design/comparisons.md): the
// f32 nearest 0.1 is not the f64 nearest 0.1, as in Julia and numpy; nan answers false but for `!=`; in a chain, each
// pair is compared in its own types.
TEST(anF32ComparesWithAnF64ByTrueValue) {
    const ProgramRun run = buildAndRun("f32AgainstF64", R"(speed: f32 = 2.5
limit: f64 = 3.0
if speed < limit then print(1)
if limit > speed then print(2)
a: f32 = 0.1
b: f64 = 0.1
if a != b then print(3)
if a > b then print(4)
if a == b then print(90)
c: f32 = 0.5
d: f64 = 0.5
if c == d then print(5)
if d <= c then print(6)
odd: f64 = nan
if speed != odd then print(7)
if speed < odd then print(91)
if odd >= speed then print(92)
huge: f32 = 3.0e38
if huge < 1.0e300 then print(8)
if c < limit < huge then print(9)
)");
    CHECK_EQUAL(run.output, "1\n2\n3\n4\n5\n6\n7\n8\n9\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// A written number inside the range warns too when every value gives the same answer, at either end (the user's
// choice, docs/design/comparisons.md), and the answer is still right; one step inside either end stays quiet.
TEST(aWrittenNumberAtTheEdgeOfTheRangeWarns) {
    const std::string always = "always-true-or-false: always ";
    const ProgramRun run =
        buildAndRun("edgeOfRangeCompare", R"(lives: u8 = 0
top: u8 = 255
if lives >= 0 then print(1)
if top <= 255 then print(2)
if 0 <= lives then print(3)
small: i64 = -9223372036854775808
if small >= -9223372036854775808 then print(4)
if top > 255 then print(90)
if lives < 0 then print(91)
if top >= 1 then print(5)
if top > 0 then print(6)
if lives <= 254 then print(7)
if lives < 255 then print(8)
)",
                    {always + "true: a u8 is at least 0", always + "true: a u8 is at most 255",
                     always + "true: a u8 is at least 0", always + "true: an i64 is at least -9223372036854775808",
                     always + "false: a u8 is at most 255", always + "false: a u8 is at least 0"});
    CHECK_EQUAL(run.output, "1\n2\n3\n4\n5\n6\n7\n8\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// A whole number against a decimal by their true values, as Python compares them (docs/design/comparisons.md): past
// 2^53 converting first would make 2^53 + 1 equal 2^53, and a u64's largest equal 2^64. Up to 32 bits a whole number
// converts exactly; 64 bits take the runtime's check. nan answers false, but true for `!=`.
TEST(aWholeNumberComparesWithADecimalByTrueValue) {
    const ProgramRun run = buildAndRun("wholeDecimalCompare", R"(steps: i64 = 1000
t: f64 = 999.5
if t < steps then print(1)
if steps > t then print(2)
big: i64 = 9007199254740993
edge: f64 = 9007199254740992.0
if big != edge then print(3)
if big > edge then print(4)
if big == edge then print(90)
huge: u64 = 18446744073709551615
top: f64 = 18446744073709551616.0
if huge < top then print(5)
if top <= huge then print(91)
byte: u8 = 200
half: f32 = 200.5
if byte < half then print(6)
small: i32 = -7
if small < half then print(7)
odd: f64 = nan
if steps != odd then print(8)
if steps < odd then print(92)
if steps == odd then print(93)
if odd >= steps then print(94)
neg: i64 = -9007199254740993
low: f64 = -9007199254740992.0
if neg < low then print(9)
if low <= big then print(10)
wide: i64 = 16777217
single: f32 = 16777216.0
if wide > single then print(11)
if t < steps < top then print(12)
)");
    CHECK_EQUAL(run.output, "1\n2\n3\n4\n5\n6\n7\n8\n9\n10\n11\n12\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// A written number against the other kind compares by its true value too, worked out while compiling (the user's
// choice, docs/design/comparisons.md): `steps < 999.5` is `steps <= 999`; a written whole number an f64 can't hold
// exactly isn't rounded first. One that can't ever match warns.
TEST(aWrittenNumberComparesWithTheOtherKindByTrueValue) {
    const std::string always = "always-true-or-false: always ";
    const std::string fraction = "an i64 holds whole numbers, never 999.5";
    const std::string inexact = "an f64 can't be exactly 9007199254740993";
    const ProgramRun run =
        buildAndRun("writtenWholeDecimalCompare", R"(steps: i64 = 1000
if steps < 1000.5 then print(1)
if steps > 999.5 then print(2)
if steps <= 1000.0 then print(3)
if steps >= 1000.0 then print(4)
if 999.5 < steps then print(5)
if steps == 1000.0 then print(6)
if steps != 999.5 then print(7)
if steps < 999.5 then print(90)
if steps == 999.5 then print(91)
lives: u8 = 3
if lives < 1e300 then print(8)
if lives > -0.5 then print(9)
if steps < inf then print(10)
if steps != nan then print(11)
x: f64 = 9007199254740992.0
if x < 9007199254740993 then print(12)
if x == 9007199254740993 then print(92)
if x != 9007199254740993 then print(13)
if 9007199254740993 > x then print(14)
if x >= 9007199254740993 then print(93)
y: f32 = 16777216.0
if y < 16777217 then print(15)
if steps < 1000.5 < 2000 then print(16)
if -0.5 < steps then print(17)
)",
                    {always + "true: " + fraction, always + "false: " + fraction, always + "true: a u8 is at most 255",
                     always + "true: a u8 is at least 0", always + "true: an i64 is at most 9223372036854775807",
                     always + "true: nan is never equal, less or greater", always + "false: " + inexact,
                     always + "true: " + inexact});
    CHECK_EQUAL(run.output, "1\n2\n3\n4\n5\n6\n7\n8\n9\n10\n11\n12\n13\n14\n15\n16\n17\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// `->` between whole types keeps the value, read by its own type's sign; to a decimal, the nearest one; a decimal to
// the other decimal, the nearest; to its own type, the value as it is, without a word (docs/design/numbers.md).
TEST(anArrowConvertsBetweenNumberTypes) {
    const ProgramRun run = buildAndRun("arrowConvert", R"(big: i64 = 200
print(big -> u8)
small: i8 = -5
print(small -> i64)
print(small -> i16)
byte: u8 = 255
print(byte -> i16)
print(byte -> u64)
huge: u64 = 18446744073709551615
print(huge -> f64)
n := 16_777_217
print(n -> f32)
print(n -> f64)
x: f32 = 0.1
print(x -> f64)
y := 0.1
print(y -> f32)
print(y -> f64)
print((small -> f64) / 2)
print(big + 1 -> u8)
)");
    const std::string wholes = "200\n-5\n-5\n255\n255\n";
    const std::string decimals = "1.8446744073709552e19\n16777216.0\n16777217.0\n0.10000000149011612\n0.1\n0.1\n";
    CHECK_EQUAL(run.output, wholes + decimals + "-2.5\n201\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// A whole number meeting a decimal becomes that decimal's type, for that sum only, the nearest decimal as `->` gives
// (the user's rule, docs/design/numbers.md): a written decimal is an f64; an f32 keeps the sum in f32.
TEST(aWholeNumberMeetingADecimalBecomesItsType) {
    const ProgramRun run = buildAndRun("wholeMeetsDecimal", R"(n := 2
print(n + 0.5)
print(0.5 * n)
dt := 0.1
i := 3
print(i * dt)
k: i32 = 3
x: f32 = 0.1
print(k * x)
m := 16_777_217
zero: f32 = 0.0
print(m + zero)
print(m + 0.0)
big: u64 = 18446744073709551615
print(big + 0.0)
seven := 7
print(seven / 0.5)
print(seven // 2.0)
print(seven % 2.5)
t := i * dt
t += n
print(t)
)");
    const std::string sums = "2.5\n1.0\n0.30000000000000004\n0.3\n16777216.0\n16777217.0\n1.8446744073709552e19\n";
    CHECK_EQUAL(run.output, sums + "14.0\n3.0\n2.0\n2.3\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// A whole number to a whole power stays whole, in the base's type, whatever the exponent's whole type (the user's
// rules, docs/design/powers.md); written ones are worked out exactly, so only the final value must fit.
TEST(aWholePowerStaysWholeInTheBasesType) {
    const ProgramRun run = buildAndRun("wholePower", R"(n := 3
print(n^4)
print(n²)
print(2^10)
print(2^63 - 1)
print(2^3^2)
b: u8 = 3
k: i64 = 5
print(b^k)
m: i8 = -2
seven: u16 = 7
print(m^seven)
print(0^0)
print((-1)^3)
print((-1)^4)
one := 1
huge: u64 = 18446744073709551615
print(one^huge)
x := 5
x ^= 2
print(x)
small: i16 = 10
print(small^4 -> i64)
)");
    CHECK_EQUAL(run.output, "81\n9\n1024\n9223372036854775807\n512\n243\n-128\n1\n-1\n1\n1\n25\n10000\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// A whole power too large for its type stops the program, naming base and power, the power by its own type's sign;
// a negative power of a whole number, known only at run time, stops it too.
TEST(aWholePowerThatDoesntFitOrIsNegativeStops) {
    const ProgramRun tooLarge = buildAndRun("powerTooLarge", R"(n := 3
print(n^39)
print(n^40)
)");
    CHECK_EQUAL(tooLarge.output, "4052555153018976267\n");
    CHECK_EQUAL(tooLarge.errors, runtimeError("3 ^ 40 doesn't fit in i64", 3, 8));
    CHECK_EQUAL(tooLarge.exitCode, runtimeErrorExitCode);
    const ProgramRun hugeExponent = buildAndRun("powerHugeExponent", R"(m: i8 = 2
e: u64 = 18446744073709551615
print(m^e)
)");
    CHECK_EQUAL(hugeExponent.errors, runtimeError("2 ^ 18446744073709551615 doesn't fit in i8", 3, 8));
    const ProgramRun negative = buildAndRun("powerNegative", R"(n := 2
k := -3
print(n^k)
)");
    CHECK_EQUAL(negative.errors, runtimeError("2 ^ -3 isn't a whole number; make the base a decimal", 3, 8));
    CHECK_EQUAL(negative.exitCode, runtimeErrorExitCode);
}

// A written number converted takes the type, checked while compiling as any written number is.
TEST(anArrowGivesAWrittenNumberItsType) {
    const ProgramRun run = buildAndRun("arrowWritten", R"(print(200 -> u8)
print(16_777_217 -> f32)
print(1.5 -> f32)
print((7 -> f32) / 2)
print(-1 -> i8)
)");
    CHECK_EQUAL(run.output, "200\n16777216.0\n1.5\n3.5\n-1\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// A whole number its new type can't hold stops the program, naming the value as it was (the user's rule,
// docs/design/numbers.md): too large, negative into an unsigned type, and an unsigned one past the signed largest.
TEST(aConversionThatDoesntFitStops) {
    const ProgramRun tooLarge = buildAndRun("arrowTooLarge", R"(big := 300
print(big -> u8)
)");
    CHECK_EQUAL(tooLarge.errors, runtimeError("300 doesn't fit in u8", 2, 11));
    CHECK_EQUAL(tooLarge.exitCode, runtimeErrorExitCode);
    const ProgramRun negative = buildAndRun("arrowNegative", R"(n := -1
print(n -> u64)
)");
    CHECK_EQUAL(negative.errors, runtimeError("-1 doesn't fit in u64", 2, 9));
    const ProgramRun unsignedLarge = buildAndRun("arrowUnsigned", R"(n: u64 = 18446744073709551615
print(n -> i64)
)");
    CHECK_EQUAL(unsignedLarge.errors, runtimeError("18446744073709551615 doesn't fit in i64", 2, 9));
    const ProgramRun sameSize = buildAndRun("arrowSameSize", R"(n: u8 = 200
print(n -> i8)
)");
    CHECK_EQUAL(sameSize.errors, runtimeError("200 doesn't fit in i8", 2, 9));
    const ProgramRun small = buildAndRun("arrowSmall", R"(n: i16 = -129
print(n -> i8)
)");
    CHECK_EQUAL(small.errors, runtimeError("-129 doesn't fit in i8", 2, 9));
}
