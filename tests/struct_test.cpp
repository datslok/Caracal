#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"
#include "program_text.h"

// Structs of small values (docs/design/structs.md): built as a call, read, changed, copied, printed and compared.

namespace {

const std::string ball = R"(Vec2 := struct
    x: f64
    y: f64

Ball := struct
    position: Vec2
    velocity: Vec2
    bounces: i64 = 0

)";

} // namespace

// As it is written, so what is printed can be pasted back.
TEST(aStructIsBuiltAsACallAndPrintsAsWritten) {
    const ProgramRun run = buildAndRun("structBuilt", ball + R"(v := Vec2(1, 2.5)
print(v)
print(Vec2(y = 4.0, x = 3.0))
print(Ball(v, velocity = Vec2(0, -1)))
print(Ball(v, v, 7), v)
third := 1 / 3
print(Vec2(third, 2), decimals = 2)
)");
    CHECK_EQUAL(run.output, R"(Vec2(x = 1.0, y = 2.5)
Vec2(x = 3.0, y = 4.0)
Ball(position = Vec2(x = 1.0, y = 2.5), velocity = Vec2(x = 0.0, y = -1.0), bounces = 0)
Ball(position = Vec2(x = 1.0, y = 2.5), velocity = Vec2(x = 1.0, y = 2.5), bounces = 7) Vec2(x = 1.0, y = 2.5)
Vec2(x = 0.33, y = 2.00)
)");
    CHECK_EQUAL(run.exitCode, 0);
}

// A copy is its own value: changing one leaves the other.
TEST(aStructsFieldsChangeAndACopyKeepsItsOwn) {
    const ProgramRun run = buildAndRun("structChanges", ball + R"(b := Ball(Vec2(0, 0), Vec2(3, 4))
before := b
b.position.x += b.velocity.x * 0.5
b.velocity = Vec2(1, 1)
b.bounces = 2
print(b.position.x, b.position.y, b.velocity.y, b.bounces)
print(before.position.x, before.velocity.y, before.bounces)
b = before
print(b.velocity.x)
)");
    CHECK_EQUAL(run.output, "1.5 0.0 1.0 2\n0.0 4.0 0\n3.0\n");
}

TEST(aStructIsTakenAndGivenBackByFunctions) {
    const ProgramRun run = buildAndRun("structFunctions", R"(print(added(Vec2(1, 2), Vec2(10, 20)))
print(lengthSquared(Vec2(3, 4)), added(Vec2(1, 2), Vec2(3, 4)).y)
print(sumOf(Vec2(3, 4)))
print(pairOf(Vec2(5, 6))[1].x)
print(total(Big(1, 2, 3, 4, 5, 6, 7, 8, 9, 10)))

added(a: Vec2, b: Vec2) -> Vec2 := Vec2(a.x + b.x, a.y + b.y)
lengthSquared(v: Vec2) := v.x^2 + v.y^2
sumOf(v) := v.x + v.y
pairOf(v) := (1, v)
total(b) := b.a + b.b + b.c + b.d + b.e + b.f + b.g + b.h + b.i + b.j

Vec2 := struct
    x: f64
    y: f64

Big := struct
    a: i64
    b: i64
    c: i64
    d: i64
    e: i64
    f: i64
    g: i64
    h: i64
    i: i64
    j: i64
)");
    CHECK_EQUAL(run.output, "Vec2(x = 11.0, y = 22.0)\n25.0 6.0\n7.0\n5.0\n55\n");
}

// A default is worked out at each build, and may use the fields above it.
TEST(aStructsFieldsMayHaveDefaults) {
    const ProgramRun run = buildAndRun("structDefaults", R"(const gravity := 9.81
Box := struct
    width: f64
    height: f64 = width
    area: f64 = width * height
    pull: f64 = gravity

print(Box(3))
print(Box(3, pull = 1, height = 2))
)");
    CHECK_EQUAL(run.output, R"(Box(width = 3.0, height = 3.0, area = 9.0, pull = 9.81)
Box(width = 3.0, height = 2.0, area = 6.0, pull = 1.0)
)");
}

// Field by field, as numbers compare: 0.0 equals -0.0, and nan not even itself.
TEST(structsCompareFieldByField) {
    const ProgramRun run = buildAndRun("structEqual", ball + R"(Flag := struct
    up: bool
    at: (i64, u8)

v := Vec2(1, 2)
print(v == Vec2(1, 2), v != Vec2(1, 2), v == Vec2(1, 3), v == Vec2(0, 2))
print(Ball(v, v) == Ball(v, v), Ball(v, v, 1) != Ball(v, v, 2))
print(Vec2(0, 1) == Vec2(-0.0, 1), Vec2(nan, 1) == Vec2(nan, 1), v == v == v)
print(Flag(true, (1, 2)) == Flag(true, (1, 2)), Flag(true, (1, 2)) == Flag(true, (1, 3)))
print((1, v) == (1, v))
)");
    CHECK_EQUAL(run.output, "true false false false\ntrue true\ntrue false true\ntrue false\ntrue\n");
}

// Every kind of small value is a field; each keeps its type.
TEST(aStructHoldsEverySmallValue) {
    const ProgramRun run = buildAndRun("structHolds", R"(Mixed := struct
    small: u8
    third: f32
    up: bool
    pair: (low: i64, high: i64)
    span: Interval[i64]

m := Mixed(255, 1 / 3, 1 < 2, (4, 5), 1 .. 3)
print(m.small, m.third, m.up, m.pair)
m.pair.high += 1
print(m.pair.high, 2 in m.span)
for i in m.span do print(i)
if m.up then print(m.pair[0])
)");
    CHECK_EQUAL(run.output, "255 0.33333334 true (low := 4, high := 5)\n6 true\n1\n2\n3\n4\n");
}

// A field deep inside is read and written where it lies, so the cost grows with the field, not with the struct.
TEST(aStructsFieldIsReadAndWrittenInPlace) {
    const auto front = runFrontEnd(ball + R"(b := Ball(Vec2(0, 0), Vec2(3, 4))
b.position.x = b.velocity.y
)");
    CHECK(front->collector.empty());
    const Lines lines = programText(front->program, front->names, "script");
    const Lines last(lines.end() - 3, lines.end());
    CHECK(last[0].ends_with("readPlace f64 L0[0][0]"));
    CHECK(last[1].ends_with("readPlace f64 L0[1][1]"));
    CHECK(last[2].find("writePlace L0[0][0] %") != std::string::npos);
}
