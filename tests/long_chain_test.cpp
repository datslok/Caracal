#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"

// Chains of four sides and more, `a < b < c < d`: each side is worked out once, from the left, and none after a pair
// that fails (docs/design/syntax.md, "Comparisons chain one way"). Lists by `<`: tests/list_order_test.cpp.

TEST(aLongChainOfNumbersAsksEachPair) {
    CHECK_EQUAL(outputAtEveryLimit("longChainNumbers", R"(rising(a, b, c, d) := a < b < c < d
isSame(a: i64, b: i64, c: i64, d: i64, e: i64) := a == b == c == d == e
print(rising(1, 2, 3, 4), rising(2, 2, 3, 4), rising(1, 3, 3, 4), rising(1, 2, 4, 4))
print(rising(0.5, 1, 1.5, 2), isSame(2, 2, 2, 2, 2), isSame(2, 2, 2, 2, 3), isSame(2, 2, 3, 2, 2))
n := 5
x: f32 = 0.1
print(0 < n < 10 < 20, 0 < 1 < n < 4, 9 >= n > 4.5 >= 0, 0 < x <= 0.1 < n, n + 1 > n > n - 1 > n - 2 > 0)
)"),
                R"(true false false false
true true false false
true false true true true
)");
}

TEST(aLongChainStopsAtTheFirstPairThatFails) {
    CHECK_EQUAL(outputAtEveryLimit("longChainStops", R"(told(n: i64) -> i64 :=
    print(n)
    return n
print(told(1) < told(2) < told(3) < told(4) < told(5))
print(told(1) < told(2) < told(0) < told(4) < told(5))
print(told(3) < told(2) < told(6) < told(7))
print((told(1) < told(2) < told(3) < told(3)) or told(8) == 8)
left := 3
while 0 < left < 4 < told(9) do
    left -= 1
print(if 0 < 1 < told(2) < told(3) then left else 7)
)"),
                R"(1
2
3
4
5
true
1
2
0
false
3
2
false
1
2
3
3
8
true
9
9
9
2
3
0
)");
}

// A value read again after the side that made it: tuples, structs with a `<` by hand, and lists by `==`, each freed.
TEST(aLongChainGoesOnFromEveryKindOfSide) {
    const ProgramRun run = buildAndRun("longChainSides", R"(Card := struct
    rank: i64
(a: Card) < (b: Card) := a.rank < b.rank
pair(n: i64) := (n, n + 1)
row(n: i64) -> List[i64] :=
    print(n)
    return [n]
held(n: i64) := (row(n), n)
print(pair(1) < pair(2) < pair(3) < pair(4), pair(1) < pair(2) < pair(2) < pair(4))
print(Card(1) < Card(2) < Card(3) < Card(4), Card(1) < Card(3) < Card(2) < Card(4))
print(row(1) == row(1) == row(1) == row(1))
print(row(2) == row(2) == row(3) == row(4))
print(held(5) == held(5) == held(5) == held(5), held(6) == held(7) == held(8) == held(9))
xs := [1]
ys := [1]
print(xs == ys == [1] == xs, xs == ys == xs == [2], xs)
)");
    CHECK_EQUAL(run.output, R"(true false
true false
1
1
1
1
true
2
2
3
false
5
5
5
5
6
7
true false
true false [1]
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// A mistake at any side is told once, and the blocks begun before it are still closed.
TEST(aMistakeInALongChainIsToldOnce) {
    for (const char* chain : {"true < n < n < n", "n < true < n < n", "n < n < true < n", "n < n < n < true",
                              "n < n < wrong < n < n", "n < n < n < wrong"}) {
        const std::unique_ptr<FrontEnd> front = runFrontEnd("n := 1\nprint(" + std::string(chain) + ")\nprint(n)\n");
        CHECK_EQUAL(front->collector.errorCount(), 1U);
    }
}
