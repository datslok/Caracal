#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"
#include "program_text.h"

// Methods (docs/design/structs.md) and `mut` parameters (docs/design/parameters.md), `methodOrMut` in every name.

namespace {

const std::string ball = R"(Vec2 := struct
    x: f64
    y: f64

    lengthSquared(self) := self.x^2 + self.y^2
    plus(self, other: Vec2) := Vec2(self.x + other.x, self.y + other.y)
    moveBy(self: mut, d: Vec2) :=
        self.x += d.x
        self.y += d.y

Ball := struct
    position: Vec2
    bounce(self: mut) := self.bounces += 1
    velocity: Vec2
    bounces: i64 = 0

    step(self: mut, dt: f64 = 0.5) -> i64 :=
        self.position.moveBy(Vec2(self.velocity.x * dt, self.velocity.y * dt))
        self.bounce()
        return self.bounces

)";

} // namespace

TEST(methodOrMutAMethodReadsItsStruct) {
    const ProgramRun run = buildAndRun("methodReads", ball + R"(v := Vec2(3, 4)
print(v.lengthSquared(), Vec2(1, 2).lengthSquared(), v.plus(Vec2(1, 1)).plus(v))
print(v.plus(other = v).x, Ball(v, v).position.lengthSquared())
print(twice(v))

twice(v) := v.lengthSquared() * 2
)");
    CHECK_EQUAL(run.output, "25.0 5.0 Vec2(x = 7.0, y = 9.0)\n6.0 25.0\n50.0\n");
}

// A part deep inside is changed where it lies; a copy taken before keeps its own.
TEST(methodOrMutAMethodChangesItsStruct) {
    const ProgramRun run = buildAndRun("methodChanges", ball + R"(b := Ball(Vec2(0, 0), Vec2(2, 4))
before := b
print(b.step(), b.step(dt = 1))
b.velocity.moveBy(Vec2(1, 1))
print(b)
print(before)
)");
    CHECK_EQUAL(run.output, R"(1 2
Ball(position = Vec2(x = 3.0, y = 6.0), velocity = Vec2(x = 3.0, y = 5.0), bounces = 2)
Ball(position = Vec2(x = 0.0, y = 0.0), velocity = Vec2(x = 2.0, y = 4.0), bounces = 0)
)");
}

// The user's rule: a small value the call also reads is copied first.
TEST(methodOrMutASmallValueReadByTheCallIsCopiedFirst) {
    const ProgramRun run = buildAndRun("methodOverlap", ball + R"(v := Vec2(1, 2)
v.moveBy(v)
print(v)
b := Ball(v, Vec2(10, 20))
setBoth(b, b.velocity, b.velocity.x)
print(b)

setBoth(b: mut Ball, to: Vec2, x: f64) :=
    b.velocity = Vec2(0, 0)
    b.position = to
    b.velocity.y = x
)");
    CHECK_EQUAL(run.output, R"(Vec2(x = 2.0, y = 4.0)
Ball(position = Vec2(x = 10.0, y = 20.0), velocity = Vec2(x = 0.0, y = 10.0), bounces = 0)
)");
}

TEST(methodOrMutAFunctionChangesWhatItIsGiven) {
    const ProgramRun run = buildAndRun("mutChanges", R"(a := 1
b := 2
swap(a, b)
print(a, b)
pair := (low := 1.5, high := 2.5)
swap(pair.low, pair[1])
print(pair)
small: u8 = 250
grow(small)
grow(amount = 2, x = small)
print(small)
flag := true
flip(flag)
print(flag)
half: f32 = 0.5
grow(half)
print(half)
span := 0 .. 3
widen(span)
for i in span do print(i)
through(a)
print(a)

swap(a: mut, b: mut) := a, b = b, a
grow(x: mut, amount = 1) := x += amount -> u8
flip(b: mut bool) := b = not b
widen(r: mut Interval[i64]) := r = 5 .. 6
through(n: mut i64) :=
    for _ in 1 .. 3 do addOne(n)
addOne(n: mut i64) := n += 1
)",
                                       {});
    CHECK_EQUAL(run.output, "2 1\n(low := 2.5, high := 1.5)\n253\nfalse\n1.5\n5\n6\n5\n");
}

// Left to right, as Python: a value is the one the variable had when its place in the line was reached.
TEST(methodOrMutAValueReadBeforeACallChangesItStaysTheOldOne) {
    const ProgramRun run = buildAndRun("mutOrder", R"(x := 1
print(x, bump(x), x)
print(x + bump(x), bump(x) + x)
print((x, bump(x)), x == bump(x))
x += bump(x)
print(x)
x = x * 10 + bump(x)
print(x)
a, b := x, bump(x)
print(a, b)
yes := true
print(x, yes and bump(x) > 0, x)
no := false
print(x, no and bump(x) > 0, x)
c := Counter(1)
print(c.count, c.next(), c.count)
print(c.plus(c.next()), c.count)

bump(x: mut i64) -> i64 :=
    x += 1
    return x

Counter := struct
    count: i64
    plus(self, n: i64) := self.count * 100 + n
    next(self: mut) -> i64 :=
        self.count += 1
        return self.count
)");
    // x: 1, 2, 2 | 2 + 3, 4 + 4 | (4, 5), 5 == 6 | 6 + 7 = 13 | 130 + 14 = 144 | 144, 145 | 145, then 146 | 146 twice.
    CHECK_EQUAL(run.output, "1 2 2\n5 8\n(4, 5) false\n13\n144\n144 145\n145 true 146\n146 false 146\n1 2 2\n203 3\n");
}

// A left-out default is filled in by a small function of its own, which must hand the variable on, not a copy.
TEST(methodOrMutADefaultMayUseTheStruct) {
    const ProgramRun run = buildAndRun("methodDefaults", R"(Circle := struct
    radius: f64
    grow(self: mut, amount = self.radius) := self.radius += amount

c := Circle(2)
c.grow()
c.grow(1.0)
print(c)
)");
    CHECK_EQUAL(run.output, "Circle(radius = 5.0)\n");
}

// Two structs may have methods of one name, so the call stack says whose.
TEST(methodOrMutACallStackNamesTheStruct) {
    const ProgramRun run = buildAndRun("methodStack", R"(Box := struct
    side: i64
    split(self, n: i64) := self.side // n

print(Box(4).split(0))
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK(run.errors.find("Box.split") != std::string::npos);
    CHECK(run.errors.find("program.car:5:14") != std::string::npos);
}

// A method that changes a part takes its address; the part itself is never read.
TEST(methodOrMutAChangedPartIsNotCopied) {
    const auto front = runFrontEnd(ball + R"(b := Ball(Vec2(0, 0), Vec2(3, 4))
b.position.moveBy(Vec2(1, 1))
)");
    CHECK(front->collector.empty());
    const Lines lines = programText(front->program, front->names, "script");
    CHECK(lines[lines.size() - 2].ends_with("addressOf Vec2 L0[0]"));
    for (const std::string& line : lines) {
        CHECK(line.find("readPlace") == std::string::npos);
    }
}
