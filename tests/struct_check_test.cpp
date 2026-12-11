#include "test.h"

#include "build_helpers.h"

// A struct's `check` lines (docs/design/checks.md): each is run after every build of the struct, and a false one stops
// the program as a run-time error, at the check, its call stack showing where the struct was built.

namespace {

const std::string ranges = R"(Bounds := struct
    low: f64
    high: f64 = 10.0
    check low <= high

)";

} // namespace

// A struct whose checks hold is built by position, by name and with defaults as any other.
TEST(aCheckThatHoldsChangesNothing) {
    const ProgramRun run = buildAndRun("checkHolds", ranges + R"(r := Bounds(1, 2)
print(r, Bounds(3), Bounds(low = -1, high = -1))
)");
    CHECK_EQUAL(run.output,
                "Bounds(low = 1.0, high = 2.0) Bounds(low = 3.0, high = 10.0) Bounds(low = -1.0, high = -1.0)\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// A false check stops the program at it; the stack names the struct's check and the line that built it.
TEST(aFalseCheckStopsTheProgram) {
    const ProgramRun run = buildAndRun("checkFails", ranges + R"(print(Bounds(1, 2))
print(Bounds(5, 1))
print(3)
)");
    CHECK_EQUAL(run.output, "Bounds(low = 1.0, high = 2.0)\n");
    CHECK_EQUAL(run.errors, R"(error at run time: check failed: low <= high
 --> program.car:4:11 in Bounds.check
called from program.car:7:7
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
}

// A left-out default is checked as a given field is.
TEST(aDefaultIsCheckedToo) {
    const ProgramRun run = buildAndRun("checkDefault", ranges + R"(print(Bounds(20))
)");
    CHECK_EQUAL(run.output, "");
    CHECK(run.errors.starts_with(
        "error at run time: check failed: low <= high\n --> program.car:4:11 in Bounds.check\n"));
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
}

// Checks run in the order written; the first false one is the one told. One may call a function and read a const.
TEST(checksRunInOrder) {
    const std::string source = R"(const limit := 10

isWhole(x: f64) := x == floor(x)

Grid := struct
    width: f64
    height: f64
    check width > 0 and height > 0
    check isWhole(width)
    check width * height <= limit

)";
    const ProgramRun fine = buildAndRun("checkOrderFine", source + "print(Grid(2, 5))\n");
    CHECK_EQUAL(fine.output, "Grid(width = 2.0, height = 5.0)\n");
    const ProgramRun second = buildAndRun("checkOrderSecond", source + "print(Grid(2.5, 100))\n");
    CHECK(second.errors.starts_with(
        "error at run time: check failed: isWhole(width)\n --> program.car:9:11 in " "Grid.check\n"));
    const ProgramRun third = buildAndRun("checkOrderThird", source + "print(Grid(3, 4))\n");
    CHECK(third.errors.starts_with("error at run time: check failed: width * height <= limit\n"));
    CHECK_EQUAL(third.exitCode, runtimeErrorExitCode);
}

// A struct built inside a function, and one built as another's field, are checked where built.
TEST(aCheckRunsWhereverTheStructIsBuilt) {
    const ProgramRun run = buildAndRun("checkInside", R"(Circle := struct
    radius: f64
    check radius >= 0

Ball := struct
    shape: Circle
    mass: f64 = 1.0

grown(c: Circle, amount: f64) := Circle(c.radius + amount)

b := Ball(Circle(2))
print(grown(b.shape, -1))
print(grown(b.shape, -3))
)");
    CHECK_EQUAL(run.output, "Circle(radius = 1.0)\n");
    CHECK_EQUAL(run.errors, R"(error at run time: check failed: radius >= 0
 --> program.car:3:11 in Circle.check
called from program.car:9:34 in grown
called from program.car:13:7
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
}
