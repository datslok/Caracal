#include "test.h"

#include "build_helpers.h"

// Operators on your own types (docs/design/structs.md), `ownOperator` in every name.

namespace {

const std::string vectors = R"(Vec2 := struct
    x: f64
    y: f64

(a: Vec2) + (b: Vec2) := Vec2(a.x + b.x, a.y + b.y)
(a: Vec2) - (b: Vec2) := a + -b
-(v: Vec2) := Vec2(-v.x, -v.y)
(v: Vec2) * (k: f64) := Vec2(v.x * k, v.y * k)
(k: f64) * (v: Vec2) := v * k
(a: Vec2) * (b: Vec2) -> f64 := a.x * b.x + a.y * b.y
(v: Vec2) / (k: f64) :=
    return Vec2(v.x / k, v.y / k)
(v: Vec2) ^ (n: i64) -> f64 := (v * v)^n

)";

} // namespace

// Used above their definitions too, the return types left out: each body is checked when an operator needs it.
TEST(ownOperatorsReadLikeMaths) {
    const std::string squared = "v\U000000B2";
    const std::string first = R"(v := Vec2(1, 2)
w := Vec2(10, 20)
print(v + w, v - w)
print(-v, 2 * v, v * 2.5)
print(v * w, w / 10, v^2, )";
    const ProgramRun maths = buildAndRun("ownOperatorsMaths", first + squared + R"()
print(v + w * 2 - v / 2)
print(midpoint(v, w))
midpoint(a, b) := (a + b) / 2

)" + vectors);
    CHECK_EQUAL(maths.output, R"(Vec2(x = 11.0, y = 22.0) Vec2(x = -9.0, y = -18.0)
Vec2(x = -1.0, y = -2.0) Vec2(x = 2.0, y = 4.0) Vec2(x = 2.5, y = 5.0)
50.0 Vec2(x = 1.0, y = 2.0) 25.0 25.0
Vec2(x = 20.5, y = 41.0)
Vec2(x = 5.5, y = 11.0)
)");
}

// The user's rule: `a += b` is always `a = a + b`, a part of a variable too.
TEST(ownOperatorsGivePlusEqualByThemselves) {
    const ProgramRun run = buildAndRun("ownOperatorsChange", vectors + R"(Ball := struct
    position: Vec2
    velocity: Vec2
    step(self: mut, dt: f64) := self.position += self.velocity * dt

b := Ball(Vec2(0, 0), Vec2(2, 4))
b.step(0.5)
b.velocity *= 3
b.velocity -= Vec2(1, 1)
b.velocity /= 2
print(b)
)");
    CHECK_EQUAL(run.output, "Ball(position = Vec2(x = 1.0, y = 2.0), velocity = Vec2(x = 2.5, y = 5.5))\n");
}

// A written number takes the type of the one version it fits, or its own (an i64 or an f64) when it fits several.
TEST(ownOperatorsArePickedByTheSidesTypes) {
    const ProgramRun run = buildAndRun("ownOperatorsPicked", R"(Money := struct
    cents: i64
Share := struct
    part: f32

(m: Money) * (n: i64) := 1
(m: Money) * (k: f64) := 2
(m: Money) * (s: Share) := 3
(s: Share) * (m: Money) := 4
(s: Share) * (k: f32) := k
(m: Money) // (pair: (i64, f64)) := pair[0]

m := Money(5)
s := Share(0.5)
n := 2
half: f32 = 0.1
print(m * 2, m * 2.0, m * n, m * s, s * m, s * 0.1, s * half, m // (7, 8))
)");
    CHECK_EQUAL(run.output, "1 2 1 3 4 0.1 0.1 7\n");
}

// The user's rule: a typed whole number meets a decimal here as in `n * 0.5`, on either side and in `*=` too; a version
// for its own type still wins, wherever it is written.
TEST(ownOperatorsTakeAWholeNumberAsADecimal) {
    const ProgramRun run = buildAndRun("ownOperatorsWhole", vectors + R"(Money := struct
    cents: i64
(m: Money) * (k: f64) := k / 2
(m: Money) * (n: i64) := n
(m: Money) / (k: f32) := k / 2

n := 3
small: u8 = 5
v := Vec2(1, 2)
print(v * n, n * v, v * small)
print(v / (n + 1))
v *= n
print(v, Money(1) * n, Money(1) * small, Money(1) / n)
for i in 0 .. 1 do
    print(v + i * Vec2(1, 1))
)");
    CHECK_EQUAL(run.output, R"(Vec2(x = 3.0, y = 6.0) Vec2(x = 3.0, y = 6.0) Vec2(x = 5.0, y = 10.0)
Vec2(x = 0.25, y = 0.5)
Vec2(x = 3.0, y = 6.0) 3 2.5 1.5
Vec2(x = 3.0, y = 6.0)
Vec2(x = 4.0, y = 7.0)
)");
}

// Written by hand, `==` is used everywhere two of them are compared, inside other structs and tuples too; `!=` follows.
TEST(ownOperatorsEqualityIsUsedEverywhere) {
    const ProgramRun run = buildAndRun("ownOperatorsEqual", R"(Account := struct
    number: i64
    balance: f64
Bank := struct
    first: Account
    open: bool

(a: Account) == (b: Account) := a.number == b.number

a := Account(1, 10)
b := Account(1, 20)
c := Account(2, 10)
print(a == b, a != b, a == c, a != c, a == b == a, a == b == c)
print(Bank(a, true) == Bank(b, true), Bank(a, true) != Bank(c, true), (1, a) == (1, b))
)");
    CHECK_EQUAL(run.output, "true false false true true false\ntrue true true\n");
}

// 0 is near 1 and 1 near 2, but 0 isn't near 2: a chain goes on from its middle.
TEST(ownOperatorsEqualityChainsFromTheMiddle) {
    const ProgramRun run = buildAndRun("ownOperatorsChain", R"(Near := struct
    x: i64
(a: Near) == (b: Near) := a.x - b.x in -1 .. 1
print(Near(0) == Near(1) == Near(2), Near(0) == Near(2))
)");
    CHECK_EQUAL(run.output, "true false\n");
}

// The call stack shows an operator as its definition writes it.
TEST(ownOperatorsAreNamedInTheCallStack) {
    const ProgramRun run = buildAndRun("ownOperatorsStack", R"(Box := struct
    side: i64
(b: Box) // (n: i64) := b.side // n
-(b: Box) := b // 0
print(-Box(4))
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK(run.errors.find("(b: Box) // (n: i64)") != std::string::npos);
    CHECK(run.errors.find("-(b: Box)") != std::string::npos);
    CHECK(run.errors.find("program.car:4:16") != std::string::npos);
}
