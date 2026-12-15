#include "test.h"

#include "build_helpers.h"

// `<` on your own types, and the built-in `Ordered` (docs/design/comparisons.md), `ownOrder` in every name.

// The user's rule: `a > b` is `b < a`, `a <= b` is "`a < b` or `a == b`", and `a >= b` is `b <= a`; with nan inside,
// all are false, as for plain numbers.
TEST(ownOrderGivesAllFourFromLess) {
    const ProgramRun run = buildAndRun("ownOrderFour", R"(Mass := struct
    kg: f64
(a: Mass) < (b: Mass) := a.kg < b.kg

compare(a: Mass, b: Mass) := print(a < b, a <= b, a > b, a >= b)
compare(Mass(1), Mass(2))
compare(Mass(2), Mass(2))
compare(Mass(3), Mass(2))
compare(Mass(nan), Mass(2))
compare(Mass(2), Mass(nan))
)");
    CHECK_EQUAL(run.output, R"(true true false false
false true false true
false false true true
false false false false
false false false false
)");
}

// A `<=` by hand is used for `<=` and `>=`, and an `==` by hand inside the one made from `<`; neither warns.
TEST(ownOrderUsesWhatIsWrittenByHand) {
    const ProgramRun run = buildAndRun("ownOrderByHand", R"(Player := struct
    name: i64
    score: i64
(a: Player) < (b: Player) := a.score < b.score
(a: Player) <= (b: Player) := a.score <= b.score

Card := struct
    suit: i64
    rank: i64
(a: Card) < (b: Card) :=
    return a.rank < b.rank
(a: Card) == (b: Card) := a.rank == b.rank

print(Player(1, 10) <= Player(2, 10), Player(1, 10) >= Player(2, 10), Player(1, 11) <= Player(2, 10))
print(Player(1, 11) >= Player(2, 10), Player(1, 10) > Player(2, 10))
print(Card(1, 5) <= Card(2, 5), Card(1, 5) >= Card(2, 5), Card(1, 6) <= Card(2, 5))
)");
    CHECK_EQUAL(run.output, "true true false\ntrue false\ntrue true false\n");
}

// Each side is worked out once, the left first, whichever way the sign points; a chain goes on from its middle.
TEST(ownOrderWorksOutEachSideOnce) {
    const ProgramRun run = buildAndRun("ownOrderOnce", R"(Mass := struct
    kg: i64
(a: Mass) < (b: Mass) := a.kg < b.kg
made(kg: i64) :=
    print(kg)
    return Mass(kg)

print(made(1) > made(2))
print(made(3) <= made(3))
print(made(4) >= made(5))
print(made(6) < made(7) <= made(7))
print(made(9) > made(8) >= made(10))
print(Mass(1) < Mass(9) < Mass(5))
)");
    CHECK_EQUAL(run.output, "1\n2\nfalse\n3\n3\ntrue\n4\n5\nfalse\n6\n7\n7\ntrue\n9\n8\n10\nfalse\nfalse\n");
}

// `Ordered` needs no import: numbers fit it, and structs with a `<`; all four work on a `T`.
TEST(ownOrderFitsTheBuiltInOrdered) {
    const ProgramRun run = buildAndRun("ownOrderOrdered", R"(Mass := struct
    implements Ordered
    kg: f64
(a: Mass) < (b: Mass) := a.kg < b.kg

biggest[T: Ordered](a: T, b: T) :=
    if a > b then return a
    return b
compare[T: Ordered](a: T, b: T) := (a < b, a <= b, a > b, a >= b, a < b < a)
largest(a, b, c) := biggest(biggest(a, b), c)
itself(x: Ordered) := x <= x

small: u8 = 7
print(biggest(2, 3), biggest(2.5, 1), biggest(small, 9), biggest(Mass(1), Mass(4)), largest(1, 5, 2))
print(compare(1, 1), compare(Mass(1), Mass(2)))
print(itself(1), itself(nan), itself(Mass(2)))
)");
    CHECK_EQUAL(run.output, R"(3 2.5 9 Mass(kg = 4.0) 5
(false, true, false, true, false) (true, true, false, false, false)
true false true
)");
}

// An interface of one's own asks for `<` or `<=`, which a `<` alone gives; with `writtenWhole`, `x > 0` works.
TEST(ownOrderIsAskedForInAnInterface) {
    const ProgramRun run = buildAndRun("ownOrderAsked", R"(AtMost := interface
    (a: ThisType) <= (b: ThisType) -> bool
Signed := interface
    (a: ThisType) < (b: ThisType) -> bool
    -(a: ThisType) -> ThisType
    writtenWhole -> ThisType
Mass := struct
    kg: f64
(a: Mass) < (b: Mass) := a.kg < b.kg

inOrder[T: AtMost](a: T, b: T, c: T) := a <= b <= c
size(x: Signed) :=
    if x >= 0 then return x
    return -x
between(x: Signed) := 0 < x < 10

print(inOrder(1, 1, 2), inOrder(2.0, 1, 3), inOrder(Mass(1), Mass(1), Mass(2)))
print(size(-3), size(2.5), between(5), between(10.0))
)");
    CHECK_EQUAL(run.output, "true false true\n3 2.5 true false\n");
}
