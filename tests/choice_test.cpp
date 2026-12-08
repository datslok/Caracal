#include "test.h"

#include "build_helpers.h"

// `a if c else b` (docs/design/syntax.md), `choice` in every name.

TEST(choiceGivesTheSideItsConditionPicks) {
    const ProgramRun run = buildAndRun("choicePicks", R"(biggest[T: Ordered](a: T, b: T) := a if a > b else b
size(x) := -x if x < 0 else x
ramp(x: f64) := x^2 if x > 0 else 0
collatz(n: i64) := (n // 2) if n % 2 == 0 else (3 * n + 1)

print(biggest(3, 5), biggest(5, 3), biggest(1, 2.5))
print(size(-4), size(4), size(-2.5))
print(ramp(3), ramp(-3))
print(collatz(6), collatz(7))
won := false
print(10 + (5 if won else 0), (10 + 5) if won else 0)
print(true if won else false, (not won) if won else won)
)");
    CHECK_EQUAL(run.output, "5 5 2.5\n4 4 2.5\n9.0 0.0\n3 22\n10 0\nfalse false\n");
}

// The first true condition wins, as with `elif`.
TEST(choicesInARowReadAsElif) {
    const ProgramRun run = buildAndRun("choiceRow", R"(sign(x) := 1 if x > 0 else 0 if x == 0 else -1
grade(x: i64) := (
    1 if x < 10
    else 2 if x < 20
    else 3 if x < 30
    else 4
)
nested(a: bool, b: bool) := (1 if a else 2) if b else (3 if a else 4)
condition(a: bool, b: bool) := 1 if (a if b else not a) else 2

print(sign(2.5), sign(0), sign(-7))
print(grade(5), grade(15), grade(25), grade(35))
print(nested(true, true), nested(false, true), nested(true, false), nested(false, false))
print(condition(true, true), condition(false, true), condition(true, false), condition(false, false))
)");
    CHECK_EQUAL(run.output, "1 0 -1\n1 2 3 4\n1 2 3 4\n1 2 2 1\n");
}

// The condition first, then only the side it picks: the other would divide by zero.
TEST(choiceWorksOutOnlyTheChosenSide) {
    const ProgramRun run = buildAndRun("choiceOneSide", R"(shown(n: i64) :=
    print(n)
    return n
for n in 0 .. 1:
    print((10 // n) if n != 0 else -1)
print(shown(1) if shown(2) == 2 else shown(3))
print(shown(1) if shown(2) != 2 else shown(3))
print(shown(4) if shown(5) == 0 else shown(6) if shown(7) == 7 and shown(8) == 8 else shown(9))
)");
    CHECK_EQUAL(run.output, "-1\n10\n2\n1\n1\n2\n3\n3\n5\n7\n8\n6\n6\n");
}

// The user's rule: a whole number beside a decimal becomes that decimal's type, whichever side is chosen; a tuple's
// parts alike.
TEST(choiceMakesAWholeNumberADecimalBesideOne) {
    const ProgramRun run = buildAndRun("choiceWhole", R"(n := 3
half: f32 = 0.5
for ready in 0 .. 1:
    print(n if ready == 1 else 0.5, 0.5 if ready == 1 else n)
    print(n if ready == 1 else half, 1 if ready == 1 else 0.5)
    print((n, 1) if ready == 1 else (0.5, 2), (1, 2.5) if ready == 1 else (1.5, 2))
)");
    CHECK_EQUAL(run.output, R"(0.5 3.0
0.5 0.5
(0.5, 2) (1.5, 2.0)
3.0 0.5
3.0 1.0
(3.0, 1) (1.0, 2.5)
)");
}

// Two written numbers take the type they meet, as one does (docs/design/numbers.md).
TEST(choiceOfWrittenNumbersTakesTheTypeItMeets) {
    const ProgramRun run = buildAndRun("choiceWritten", R"(yes := true
small: u8 = 200
single: f32 = 0.1
a: u8 = 255 if yes else 0
b: f32 = 0.1 if yes else 1
c: u64 = 2^63 if yes else 1 if not yes else 2
print(a, b == single, c)
print(small + (55 if yes else 0), single + (0.1 if yes else 1) == single + 0.1, small * (0.5 if yes else 1))
half(x: f32) := x / 2
print(half(0.1 if yes else 3) == single / 2)
pair: (u8, f32) = (1 if yes else 2, 0.1 if yes else 2)
print(pair[0] + small, pair[1] == single)
later(x: u8, first: bool) :=
    if first: return 7 if x > 5 else 8
    return x
print(later(200, true) + small - small, later(3, true), later(200, false) + 55)
alone(x) := 1 if x > 0 else 0.5
mixed(x) :=
    if x > 5: return 1 if x > 7 else 2
    return 0.5
print(alone(1), alone(-1))
print(mixed(8), mixed(6), mixed(0))
kept[T: Ordered](x: T, y: T, first: bool) := x if first else y
print(kept(small, 1 if yes else 2, false) + small)
)");
    CHECK_EQUAL(run.output, R"(255 true 9223372036854775808
255 true 100.0
true
201 true
7 8 255
1.0 0.5
1.0 2.0 0.5
201
)");
}

// A variable named before a choice is read before it, and each side's inside it, whatever a call there changes.
TEST(choiceReadsVariablesWhereTheyStand) {
    const ProgramRun run = buildAndRun("choiceReads", R"(bump(x: mut i64) :=
    x += 1
    return x
x := 1
print(x + (bump(x) if x > 0 else 0) + x)
print(x if bump(x) == 3 else 0)
print(x if x > 100 else bump(x), x)
print(x * 100 + (x if x < 0 else bump(x)))
)");
    CHECK_EQUAL(run.output, "5\n3\n4 4\n405\n");
}
