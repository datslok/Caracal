#include "test.h"

#include "build_helpers.h"

#include <string>

// The built-in maths functions built and run, each at -O0 and -O2 (build_helpers.h), folded while compiling and at
// run time alike (docs/design/maths.md). The expected digits come from Python's decimal module at 80 digits.

// A square root is exact by IEEE: the nearest decimal, whether written, a variable or an f32, and `√( )` is `sqrt`.
TEST(aSquareRootIsTheNearestDecimalHoweverItIsWritten) {
    const ProgramRun run = buildAndRun("squareRoot", R"(x := 2.0
print(sqrt(x))
print(sqrt(2.0))
print(√(x))
print(√(2.0))
h: f32 = 2
print(sqrt(h))
small: f32 = sqrt(2.0)
print(small)
)");
    CHECK_EQUAL(
        run.output,
        "1.4142135623730951\n1.4142135623730951\n1.4142135623730951\n1.4142135623730951\n" "1.4142135\n1.4142135\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// A whole number becomes an f64, as it does meeting a decimal (docs/design/numbers.md); every whole type alike.
TEST(theSquareRootOfAWholeNumberIsAnF64) {
    const ProgramRun run = buildAndRun("wholeSquareRoot", R"(n := 9
print(sqrt(n))
print(sqrt(16))
u: u8 = 2
print(sqrt(u))
big: u64 = 18446744073709551615
print(sqrt(big))
)");
    CHECK_EQUAL(run.output, "3.0\n4.0\n1.4142135623730951\n4294967296.0\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// IEEE's answers, the program carrying on (the user's choice, docs/design/maths.md): a negative gives nan, -0.0
// keeps its sign, inf stays inf.
TEST(theSquareRootOfANegativeIsNan) {
    const ProgramRun run = buildAndRun("negativeSquareRoot", R"(d := -4.0
print(sqrt(d))
z := -0.0
print(sqrt(z))
print(sqrt(inf))
print(sqrt(nan))
)");
    CHECK_EQUAL(run.output, "nan\n-0.0\ninf\nnan\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// A square root is a value like any other: in a formula, passed on, its type deciding a function's copy.
TEST(aSquareRootIsAValueLikeAnyOther) {
    const ProgramRun run = buildAndRun("squareRootInFormulas", R"(length(x, y) := sqrt(x^2 + y^2)
print(length(3.0, 4.0))
g := 9.81
period := 2 * 3.141592653589793 * sqrt(1.0 / g)
print(period)
print(sqrt(sqrt(16.0)))
)");
    CHECK_EQUAL(run.output, "5.0\n2.0060666807106475\n2.0\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// Decimals to whole numbers, each saying how (docs/design/numbers.md): floor down, trunc toward 0, round to the
// nearest; a variable's answer is an i64.
TEST(floorRoundAndTruncGiveWholeNumbers) {
    const ProgramRun run = buildAndRun("rounding", R"(x := 2.7
print(floor(x))
print(round(x))
print(trunc(x))
y := -2.7
print(floor(y))
print(round(y))
print(trunc(y))
half := -0.5
print(floor(half))
print(trunc(half))
n := floor(x)
m: i64 = n
print(m)
)");
    CHECK_EQUAL(run.output, "2\n3\n2\n-3\n-3\n-2\n-1\n0\n2\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// Ties go to the even neighbour (the user's choice, docs/design/maths.md), at run time and written alike.
TEST(roundBreaksATieTowardTheEvenNeighbour) {
    const ProgramRun run = buildAndRun("roundingTies", R"(a := 0.5
b := 1.5
c := 2.5
d := -2.5
print(round(a))
print(round(b))
print(round(c))
print(round(d))
print(round(2.5))
print(round(3.5))
h: f32 = 2.5
print(round(h))
)");
    CHECK_EQUAL(run.output, "0\n2\n2\n-2\n2\n4\n2\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// A whole number is already whole: it comes back as it is, its type kept. A written answer takes the type it meets,
// as a written number does.
TEST(roundingAWholeNumberKeepsIt) {
    const ProgramRun run = buildAndRun("roundingWhole", R"(k: u8 = 7
print(floor(k))
small: u8 = floor(k)
print(small)
print(round(5))
tiny: u8 = round(2.5)
print(tiny)
)");
    CHECK_EQUAL(run.output, "7\n7\n5\n2\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// Every decimal from the i64's smallest to its largest below 2^63 fits.
TEST(theEdgesOfAnI64Fit) {
    const ProgramRun run = buildAndRun("roundingEdges", R"(top := 9223372036854774784.0
print(floor(top))
bottom := -9223372036854775808.0
print(floor(bottom))
)");
    CHECK_EQUAL(run.output, "9223372036854774784\n-9223372036854775808\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// What doesn't fit stops the program, as `->` does (the user's choice, docs/design/maths.md): too large, 2^63 just
// past the edge, or nan.
TEST(aDecimalThatDoesntFitAnI64StopsTheProgram) {
    const ProgramRun large = buildAndRun("roundingTooLarge", R"(x := 1e30
print(floor(x))
)");
    CHECK_EQUAL(large.errors, runtimeError("1e30 doesn't fit in i64", 2, 7));
    CHECK_EQUAL(large.exitCode, runtimeErrorExitCode);
    const ProgramRun edge = buildAndRun("roundingEdge", R"(x := 9223372036854775808.0
print(trunc(x))
)");
    CHECK_EQUAL(edge.errors, runtimeError("9.223372036854776e18 doesn't fit in i64", 2, 7));
    const ProgramRun notANumber = buildAndRun("roundingNan", R"(q := nan
print(round(q))
)");
    CHECK_EQUAL(notANumber.errors, runtimeError("nan doesn't fit in i64", 2, 7));
}

/*
 * Sines and cosines are correctly rounded (the user's choice, docs/design/maths.md): the nearest decimal to the true
 * value, written or a variable alike. The true values come from Python's decimal module at 120 digits; sin(1e22) is
 * the classic hard case, whose angle needs π to far more digits than an f64 holds.
 */
TEST(sinAndCosAreCorrectlyRounded) {
    const ProgramRun run = buildAndRun("sineCosine", R"(x := 1.0
print(sin(x))
print(cos(x))
print(sin(1.0))
print(cos(1.0))
huge := 1e22
print(sin(huge))
print(cos(huge))
print(sin(1e22))
a := 2.0
print(cos(a))
print(sin(-0.75))
)");
    const std::string ofOne = "0.8414709848078965\n0.5403023058681398\n";
    const std::string hugeSine = "-0.8522008497671888\n";
    const std::string hugeCosine = "0.523214785395139\n";
    const std::string others = "-0.4161468365471424\n-0.6816387600233341\n";
    CHECK_EQUAL(run.output, ofOne + ofOne + hugeSine + hugeCosine + hugeSine + others);
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// An f32 gives an f32, its own nearest; a whole number becomes an f64, as it does meeting a decimal.
TEST(sinAndCosOfAnF32AndAWholeNumber) {
    const ProgramRun run = buildAndRun("sineCosineTypes", R"(h: f32 = 1.0
print(sin(h))
print(cos(h))
big: f32 = 1e22
print(sin(big))
small: f32 = sin(0.5)
print(small)
n := 2
print(cos(n))
print(sin(100))
)");
    CHECK_EQUAL(run.output,
                "0.84147096\n0.5403023\n-0.7340815\n0.47942555\n-0.4161468365471424\n" "-0.5063656411097588\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// IEEE's answers: -0.0 keeps its sign through sin, cos(0) is 1, and the infinities and nan give nan.
TEST(sinAndCosOfSpecialValues) {
    const ProgramRun run = buildAndRun("sineCosineSpecial", R"(z := -0.0
print(sin(z))
print(cos(z))
i := inf
print(sin(i))
print(cos(-i))
q := nan
print(sin(q))
)");
    CHECK_EQUAL(run.output, "-0.0\n1.0\nnan\nnan\nnan\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// `clamp(x, interval)` (the user's choice, docs/design/maths.md): below the start gives the start, past the end the
// end; the number and the ends have one type, as a sum's sides do, so a written end takes the number's type.
TEST(clampKeepsANumberInsideAnInterval) {
    const ProgramRun run = buildAndRun("clamp", R"(x := 300
print(clamp(x, 0 .. 255))
n := -5
print(clamp(n, 0 .. 255))
m := 100
print(clamp(m, 0 .. 255))
small: u8 = 200
print(clamp(small, 0 .. 100))
p := 900.0
screen := 0.0 .. 800.0
print(clamp(p, screen))
print(clamp(-3.5, screen))
h: f32 = 2.5
print(clamp(h, 0 .. 1))
whole := 3
print(clamp(whole, 0.0 .. 1.5))
w := 10
print(clamp(p, 0 .. w))
low := -2
print(clamp(n, low .. 7))
)");
    CHECK_EQUAL(run.output, "255\n0\n100\n100\n800.0\n0.0\n1.0\n1.5\n10.0\n-2\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// A left-out end gives the nearest number of the type inside (the user's choice, docs/design/maths.md): the whole
// number next to it, or the next decimal, so `floor` of a clamp to `0.0 ..< 800.0` is always a pixel of 800.
TEST(clampToALeftOutEndGivesTheNearestNumberInside) {
    const ProgramRun run = buildAndRun("clampOpenEnds", R"(x := 300
print(clamp(x, 0 ..< 256))
print(clamp(x - 400, 0 <.. 10))
top: u8 = 255
print(clamp(top, 0 ..< top))
p := 900.0
screen := 0.0 ..< 800.0
print(clamp(p, screen))
print(floor(clamp(p, screen)))
q := -5.0
print(clamp(q, 0.0 <.. 1.0))
h: f32 = 9.0
print(clamp(h, 0.0 ..< 1.0))
w := 10
print(clamp(p, 0 ..< w))
print(clamp(q, -1.0 <..< 1.0))
)");
    CHECK_EQUAL(run.output,
                "255\n1\n254\n799.9999999999999\n799\n5e-324\n0.99999994\n9.999999999999998\n" "-0.9999999999999999\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// IEEE's answers: nan in gives nan, the infinities are clamped as any number, and an infinite open end gives the
// largest decimal.
TEST(clampOfSpecialValues) {
    const ProgramRun run = buildAndRun("clampSpecial", R"(d := nan
print(clamp(d, 0.0 .. 1.0))
i := inf
print(clamp(i, 0.0 .. 1.0))
print(clamp(-i, 0.0 .. 1.0))
print(clamp(i, 0.0 ..< inf))
z := -0.0
print(clamp(z, 0.0 .. 1.0))
)");
    CHECK_EQUAL(run.output, "nan\n1.0\n0.0\n1.7976931348623157e308\n-0.0\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// All written, it is worked out while compiling: a written number out, taking the type it meets.
TEST(aWrittenClampIsWorkedOutWhileCompiling) {
    const ProgramRun run = buildAndRun("clampWritten", R"(print(clamp(300, 0 .. 255))
tiny: u8 = clamp(300, 0 .. 255)
print(tiny)
print(clamp(2.5, 0 .. 1))
print(clamp(9.0, 0.0 ..< 1.0))
f: f32 = clamp(9.0, 0.0 ..< 1.0)
print(f)
print(clamp(5, 0 <.. 3))
print(clamp(-5, 0 <.. 3))
print(clamp(nan, 0.0 .. 1.0))
)");
    CHECK_EQUAL(run.output, "255\n255\n1.0\n0.9999999999999999\n0.99999994\n3\n1\nnan\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// Limits the wrong way round, or holding nothing of the type, stop the program (the user's choice,
// docs/design/maths.md), each end shown in its own type.
TEST(clampToAnEmptyIntervalStopsTheProgram) {
    const ProgramRun reversed = buildAndRun("clampReversed", R"(low := 10
high := 3
x := 5
print(clamp(x, low .. high))
)");
    CHECK_EQUAL(reversed.errors, runtimeError("can't clamp to an empty interval, 10 .. 3", 4, 7));
    CHECK_EQUAL(reversed.exitCode, runtimeErrorExitCode);
    const ProgramRun open = buildAndRun("clampOpenEmpty", R"(a := 1.0
x := 5.0
print(clamp(x, a <..< a))
)");
    CHECK_EQUAL(open.errors, runtimeError("can't clamp to an empty interval, 1.0 <..< 1.0", 3, 7));
    const ProgramRun edge = buildAndRun("clampEdgeEmpty", R"(top: u8 = 255
print(clamp(top, top <.. top))
)");
    CHECK_EQUAL(edge.errors, runtimeError("can't clamp to an empty interval, 255 <.. 255", 2, 7));
    const ProgramRun nanEnd = buildAndRun("clampNanEnd", R"(q := nan
small: f32 = 2.0
print(clamp(small, 0 ..< (q -> f32)))
)");
    CHECK_EQUAL(nanEnd.errors, runtimeError("can't clamp to an empty interval, 0.0 ..< nan", 3, 7));
}

/*
 * `fastPower` squares and multiplies in one fixed order (docs/design/powers.md), folded and at run time alike. 1.3^15
 * tells the ways apart: squaring gives …794, one by one …8, the nearest, which `^` gives, …78. A negative power is 1
 * over the positive one (the user's choice, docs/design/maths.md). Expected digits from a squaring loop in Python.
 */
TEST(fastPowerMultipliesByRepeatedSquaring) {
    const ProgramRun run = buildAndRun("fastPower", R"(x := 1.3
k := 15
print(fastPower(x, k))
print(fastPower(x, 15))
print(fastPower(1.3, 15))
print(x^15)
print(fastPower(x, -k))
print(fastPower(x, -15))
print(fastPower(1.3, -15))
u: u8 = 15
print(fastPower(x, u))
const c := fastPower(1.3, 15)
print(c)
)");
    const std::string power = "51.185893014090794\n";
    const std::string inverse = "0.019536632871184123\n";
    CHECK_EQUAL(run.output,
                power + power + power + "51.18589301409078\n" + inverse + inverse + inverse + power + power);
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// An f32 is multiplied as f32s; a written power takes the decimal type it meets.
TEST(fastPowerOfAnF32IsAnF32) {
    const ProgramRun run = buildAndRun("fastPowerF32", R"(h: f32 = 1.3
k := 15
print(fastPower(h, k))
print(fastPower(h, 15))
print(fastPower(h, -k))
small: f32 = fastPower(1.3, 15)
print(small)
)");
    CHECK_EQUAL(run.output, "51.185856\n51.185856\n0.019536648\n51.185856\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// Rule (the user's, docs/design/maths.md): `fastPower` gives the type `^` gives, so a whole number stays whole and
// exact, and a negative power written in the code makes a decimal.
TEST(fastPowerOfAWholeNumberIsThePowerItself) {
    const ProgramRun run = buildAndRun("fastPowerWhole", R"(n := 3
print(fastPower(n, 3))
print(fastPower(3, 39))
small: u8 = 3
print(fastPower(small, 5))
print(fastPower(n, 39))
print(fastPower(n - 1, -2))
print(fastPower(10, -1))
quartic(x) := fastPower(x, 4)
print(quartic(2))
print(quartic(2.0))
)");
    CHECK_EQUAL(run.output, "27\n4052555153018976267\n243\n4052555153018976267\n0.25\n0.1\n16\n16.0\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// A whole number's power stops the program where `^` does.
TEST(fastPowerOfAWholeNumberStopsWhereThePowerDoes) {
    const ProgramRun power = buildAndRun("wholePowerStops", R"(small: u8 = 3
print((small^6))
)");
    const ProgramRun fast = buildAndRun("fastPowerStops", R"(small: u8 = 3
print(fastPower(small, 6))
)");
    const ProgramRun negative = buildAndRun("fastPowerNegative", R"(n := 3
k := -2
print(fastPower(n, k))
)");
    CHECK_EQUAL(fast.exitCode, runtimeErrorExitCode);
    CHECK_EQUAL(negative.exitCode, runtimeErrorExitCode);
    CHECK_EQUAL(fast.errors.substr(0, fast.errors.find('\n')), power.errors.substr(0, power.errors.find('\n')));
    CHECK(fast.errors.find("2:7") != std::string::npos);
    CHECK(negative.errors.find("3:7") != std::string::npos);
}

// x^0 is 1 for nan too, as `^`; an odd power keeps the sign, -0.0's too, however large; the smallest i64 has a
// magnitude. A negative power past the largest f64 is 0.0 (the user's choice), where `^` gives 1e-310.
TEST(fastPowerOfSpecialValues) {
    const ProgramRun run = buildAndRun("fastPowerSpecial", R"(q := nan
k := 0
print(fastPower(q, k))
print(fastPower(q, 2))
print(fastPower(q, 0))
z := -0.0
print(fastPower(z, 3))
print(fastPower(z, -3))
m := -1.0
odd := 9007199254740993
print(fastPower(m, odd))
top: u64 = 18446744073709551615
print(fastPower(m, top))
print(fastPower(m, 18446744073709551615))
least := -9223372036854775807 - 1
two := 2.0
print(fastPower(two, least))
ten := 10.0
print(fastPower(ten, -310))
print(ten^-310)
)");
    CHECK_EQUAL(run.output, "1.0\nnan\n1.0\n-0.0\n-inf\n-1.0\n-1.0\n-1.0\n0.0\n0.0\n1e-310\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// `π` and `pi` are one built-in number (the user's choice, docs/design/names.md), taking the decimal type it meets as a
// written one does; a longer name may still hold the letter.
TEST(piIsBuiltInUnderBothNames) {
    const ProgramRun run = buildAndRun("pi", R"(print(π)
print(pi)
h: f32 = π
print(h)
r := 2.0
print(π * r²)
const τ := 2 * pi
print(τ)
single: f32 = 1
print(single * pi)
π₀ := 3
print(π₀)
area(r) := π * r^2
print(area(1))
)");
    const std::string inF64 = "3.141592653589793\n";
    const std::string inF32 = "3.1415927\n";
    const std::string sums = "12.566370614359172\n6.283185307179586\n";
    CHECK_EQUAL(run.output, inF64 + inF64 + inF32 + sums + inF32 + "3\n" + inF64);
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

namespace {

// A dual number, `value + slope ε`, carrying a derivative through the maths built-ins by methods of its own.
const std::string duals = R"(Dual := struct
    value: f64
    slope: f64
    sqrt(self) -> Dual := Dual(sqrt(self.value), self.slope / (2 * sqrt(self.value)))
    sin(self) := Dual(sin(self.value), cos(self.value) * self.slope)
    floor(self) := floor(self.value)

)";

} // namespace

// A one-input maths built-in given a struct calls its method of that name, `√( )` too (the user's rule).
TEST(aMathsBuiltInCallsAStructsMethod) {
    const ProgramRun run = buildAndRun("ownMathsMethod", duals + R"(d := Dual(4, 1)
print(sqrt(d), √(d))
print(sin(Dual(0, 2)))
print(floor(Dual(2.5, 0)))
)");
    CHECK_EQUAL(
        run.output,
        "Dual(value = 2.0, slope = 0.25) Dual(value = 2.0, slope = 0.25)\n" "Dual(value = 0.0, slope = 2.0)\n2\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// Generic code takes it by an interface asking for the method, a blank's condition or a parameter's.
TEST(aMathsBuiltInCallsTheMethodAnInterfaceAsksFor) {
    const ProgramRun run = buildAndRun("ownMathsInterface", duals + R"(HasSqrt := interface
    sqrt(self) -> ThisType

root[T: HasSqrt](x: T) := √(x)
rootOf(x: HasSqrt) := sqrt(x)

print(root(Dual(9, 3)), rootOf(Dual(16, 8)))
)");
    CHECK_EQUAL(run.output, "Dual(value = 3.0, slope = 0.5) Dual(value = 4.0, slope = 1.0)\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}
