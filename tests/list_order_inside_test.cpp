#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"

// `<`, `<=`, `>` and `>=` where lists hold lists, tuples or structs, or lie inside tuples: every pair is asked, once
// every row's length was looked at (the user's rules, docs/design/comparisons.md, "Every part").
// Messages: tests/messages/check/fail_list_order_inside.car.

TEST(aGridIsSmallerWhereEveryElementIs) {
    CHECK_EQUAL(outputAtEveryLimit("gridOrder", R"(a := [[1, 2], [3]]
b := [[2, 3], [4]]
c := [[2, 3], [3]]
print(a < b, a < c, a <= c, b > a, b >= c, b > c)
print(a < [[1.5, 2.5], [3.5]], [[0, 0], [0]] < a, a < [[0, 9], [9]], a < a, a <= a)
print(a[0 .. 0] < b[0 .. 0], b[1 ..] > a[1 ..], b[1 ..] < a[1 ..])
deep := [[[1], [2]], [[3]]]
print(deep < [[[2], [3]], [[4]]], deep < [[[2], [3]], [[3]]], deep <= deep)
bytes: List[List[u8]] = [[255]]
print(bytes < [[300]], bytes > [[-1]])
b[1][0] = 0
print(a < b)
)"),
                R"(true false true true true false
true true false false true
true true false
true false true
true true
false
)");
}

TEST(listsOfTuplesAndStructsAreOrderedByEveryPart) {
    CHECK_EQUAL(outputAtEveryLimit("listOrderOfParts", R"(Mass := struct
    kg: f64
(a: Mass) < (b: Mass) := a.kg < b.kg
points := [(1, 5), (2, 6)]
print(points < [(2, 6), (3, 7)], points < [(2, 6), (3, 6)], points <= points, points >= [(0, 5), (2, 7)])
named := [(x := 1, y := 2)]
print(named < [(2, 3)], named >= [(1, 2)])
rows := [(1, [2, 3]), (4, [5])]
print(rows < [(2, [3, 4]), (5, [6])], rows < [(2, [3, 3]), (5, [6])])
masses := [Mass(1), Mass(2)]
print(masses < [Mass(2), Mass(3)], masses < [Mass(2), Mass(2)], masses <= [Mass(1), Mass(3)])
isBelow[T: Ordered](x: List[T], y: List[T]) := x < y
print(isBelow([1], [2]), isBelow(masses, masses), isBelow([2.5], [1.5]))
)"),
                R"(true false true false
true true
true false
true false true
true false false
)");
}

TEST(listsInsideTuplesAreOrdered) {
    CHECK_EQUAL(outputAtEveryLimit("tupleOrderLists", R"(p := (1, [2, 3])
q := (2, [3, 4])
print(p < q, p < (2, [3, 3]), q > p, p <= p, (0, [0, 0]) < p, (0, [0, 0]) >= p)
n := ((1, [2]), [[3], [4]])
print(n < ((2, [3]), [[4], [5]]), n < ((2, [3]), [[4], [4]]))
xs := [1, 2]
ys := [2, 3]
print((xs, 1) < (ys, 2))
)"),
                R"(true false true true true false
true false
true
)");
}

TEST(aChainOfTuplesHoldingListsAsksEachPair) {
    CHECK_EQUAL(outputAtEveryLimit("listOrderInsideChain", R"(isInside(p, low, high) := low < p < high
low := (0, [0, 0])
high := (9, [9, 5])
print(isInside((3, [3, 4]), low, high), isInside((3, [3, 5]), low, high), isInside((3, [0, 4]), low, high))
print([[0], [0]] < [[1], [2]] < [[3], [3]], [[0], [0]] < [[1], [2]] < [[3], [2]] <= [[3], [3]])
print((0, [1]) < (1, [2]) < (2, [3]) < (3, [4]), (0, [1]) < (1, [2]) < (2, [3]) < (3, [3]))
)"),
                R"(true false false
true false
true false
)");
}

// Each side once, from the left, its lists freed after.
TEST(sidesHoldingRowsAreWorkedOutOnce) {
    const ProgramRun run = buildAndRun("listOrderInsideOnce", R"(told(n: i64) -> List[List[i64]] :=
    print(n)
    return [[n], [n, n]]
pair(n: i64) -> (i64, List[i64]) :=
    print(n)
    return (n, [n])
print(told(1) < told(2), told(4) < told(3))
print(told(1) < told(0) < told(5))
print(pair(7) < pair(6) < pair(8))
print((pair(1), told(2)) <= (pair(1), told(3)))
)");
    CHECK_EQUAL(run.output, R"(1
2
4
3
true false
1
0
5
false
7
6
8
false
1
2
1
3
true
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// Whatever the numbers before it say (the user's rule): 5 < 3 fails already.
TEST(aRowThatCantBeComparedStopsTheProgram) {
    checkStops("rowLengths", R"(a := [[5], [1, 2]]
b := [[3], [9]]
print(a == b)
print(a < b)
)",
               "false\n", "`a[1]` has 2 elements, but `b[1]` has 1", 4, 9);
    checkStops("rowCount", R"(a := [[1]]
b := [[0], [2]]
print(a >= b)
)",
               "", "`a` has 1 element, but `b` has 2", 3, 9);
    checkStops("rowsEmpty", R"(a: List[List[i64]] = [[1], []]
b: List[List[i64]] = [[2], []]
print(b > a)
)",
               "", "`b[1]` and `a[1]` are both empty, so `>` has nothing to compare", 3, 9);
    checkStops("rowEmptyItself", R"(a: List[List[i64]] = [[1], []]
print(a <= a)
)",
               "", "`a[1]` is empty, so `<=` has nothing to compare", 2, 9);
    checkStops("rowsDeep", R"(a := [[[1], [2]], [[3], [4, 5]]]
b := [[[1], [2]], [[3], [4]]]
print(a < b)
)",
               "", "`a[1][1]` has 2 elements, but `b[1][1]` has 1", 3, 9);
    checkStops("rowsHalfway", R"(a := [[[1]], [[1], [2]]]
b := [[[1]], [[1]]]
print(a < b)
)",
               "", "`a[1]` has 2 elements, but `b[1]` has 1", 3, 9);
    checkStops("rowsOfTuples", R"(a := [(9, [1]), (1, [2, 3])]
b := [(1, [1]), (1, [2])]
print(a < b)
)",
               "", "`a[1][1]` has 2 elements, but `b[1][1]` has 1", 3, 9);
}

TEST(aListInATupleThatCantBeComparedStopsTheProgram) {
    checkStops("tupleListLengths", R"(p := (9, [1, 2])
q := (1, [1])
print(p < q)
)",
               "", "`p[1]` has 2 elements, but `q[1]` has 1", 3, 9);
    checkStops("tupleRowLengths", R"(p := (9, [1], [[1], [2, 3]])
q := (1, [0], [[1], [2]])
print(p <= q)
)",
               "", "`p[2][1]` has 2 elements, but `q[2][1]` has 1", 3, 9);
    // A written tuple's part is named as written.
    checkStops("tupleListWritten", R"(xs := [1, 2]
q := (1, [1])
print((9, xs) < q)
)",
               "", "`xs` has 2 elements, but `q[1]` has 1", 3, 15);
}

TEST(aRowOfALongSideIsNamedByItsPlace) {
    checkStops("rowOfALongSide", R"(grid(values: List[i64], count: i64) -> List[List[i64]] := [[1], [values[0], count]]
b := [[2], [3]]
print(grid([1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12], 5) < b)
)",
               "", "`[1]` of the list on the left has 2 elements, but `b[1]` has 1", 3, 56);
    checkStops("partOfALongSide", R"(pair(values: List[i64], count: i64) -> (i64, List[i64]) := (1, [values[0], count])
b := (2, [3])
print(b < pair([1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12], 5))
)",
               "", "`b[1]` has 1 element, but `[1]` of the tuple on the right has 2", 3, 9);
}

// `low < p` is false already, yet `high` is looked at (the user's rule), as in a chain of lists of numbers.
TEST(aChainLooksAtEveryRowFirst) {
    const std::string tuples = R"(low := (0, [0, 0])
p := (-1, [1, 1])
high := (9, [9])
)";
    checkStops("tupleChainLengths", tuples + R"(print(low < p and p < high)
print(low < p < high)
)",
               "false\n", "`p[1]` has 2 elements, but `high[1]` has 1", 5, 15);
    checkStops("gridChainLengths", R"(low := [[5], [0]]
p := [[1], [1]]
high := [[9], [9, 9]]
print(low < p < high)
)",
               "", "`p[1]` has 1 element, but `high[1]` has 2", 4, 15);
}

// In fields, functions made for each type or calling themselves, loops, an `if`'s pick, and tuples passed by address.
TEST(orderOfRowsWorksWhereverABoolDoes) {
    CHECK_EQUAL(outputAtEveryLimit("listOrderInsidePlaces", R"(World := struct
    grid: List[List[f64]]
    pairs: List[(i64, List[f32])]
below(a, b) := a < b
isRising(g: List[List[i64]], n: i64) -> bool :=
    if n == 1 then
        return true
    return g[n - 2 ..< n - 1] < g[n - 1 ..< n] and isRising(g, n - 1)
w := World([[1, 2], [3]], [(1, [0.5]), (2, [0.1, 0.2])])
print(w.grid < [[2, 3], [4]], below(w.grid, w.grid), w.pairs <= w.pairs)
print(isRising([[1, 1], [2, 2], [3, 3]], 3), isRising([[1, 1], [2, 2], [2, 3]], 3))
steps := 0
speeds := [[0], [1, 2]]
while speeds < [[3], [9, 9]] do
    speeds[0][0] += 1
    steps += 1
print(steps, speeds[0])
a := [[1], [2]]
b := [[2], [3]]
print((if steps == 3 then a else b) < b, below((1, a.copy()), (2, b.copy())), not (a < b))
for row in a do
    print([row.copy()] < [[2]])
wide := [((1, 2, 3, 4, 5, 6, 7, 8, 9, 10), [[1.5], [2.5]])]
print(wide <= wide, wide < wide, wide >= [((0, 0, 0, 0, 0, 0, 0, 0, 0, 10), [[1.5], [2]])])
)"),
                R"(true false true
true false
3 [3]
true true false
true
false
true false true
)");
}

// The 0.1 meets each neighbour as written: beside an f32's it is that 0.1, beside an f64's the other.
TEST(aChainsWrittenListInATupleMeetsEachSideAsWritten) {
    CHECK_EQUAL(outputAtEveryLimit("listOrderInsideWritten", R"(single: List[f32] = [0.1]
double := [0.1]
print((1, single.copy()) <= (1, [0.1]) <= (1, double.copy()), (1, double.copy()) <= (1, [0.1]) <= (1, single.copy()))
)"),
                "true true\n");
}

// Its lists are its own business: only what the `<` by hand reads is compared.
TEST(aStructsOwnOrderIsAskedNotItsLists) {
    CHECK_EQUAL(outputAtEveryLimit("structOrderLists", R"(Bag := struct
    items: List[i64]
(a: Bag) < (b: Bag) := a.items.len() < b.items.len()
none: List[i64] = []
bags := [Bag([7]), Bag(none.copy())]
print(bags < [Bag([1, 2]), Bag([1])], bags < [Bag([1]), Bag([1])])
print((bags[0].copy(), 1) < (Bag([1, 2]), 2), Bag([1]) < Bag([1, 2]) < Bag([1, 2, 3]))
)"),
                "true false\ntrue true\n");
}

// The compiled code grows with the pairs of types compared, not with the comparisons written: for `<`, the rows'
// lengths, the grid and the row; the lengths are shared by `>`.
TEST(onePairOfGridTypesHasOneSetOfFunctions) {
    const std::unique_ptr<FrontEnd> front = runFrontEnd(R"(a := [[1, 2]]
print(a < a, a < [[3, 4]], a > a, (a.copy(), 1) < (a.copy(), 2))
)");
    REQUIRE_EQUAL(front->collector.errorCount(), 0U);
    std::string comparing;
    for (std::uint32_t index = 0; index < front->program.functions.size(); ++index) {
        const program::Function& function = front->program.functions[program::FunctionId{.value = index}];
        if (!function.written.empty()) {
            comparing += std::string(function.written) + " ";
        }
    }
    CHECK_EQUAL(comparing, "< < < > > ");
}
