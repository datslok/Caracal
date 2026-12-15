#include "test.h"

#include "build_helpers.h"

// A whole number becomes a decimal wherever a decimal is expected (the user's rule, docs/design/numbers.md),
// `wholeToDecimal` in every name.

TEST(wholeToDecimalInCallsAndFields) {
    const ProgramRun run = buildAndRun("wholeToDecimalCalls", R"(Vec2 := struct
    x: f64
    y: f64 = 1
    scaled(self, k: f64) := Vec2(self.x * k, self.y * k)

half(x: f64) := x / 2
sum(a: f32, b: f64, c: i64) := ((a -> f64) + b) * c
n := 3
small: u8 = 200
print(half(n), half(small), half(x = n))
print(sum(small, n, n))
print(Vec2(n, small), Vec2(n), Vec2(n, 2))
print(Vec2(1, 2).scaled(n))
print(n)
)");
    CHECK_EQUAL(run.output, R"(1.5 100.0 1.5
609.0
Vec2(x = 3.0, y = 200.0) Vec2(x = 3.0, y = 1.0) Vec2(x = 3.0, y = 2.0)
Vec2(x = 3.0, y = 6.0)
3
)");
}

TEST(wholeToDecimalInVariablesAndReturns) {
    const ProgramRun run = buildAndRun("wholeToDecimalVariables", R"(Vec2 := struct
    x: f64
    y: f64

asDecimal(n: i64) -> f64 :=
    if n < 0 then return -n
    return n

between(n: i64, x: f64 = n, y: f64 = x + n) := y / 4
const k: i64 = 7
const c: f64 = k
n := 3
y: f64 = n
print(y)
y = n + 1
print(y)
single: f32 = n
print(single)
v := Vec2(0, 0)
v.x = n
print(v)
y, single = n, n + 2
print(y, single)
y, single = (n, 9)
print(y, single)
print(asDecimal(n), asDecimal(-5), between(n), c)
)");
    CHECK_EQUAL(run.output, R"(3.0
4.0
3.0
Vec2(x = 3.0, y = 0.0)
3.0 5.0
3.0 9.0
3.0 5.0 1.5 7.0
)");
}

// Part by part, whether the tuple is written there or kept in a variable; the parts stay in their places.
TEST(wholeToDecimalInTuples) {
    const ProgramRun run = buildAndRun("wholeToDecimalTuples", R"(difference(p: (f64, f64)) := p[0] - p[1]
n := 3
m := 5
written: (f64, f64) = (n, 2)
typed: (f64, f64) = (n, m)
kept := (n, m)
named: (low: f64, high: f64) = kept
deep: ((f64, i64), f64) = ((n, m), n)
print(written, typed, named, deep)
print(difference(kept), difference((m, 0.5)), kept)
)");
    CHECK_EQUAL(run.output, R"((3.0, 2.0) (3.0, 5.0) (low := 3.0, high := 5.0) ((3.0, 5), 3.0)
-2.0 4.5 (3, 5)
)");
}

// The nearest decimal, as `->` gives: 2^53 + 1 has no f64, 2^24 + 1 no f32.
TEST(wholeToDecimalRoundsAsTheArrowDoes) {
    const ProgramRun run = buildAndRun("wholeToDecimalRounds", R"(same(x: f64, y: f64) := x == y
big := 9007199254740993
single: f32 = 16777217 + big - big
print(same(big, big -> f64), same(big, 9007199254740992.0), single)
)");
    CHECK_EQUAL(run.output, "true true 16777216.0\n");
}

// A method asked to take an i64 may take an f64, as its calls convert.
TEST(wholeToDecimalInAnInterfacesMethod) {
    const ProgramRun run = buildAndRun("wholeToDecimalInterface", R"(Scales := interface
    scaled(self, k: i64) -> f64

Length := struct
    implements Scales
    metres: f64
    scaled(self, k: f64) := self.metres * k

twice(thing: Scales) := thing.scaled(wholeTwo())
wholeTwo() -> i64 := 2
print(twice(Length(1.5)))
)");
    CHECK_EQUAL(run.output, "3.0\n");
}
