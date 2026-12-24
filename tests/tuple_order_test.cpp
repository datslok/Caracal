#include "test.h"

#include "build_helpers.h"

// `<`, `<=`, `>` and `>=` on tuples ask their question of every part (the user's rule, docs/design/comparisons.md,
// "Every part").

TEST(aTupleIsSmallerWhereEveryPartIs) {
    CHECK_EQUAL(
        outputAtEveryLimit(
            "tupleOrder", R"(print((1, 5) < (2, 7), (1, 5) < (2, 0), (2, 0) < (1, 5), (1, 5) < (1, 7), (1, 5) <= (1, 7))
print((2, 7) > (1, 5), (1, 7) > (1, 5), (1, 7) >= (1, 5), (1, 5) >= (1, 7), (0, 7) >= (1, 5))
low := (x := 0, y := 0)
p := (x := 3, y := 4)
high := (x := 9, y := 4)
print(low < p, p < high, p <= high, p > low, high > p, high >= p, p >= high)
print(((1, 2), 3) < ((2, 3), 4), ((1, 2), 3) < ((2, 2), 4), ((1, 2), 3) <= ((2, 2), 3), ((1, 9), 3) <= ((2, 2), 3))
print((1, 2, 3) < (2, 3, 3), (1, 2, 3) < (2, 3, 4), (5, 2, 3) < (2, 3, 4))
)"),
        R"(true false false false true
true false true false false
true false true true false true false
true false true false
false true false
)");
}

TEST(aChainOfTuplesAsksWhetherAPointIsInsideABox) {
    CHECK_EQUAL(outputAtEveryLimit("tupleOrderChain", R"(isInside(p: (x: f64, y: f64)) := (0, 0) < p < (10, 5)
touches(p: (x: f64, y: f64)) := (0, 0) <= p <= (10, 5)
print(isInside((3, 4)), isInside((3, 5)), isInside((0, 4)), isInside((3, 7)))
print(touches((3, 4)), touches((3, 5)), touches((0, 4)), touches((3, 7)))
a := (1, 2)
b := (2, 3)
c := (3, 4)
print(a < b < c, a < c < b, c > b > a, a <= b <= b, (a, 1) < (b, 2) < (c, 3), a < b <= (2, 3) < c)
if a < b then print(8) else print(0)
)"),
                R"(true false false false
true true true false
true false true true true true
8
)");
}

TEST(aTuplesNumbersAreOrderedByTrueValue) {
    CHECK_EQUAL(outputAtEveryLimit("tupleOrderValues", R"(print((1, 2.5) < (1.5, 3), (1, 2.5) >= (1.5, 2))
u: u8 = 255
i: i64 = -1
print((u, 1) < (i, 2), (i, 1) < (u, 2), (u, 1) >= (i, 1))
x: f32 = 0.1
t := (x, 1)
print((x, 1) <= (0.1, 1), (x, 1) < (0.1, 2), (0.1, 1) >= (x, 1), t <= (0.1, 1), (0.1, 1) >= t, t < (0.2, 2))
n: f64 = nan
print((n, 1) < (2, 2), (n, 1) >= (2, 1), (n, 1) <= (n, 1))
)"),
                R"(true false
false true true
true false true true true true
false false false
)");
}

TEST(tuplesAreOrderedWithNamesOnOneSideOrNone) {
    CHECK_EQUAL(outputAtEveryLimit("tupleOrderNames", R"(p := (x := 1, y := 2)
b := (low := 2, high := 3)
print(p < (2, 3), (0, 0) < p, p < b.values(), b.values() < p, p.values() <= b)
n := (at := p, id := 1)
m := (at := b, id := 1)
print(n <= m.values(), n < m.values())
)"),
                R"(true true true false true
true false
)");
}

TEST(structsInATupleAreOrderedByTheirOwn) {
    CHECK_EQUAL(outputAtEveryLimit("tupleOrderStructs", R"(Mass := struct
    kg: f64
(a: Mass) < (b: Mass) := a.kg < b.kg
light := Mass(1)
heavy := Mass(2)
print((light, 1) < (heavy, 2), (heavy, 1) < (light, 2), (light, 1) < (light, 2), (light, 1) <= (light, 2))
print((heavy, 2) > (light, 1), (heavy, 2) >= (heavy, 2), (light, 2) >= (heavy, 2))
isBelow[T: Ordered](a: T, b: T) := (a, 1) < (b, 2)
print(isBelow(light, heavy), isBelow(heavy, light), isBelow(1.5, 2.5), isBelow(3, 2))
)"),
                R"(true false false true
true true false
true false true false
)");
}

// As for `==`: both sides whole and once, left to right, then the pairs up to the first that settles it.
TEST(orderedTuplesAreWorkedOutOnce) {
    CHECK_EQUAL(outputAtEveryLimit("tupleOrderOnce", R"(told(n: i64) -> i64 :=
    print(n)
    return n
Mass := struct
    kg: i64
(a: Mass) < (b: Mass) :=
    print(a.kg, b.kg)
    return a.kg < b.kg
print((told(1), told(2)) < (told(3), told(4)))
print((told(9), 1) > (told(5), 0) > (told(1), -1))
print((Mass(1), Mass(5)) < (Mass(2), Mass(4)))
print((Mass(3), Mass(5)) < (Mass(2), Mass(9)))
)"),
                R"(1
2
3
4
true
9
5
1
true
1 2
5 4
false
3 2
false
)");
}
