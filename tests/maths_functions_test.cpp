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
