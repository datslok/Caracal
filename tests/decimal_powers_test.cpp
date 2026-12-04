#include "test.h"

#include "build_helpers.h"

#include <string>

// Decimal powers built and run, each at -O0 and -O2 (build_helpers.h): correctly rounded whether worked out while
// compiling or at run time, the exact shortcuts, the types, and a whole exponent past what a decimal holds exactly
// (docs/design/powers.md). The expected digits come from Python's decimal module at 80 digits, not from LLVM libc.

// 1.2's nearest cube is 1.7279999999999998; multiplied out, 1.2 * 1.2 * 1.2 is 1.728. So every way of writing the
// cube must give the first, folded or not.
TEST(aDecimalPowerIsCorrectlyRoundedHoweverItIsWritten) {
    const ProgramRun run = buildAndRun("decimalPower", R"(x := 1.2
k := 3
print(x^k)
print(x^3)
print(x^3.0)
print(x³)
print(1.2^3)
print(1.2^3.0)
b := 1.1
y := 2.5
print(b^y)
print(1.1^2.5)
)");
    const std::string cubes = "1.7279999999999998\n1.7279999999999998\n1.7279999999999998\n1.7279999999999998\n";
    CHECK_EQUAL(run.output, cubes + "1.7279999999999998\n1.7279999999999998\n1.2690587062858836\n1.2690587062858836\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// A whole number to a negative power written in the code is a decimal (the user's rule, docs/design/powers.md); a
// written one takes the type it meets, so with an f32 it is the f32 nearest 0.001.
TEST(aWholeNumberToAWrittenNegativePowerIsADecimal) {
    const ProgramRun run = buildAndRun("writtenNegativePower", R"(print(10^-3)
n := 2
print(n^-1)
print(2⁻¹)
u: u8 = 4
print(u^-2)
t: f32 = 2
print(t * 10^-3)
)");
    CHECK_EQUAL(run.output, "0.001\n0.5\n0.5\n0.0625\n0.002\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// The shortcuts give what the power gives, also where a plain square root wouldn't: (-0.0)^0.5 is 0.0 and
// (-inf)^0.5 is inf; x^0 is 1 even for nan, as C's pow.
TEST(theExactShortcutsEqualThePower) {
    const ProgramRun run = buildAndRun("powerShortcuts", R"(x := 3.0
print(x^2)
print(x^-1)
print(x^0.5)
print(x^1)
z := -0.0
print(z^0.5)
m := -inf
print(m^0.5)
q := nan
print(q^0)
print(z^-1)
)");
    CHECK_EQUAL(run.output, "9.0\n0.3333333333333333\n1.7320508075688772\n3.0\n0.0\ninf\n1.0\n-inf\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// The answer has the base's type, a whole base taking a decimal exponent's (the user's rule): an f32 base gives an
// f32, `^=` keeps the type.
TEST(aDecimalPowerHasTheBasesType) {
    const ProgramRun run = buildAndRun("powerTypes", R"(a: f32 = 2
print(a^0.5)
c: f32 = 1.5
print(c^2.5)
k: u16 = 2
print(c^k)
n: i32 = 4
y: f32 = 0.5
print(n^y)
w := 9
print(w^0.5)
x := 16.0
x ^= 0.25
print(x)
)");
    CHECK_EQUAL(run.output, "1.4142135\n2.755676\n2.25\n2.0\n3.0\n2.0\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// Past 2^53 (an f64) or 2^24 (an f32) a whole exponent rounds, but its oddness still gives a negative base's sign
// (the user's rule, docs/design/powers.md): every decimal there is even.
TEST(aHugeOddExponentKeepsANegativeBasesSign) {
    const ProgramRun run = buildAndRun("hugeExponent", R"(c := -2.0
odd: i64 = 9007199254740993
print(c^odd)
print(c^(odd + 1))
h := -0.5
print(h^odd)
one: f32 = -1
oddF32: i64 = 16777217
print(one^oddF32)
print(one^(oddF32 + 1))
top: u64 = 18446744073709551615
print(one^top)
print((-1.0)^9007199254740993)
)");
    CHECK_EQUAL(run.output, "-inf\ninf\n-0.0\n-1.0\n1.0\n-1.0\n-1.0\n");
    CHECK_EQUAL(run.exitCode, 0);
}
