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

// A line changing a field checks the struct after it, `+=` too; the stack points at that line.
TEST(aLineChangingAFieldIsChecked) {
    const ProgramRun run = buildAndRun("checkFieldWrite", ranges + R"(b := Bounds(1, 2)
b.high = 5
b.high -= 1
print(b)
b.low += 7
print(3)
)");
    CHECK_EQUAL(run.output, "Bounds(low = 1.0, high = 4.0)\n");
    CHECK_EQUAL(run.errors, R"(error at run time: check failed: low <= high
 --> program.car:4:11 in Bounds.check
called from program.car:10:1
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
}

// A change deep inside checks each struct holding it, the innermost first; a whole field given, the one holding it.
TEST(eachStructHoldingAChangeIsChecked) {
    const std::string scenes = R"(Circle := struct
    radius: f64
    check radius >= 0

Scene := struct
    small: Circle
    large: Circle
    check small.radius <= large.radius

s := Scene(Circle(1), Circle(2))
s.small.radius = 1.5
print(s.small.radius)
)";
    const ProgramRun outer = buildAndRun("checkOuter", scenes + "s.large.radius = 1\n");
    CHECK_EQUAL(outer.output, "1.5\n");
    CHECK_EQUAL(outer.errors, R"(error at run time: check failed: small.radius <= large.radius
 --> program.car:8:11 in Scene.check
called from program.car:13:1
)");
    const ProgramRun inner = buildAndRun("checkInner", scenes + "s.large.radius = -1\n");
    CHECK(inner.errors.starts_with(R"(error at run time: check failed: radius >= 0
 --> program.car:3:11 in Circle.check
)"));
    const ProgramRun whole = buildAndRun("checkWholeField", scenes + "s.large = Circle(0.5)\n");
    CHECK(whole.errors.starts_with("error at run time: check failed: small.radius <= large.radius\n"));
    CHECK_EQUAL(whole.exitCode, runtimeErrorExitCode);
}

// A `mut` method or function may break a check on the way, as long as it holds when it returns (the user's rule);
// one that leaves it broken stops at the call, not inside.
TEST(aMutCallIsCheckedWhenItReturns) {
    const std::string source = R"(Bounds := struct
    low: f64
    high: f64
    check low <= high
    shift(mut self, amount: f64) :=
        self.high += amount
        self.low += amount
    squeeze(mut self) := self.low = self.high + 1

moved(mut r: Bounds, amount: f64) :=
    r.high += amount
    r.low += amount

breaks(mut r: Bounds) := r.low = 100

b := Bounds(0, 1)
b.shift(-5)
moved(b, -5)
print(b)
)";
    const ProgramRun fine = buildAndRun("checkMutFine", source);
    CHECK_EQUAL(fine.output, "Bounds(low = -10.0, high = -9.0)\n");
    CHECK_EQUAL(fine.exitCode, 0);
    const ProgramRun method = buildAndRun("checkMutMethod", source + "b.squeeze()\n");
    const std::string stopsAtTheCall = R"(error at run time: check failed: low <= high
 --> program.car:4:11 in Bounds.check
called from program.car:20:)";
    CHECK(method.errors.starts_with(stopsAtTheCall));
    CHECK(!method.errors.contains("squeeze"));
    const ProgramRun function = buildAndRun("checkMutFunction", source + "breaks(b)\n");
    CHECK_EQUAL(function.errors, R"(error at run time: check failed: low <= high
 --> program.car:4:11 in Bounds.check
called from program.car:20:1
)");
    CHECK_EQUAL(function.exitCode, runtimeErrorExitCode);
}

// A struct with checks inside the one a `mut` call is given is checked too when the call returns, however the function
// reaches it.
TEST(aStructInsideWhatAMutCallChangesIsChecked) {
    const std::string source = R"(Ball := struct
    radius: i64
    check radius >= 0
Pair := struct
    a: Ball
    b: Ball
    setB(mut self, r: i64) := self.b.radius = r
World := struct
    pair: Pair
    many: List[Pair]
put(mut b: Ball, r: i64) := b.radius = r
number(mut n: i64, r: i64) := n = r
direct(mut s: Pair) := s.b.radius = -1
untyped(mut s) := s.b.radius = -1
usual(mut s: Pair, r: i64 = -1) := s.b.radius = r
deep(mut w: World) := w.pair.setB(-1)
given(mut w: World) := put(w.pair.b, -1)
oneNumber(mut w: World) := number(w.pair.b.radius, -1)
named(mut s: Pair) :=
    b := mut s.b
    b.radius = -1
several(mut s: Pair) :=
    n := 0
    s.b.radius, n = -1, 3
itself(mut s: Pair, n: i64) -> nothing :=
    if n > 0 then
        itself(s, n - 1)
    else
        s.b.radius = -1
one(mut s: Pair, n: i64) -> nothing :=
    if n > 0 then other(s, n - 1)
other(mut s: Pair, n: i64) -> nothing :=
    if n > 0 then
        one(s, n)
    else
        s.b.radius = -1
called(h: (mut Pair) -> nothing, mut s: Pair) := h(s)
part(mut t: (Ball, i64)) := t[0].radius = -1
answers(mut s: Pair) :=
    s.b.radius = -1
    return 3
late(mut s: Pair) :=
    s.b.radius = -1
    s.b.radius = 5
s := Pair(Ball(1), Ball(2))
w := World(Pair(Ball(1), Ball(2)), [Pair(Ball(1), Ball(2)), Pair(Ball(3), Ball(4))])
t := (Ball(1), 2)
)";
    const std::vector<std::string> stopped = {
        "direct(s)",
        "untyped(s)",
        "usual(s)",
        "s.setB(-1)",
        "w.many[1].setB(-1)",
        "w.pair.setB(-1)",
        "deep(w)",
        "given(w)",
        "oneNumber(w)",
        "named(s)",
        "several(s)",
        "itself(s, 2)",
        "one(s, 1)",
        "called(direct, s)",
        "part(t)",
        "print(answers(s))",
        "for p in mut w.many do p.setB(-1)",
    };
    int number = 0;
    for (const std::string& line : stopped) {
        const ProgramRun run = buildAndRun("checkInside" + std::to_string(number++), source + line + "\nprint(s)\n");
        CHECK_EQUAL(line + " " + std::to_string(run.exitCode), line + " " + std::to_string(runtimeErrorExitCode));
        CHECK(run.errors.starts_with(R"(error at run time: check failed: radius >= 0
 --> program.car:3:11 in Ball.check
called from program.car:)"));
        CHECK_EQUAL(run.output, "");
    }
    const ProgramRun fine = buildAndRun("checkInsideFine", source + "late(s)\nw.pair.setB(7)\nprint(s, w.pair)\n");
    CHECK_EQUAL(fine.errors, "");
    CHECK_EQUAL(fine.output,
                R"(Pair(a = Ball(radius = 1), b = Ball(radius = 5)) Pair(a = Ball(radius = 1), b = Ball(radius = 7))
)");
}

// The struct inside is checked before the one around it, as after a change written out.
TEST(theStructInsideAMutCallsIsCheckedFirst) {
    const ProgramRun run = buildAndRun("checkInsideFirst", R"(Ball := struct
    radius: i64
    check radius >= 0
Scene := struct
    ball: Ball
    check ball.radius != -1
Show := struct
    scene: Scene
    check scene.ball.radius > -2
shrink(mut s: Show) := s.scene.ball.radius = -1
s := Show(Scene(Ball(1)))
shrink(s)
)");
    CHECK(run.errors.starts_with("error at run time: check failed: radius >= 0\n"));
    const ProgramRun middle = buildAndRun("checkInsideMiddle", R"(Ball := struct
    radius: i64
Scene := struct
    ball: Ball
    check ball.radius >= 0
Show := struct
    scene: Scene
    check scene.ball.radius != -1
shrink(mut s: Show) := s.scene.ball.radius = -1
s := Show(Scene(Ball(1)))
shrink(s)
)");
    CHECK(middle.errors.starts_with("error at run time: check failed: ball.radius >= 0\n"));
}

// A struct in a function's own variable is checked there; a `mut` call on its field checks the field's struct.
TEST(aVariableInAFunctionIsChecked) {
    const ProgramRun run = buildAndRun("checkInFunction", R"(Circle := struct
    radius: f64
    check radius >= 0

shrink(mut c: Circle) := c.radius -= 5

Ball := struct
    shape: Circle

play() :=
    ball := Ball(Circle(8))
    shrink(ball.shape)
    print(ball.shape.radius)
    shrink(ball.shape)

play()
)");
    CHECK_EQUAL(run.output, "3.0\n");
    CHECK_EQUAL(run.errors, R"(error at run time: check failed: radius >= 0
 --> program.car:3:11 in Circle.check
called from program.car:14:5 in play
called from program.car:16:1
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
}

// A struct with a blank checks each kind built, `Pair[i64]` and `Pair[f64]` alike: a build, and a line changing a
// field.
TEST(aStructWithABlankChecksEachKind) {
    const std::string source = R"(Pair[T: Ordered] := struct
    low: T
    high: T
    check low <= high

print(Pair(1, 2), Pair(0.5, 1.5))
)";
    const ProgramRun fine = buildAndRun("checkKindsFine", source);
    CHECK_EQUAL(fine.output, "Pair(low = 1, high = 2) Pair(low = 0.5, high = 1.5)\n");
    CHECK_EQUAL(fine.exitCode, 0);
    const ProgramRun whole = buildAndRun("checkKindWhole", source + "print(Pair(3, 1))\n");
    CHECK_EQUAL(whole.errors, R"(error at run time: check failed: low <= high
 --> program.car:4:11 in Pair.check
called from program.car:7:7
)");
    CHECK_EQUAL(whole.exitCode, runtimeErrorExitCode);
    const ProgramRun changed = buildAndRun("checkKindChanged", source + "p := Pair(0.5, 1.0)\np.low = 2.0\n");
    CHECK_EQUAL(changed.errors, R"(error at run time: check failed: low <= high
 --> program.car:4:11 in Pair.check
called from program.car:8:1
)");
    CHECK_EQUAL(changed.exitCode, runtimeErrorExitCode);
}
