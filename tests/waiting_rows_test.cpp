#include "test.h"

#include "build_helpers.h"

#include <string>

// Written rows and tuples leave a list waiting, as written numbers do (the user's choice, docs/design/lists.md): each
// number in them takes the type that place meets later. Every program runs on a checked heap. Messages:
// tests/messages/check/fail_waiting_rows.car.

namespace {

std::string cleanOutput(const std::string& testName, const std::string& source) {
    const ProgramRun run = buildAndRun(testName, source);
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
    return run.output;
}

} // namespace

TEST(aWaitingGridTakesTheTypeOfALaterRow) {
    CHECK_EQUAL(cleanOutput("waitingGrid", R"(grid := []
grid.append([0, 0])
grid.append([1.5, 2])
print(grid)
counts := []
counts.append([1, 2])
counts.append([3])
print(counts)
bytes := []
bytes.append([1, 2])
b: u8 = 250
bytes.append([b])
print(bytes[0][1] + bytes[1][0])
made := [[0, 0], [1]]
made.append([2.5])
print(made)
deep := []
deep.append([[0], [1, 2]])
deep.append([[0.5]])
print(deep)
row := [2.5]
moved := [[1]]
moved.append(row)
print(moved)
)"),
                R"([[0.0, 0.0], [1.5, 2.0]]
[[1, 2], [3]]
252
[[0.0, 0.0], [1.0], [2.5]]
[[[0.0], [1.0, 2.0]], [[0.5]]]
[[1.0], [2.5]]
)");
}

// A replaced row or grid waits on too, and the old one is freed.
TEST(aWaitingGridTakesTheTypeOfAReplacedRow) {
    CHECK_EQUAL(cleanOutput("waitingReplaced", R"(fill(n: i64) :=
    a := [[0, 0], [1]]
    a[1] = [1.5, 2]
    print(a)
    c := [[0], [1]]
    c[0] = [7, 8]
    for i in 0 ..< n:
        c.append([i * 0.5, 3])
    print(c)
    d := []
    d = [[1], [2]]
    d = [[3]]
    d.append([0.5])
    print(d)
    e := [[1]]
    e = [[2.5], [3]]
    print(e)
    if n > 1:
        e.append([4])
fill(2)
)"),
                R"([[0.0, 0.0], [1.5, 2.0]]
[[7.0, 8.0], [1.0], [0.0, 3.0], [0.5, 3.0]]
[[3.0], [0.5]]
[[2.5], [3.0]]
)");
}

TEST(aWaitingListOfTuplesTakesTheTypeOfALaterOne) {
    CHECK_EQUAL(cleanOutput("waitingTuples", R"(points := []
points.append((0, 0))
points.append((0.5, 1))
print(points)
whole := []
whole.append((1, 2))
print(whole)
named := [(x := 0, y := 0)]
named.append((x := 1.5, y := 2))
print(named[0].x, named[1].y)
nested := []
nested.append((0, (1, 2)))
nested.append((3, (4, 5.5)))
print(nested)
rows := []
rows.append([(0, 0)])
rows.append([(1, 0.5), (2, 3)])
print(rows)
p := (2.5, 3.5)
given := []
given.append((1, 1))
given.append(p)
print(given)
unnamed := [(1, 1)]
unnamed.append((x := 2.5, y := 2))
print(unnamed)
replaced := [(1, 1)]
replaced[0] = (2, 0.5)
print(replaced)
)"),
                R"([(0.0, 0), (0.5, 1)]
[(1, 2)]
0.0 2
[(0, (1, 2.0)), (3, (4, 5.5))]
[[(0, 0.0)], [(1, 0.5), (2, 3.0)]]
[(1.0, 1.0), (2.5, 3.5)]
[(1.0, 1), (2.5, 2)]
[(2, 0.5)]
)");
}

// Each part waits by itself: `y` settles its own, the written 0 beside it waits on.
TEST(aWaitingTuplesPartsSettleOneByOne) {
    CHECK_EQUAL(cleanOutput("waitingParts", R"(y := 2.5
n := 3
path := []
path.append((0, y))
path.append((1, 4))
path.append((2, n))
path.append((0.5, y))
print(path)
crossed := []
crossed.append((0, 1.5))
crossed.append((2.5, 0))
print(crossed)
small: f32 = 0.5
narrow := []
narrow.append((small, 0))
narrow.append((0.25, 1))
narrow.append((1, small))
print(narrow)
print(narrow[1][0] + small)
)"),
                R"([(0.0, 2.5), (1.0, 4.0), (2.0, 3.0), (0.5, 2.5)]
[(0.0, 1.5), (2.5, 0.0)]
[(0.5, 0.0), (0.25, 1.0), (1.0, 0.5)]
0.75
)");
}

// An empty row says only that the list holds lists.
TEST(anEmptyRowLeavesAWaitingGridWaiting) {
    CHECK_EQUAL(cleanOutput("waitingEmptyRows", R"(rows := []
rows.append([])
rows.append([1.5])
print(rows)
typed: List[List[i64]] = [[]]
typed[0].append(3)
print(typed, len(typed))
later := [[]]
later.append([1])
later.append([0.5])
print(later)
deep := [[[]], [[1]]]
print(deep)
deeper: List[List[List[f64]]] = [[[]], []]
print(deeper)
)"),
                R"([[], [1.5]]
[[3]] 1
[[], [1.0], [0.5]]
[[[]], [[1]]]
[[[]], []]
)");
}

// Printing doesn't settle a list; reading an element, a loop and a move do, as what its written numbers take alone.
TEST(aWaitingGridIsReadAndPrinted) {
    CHECK_EQUAL(cleanOutput("waitingRead", R"(grid := []
grid.append([10, 2])
grid.append([3, 4])
print(grid, aligned = true)
print(grid[0][0] // 4)
for row in grid:
    print(len(row), row[0])
pairs := [(7, 2)]
print(pairs[0][0] // pairs[0][1])
other := [[5]]
taken := other
print(taken)
start := [[1]]
decimals: List[List[f64]] = start
print(decimals)
)"),
                R"([
    [10, 2],
    [ 3, 4]
]
2
2 10
2 3
3
[[5]]
[[1.0]]
)");
}
