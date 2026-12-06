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
