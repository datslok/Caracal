#include "test.h"

#include "build_helpers.h"

// `if c then a else b` (docs/design/syntax.md), `choice` in every name.

TEST(choiceGivesTheSideItsConditionPicks) {
    const ProgramRun run = buildAndRun("choicePicks", R"(biggest[T: Ordered](a: T, b: T) := if a > b then a else b
size(x) := if x < 0 then -x else x
ramp(x: f64) := if x > 0 then x^2 else 0
collatz(n: i64) := if n % 2 == 0 then n // 2 else (3 * n + 1)

print(biggest(3, 5), biggest(5, 3), biggest(1, 2.5))
print(size(-4), size(4), size(-2.5))
print(ramp(3), ramp(-3))
print(collatz(6), collatz(7))
won := false
print(10 + (if won then 5 else 0), if won then 10 + 5 else 0)
print(if won then true else false, if won then (not won) else won)
)");
    CHECK_EQUAL(run.output, "5 5 2.5\n4 4 2.5\n9.0 0.0\n3 22\n10 0\nfalse false\n");
}

// Any operator may stand bare between `then` and `else` (the user's choice).
// Two calls giving nothing: the choice runs one and gives nothing, as a function's body or a line of its own (the
// user's choice, docs/design/syntax.md).
TEST(choiceOfCallsGivingNothingRunsOne) {
    const ProgramRun run = buildAndRun("choiceNothing", R"(greet(loud: bool) :=
    if loud then print(1)
    else print(0)
greet(true)
greet(false)
won := true
if won then print(2) else print(3)
if not won then print(4) else greet(won)
)");
    CHECK_EQUAL(run.output, "1\n0\n2\n1\n");
    CHECK_EQUAL(run.errors, "");
}

TEST(choiceTakesAnyOperatorAfterThen) {
    const ProgramRun run = buildAndRun("choiceBareFirst", R"(x := 7
for yes in 0 .. 1 do
    print(if yes == 1 then x * 2 + 1 else 0, if yes == 1 then x % 4 else if x > 5 then x - 1 else 0)
    print(if yes == 1 then x > 9 or x == 7 else false, if yes == 1 then not (x > 9) else false)
    print(if yes == 1 then x -> f64 else 0.5, 3 in (if yes == 1 then 1 .. 5 else (6 .. 9)))
)");
    CHECK_EQUAL(run.output, "0 6\nfalse false\n0.5 false\n15 3\ntrue true\n7.0 true\n");
}

// The first true condition wins, as with `elif`.
TEST(choicesInARowReadAsElif) {
    const ProgramRun run = buildAndRun("choiceRow", R"(sign(x) := if x > 0 then 1 else if x == 0 then 0 else -1
grade(x: i64) := (
    if x < 10 then 1
    else if x < 20 then 2
    else if x < 30 then 3
    else 4
)
nested(a: bool, b: bool) := if b then (if a then 1 else 2) else (if a then 3 else 4)
condition(a: bool, b: bool) := if (if b then a else not a) then 1 else 2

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
for n in 0 .. 1 do
    print(if n != 0 then (10 // n) else -1)
print(if shown(2) == 2 then shown(1) else shown(3))
print(if shown(2) != 2 then shown(1) else shown(3))
print(if shown(5) == 0 then shown(4) else if shown(7) == 7 and shown(8) == 8 then shown(6) else shown(9))
)");
    CHECK_EQUAL(run.output, "-1\n10\n2\n1\n1\n2\n3\n3\n5\n7\n8\n6\n6\n");
}

// The user's rule: a whole number beside a decimal becomes that decimal's type, whichever side is chosen; a tuple's
// parts alike.
TEST(choiceMakesAWholeNumberADecimalBesideOne) {
    const ProgramRun run = buildAndRun("choiceWhole", R"(n := 3
half: f32 = 0.5
for ready in 0 .. 1 do
    print(if ready == 1 then n else 0.5, if ready == 1 then 0.5 else n)
    print(if ready == 1 then n else half, if ready == 1 then 1 else 0.5)
    print(if ready == 1 then (n, 1) else (0.5, 2), if ready == 1 then (1, 2.5) else (1.5, 2))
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
a: u8 = if yes then 255 else 0
b: f32 = if yes then 0.1 else 1
c: u64 = if yes then 2^63 else if not yes then 1 else 2
print(a, b == single, c)
print(small + (if yes then 55 else 0), single + (if yes then 0.1 else 1) == single + 0.1, small * (if yes then 0.5 else 1))
half(x: f32) := x / 2
print(half(if yes then 0.1 else 3) == single / 2)
pair: (u8, f32) = (if yes then 1 else 2, if yes then 0.1 else 2)
print(pair[0] + small, pair[1] == single)
later(x: u8, first: bool) :=
    if first then return if x > 5 then 7 else 8
    return x
print(later(200, true) + small - small, later(3, true), later(200, false) + 55)
alone(x) := if x > 0 then 1 else 0.5
mixed(x) :=
    if x > 5 then return if x > 7 then 1 else 2
    return 0.5
print(alone(1), alone(-1))
print(mixed(8), mixed(6), mixed(0))
kept[T: Ordered](x: T, y: T, first: bool) := if first then x else y
print(kept(small, if yes then 1 else 2, false) + small)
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
    const ProgramRun run = buildAndRun("choiceReads", R"(bump(mut x: i64) :=
    x += 1
    return x
x := 1
print(x + (if x > 0 then bump(x) else 0) + x)
print(if bump(x) == 3 then x else 0)
print(if x > 100 then x else bump(x), x)
print(x * 100 + (if x < 0 then x else bump(x)))
)");
    CHECK_EQUAL(run.output, "5\n3\n4 4\n405\n");
}

// Written numbers picked by an `if` meet an f32 as one written number does, on either side and in a chain; one that an
// f32 can't hold is compared by its true value, and a u64's largest is a number like any other.
TEST(writtenChoicesMeetWhatTheyAreComparedWith) {
    const ProgramRun run = buildAndRun("writtenChoicesMeet", R"(x: f32 = 0.1
yes := x > 0
print(x == (if yes then 0.1 else 0.2), (if yes then 0.1 else 0.2) == x, x != (if yes then 0.1 else 0.2))
print(x < (if yes then 0.1 else 0.2), x <= (if yes then 0.1 else 0.2), x == (if yes then 0.2 else 0.1))
print(x == (if yes then 0.1 else 0.2) == x)
whole: f32 = 16777216
print(whole == (if yes then 16777217 else 0.5), whole == (if yes then 16777216 else 0.5))
print(whole < (if yes then 1e39 else 0.5))
big: u64 = 18446744073709551615
print(big == (if yes then 18446744073709551615 else 0))
small: u8 = 5
print(small == (if yes then 300 else 5), small < (if yes then 300 else 5), small == (if yes then 5.0 else 0.5))
)");
    const std::string first = "true true false\nfalse true false\ntrue\nfalse true\ntrue\ntrue\n";
    CHECK_EQUAL(run.output, first + "false true true\n");
    CHECK_EQUAL(run.exitCode, 0);
}
