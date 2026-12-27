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
    for i in 0 ..< n do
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
    if n > 1 then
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
print(typed, typed.len())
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
for row in grid do
    print(row.len(), row[0])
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

// Changing a number inside a row or a tuple is no read (the user's choice): a decimal there settles the whole list.
TEST(aWaitingGridTakesTheTypeOfAChangedNumber) {
    CHECK_EQUAL(cleanOutput("waitingChangedNumber", R"(grid := [[0, 0], [0, 0]]
grid[0][1] = 2.5
grid[last][last] = 3
print(grid)
kept := [[0, 0]]
kept[0][0] = 7
kept[0][1] = 8
kept.append([0.5])
print(kept)
whole := [[0, 0]]
whole[0][1] = 5
print(whole[0][1] // 2)
deep := [[[0], [1]], [[2]]]
deep[0][1][0] = 0.5
print(deep)
rows := [[[0]], [[1]]]
rows[1][0] = [2.5, 3]
print(rows)
b: u8 = 250
bytes := [[1, 2]]
bytes[0][0] = b
print(bytes[0][0] + bytes[0][1])
)"),
                R"([[0.0, 2.5], [0.0, 3.0]]
[[7.0, 8.0], [0.5]]
2
[[[0.0], [0.5]], [[2.0]]]
[[[0.0]], [[2.5, 3.0]]]
252
)");
}

TEST(aWaitingListOfTuplesTakesTheTypeOfAChangedPart) {
    CHECK_EQUAL(cleanOutput("waitingChangedPart", R"(points := [(0, 0), (1, 1)]
points[0][1] = 2.5
points[1][0] = 4
print(points)
points.append((0.5, 1))
print(points)
named := [(x := 0, y := 0)]
named[0].x = 1.5
print(named[0].x, named[0].y)
nested := [(0, (1, 2))]
nested[0][1][0] = 0.5
print(nested)
rows := [[(0, 0)]]
rows[0][0][1] = 1.5
print(rows)
y := 2.5
mixed := [((y, 1), 0)]
mixed[0][0][0] = 3
mixed[0][0][1] = y
print(mixed)
)"),
                R"([(0.0, 2.5), (4.0, 1.0)]
[(0.0, 2.5), (4.0, 1.0), (0.5, 1.0)]
1.5 0
[(0, (0.5, 2))]
[[(0, 1.5)]]
[((3.0, 2.5), 0)]
)");
}

TEST(aWaitingGridTakesTheTypeOfANumberAppendedToARow) {
    CHECK_EQUAL(cleanOutput("waitingRowAppend", R"(rows := []
rows.append([])
rows[last].append(1)
rows[last].append(2.5)
rows.append([3])
print(rows)
fill(n: i64) :=
    steps := []
    for i in 0 ..< n do
        steps.append([])
        for j in 0 ..< i do
            steps[last].append(i * 0.5)
    print(steps)
    room := [[1, 2], [3]]
    room[0].reserve(20)
    room[1].clear()
    room[0].shrinkToFit()
    room[1].append(0.5)
    print(room)
    deep := [[]]
    deep[0].append([])
    deep[0][0].append(1.5)
    print(deep)
    pairs := [[]]
    pairs[0].append((0, 1))
    pairs[0].append((0.5, 2))
    print(pairs)
    row := [4, 5]
    moved := [[[0]]]
    moved[0].append(row)
    print(moved)
fill(3)
)"),
                R"([[1.0, 2.5], [3.0]]
[[], [0.5], [1.0, 1.0]]
[[1.0, 2.0], [0.5]]
[[[1.5]]]
[[(0.0, 1), (0.5, 2)]]
[[[0], [4, 5]]]
)");
}

// The same tuples in one literal as appended one by one: each part takes its own type from all of them.
TEST(aListsWrittenTuplesShareTheirPartsTypes) {
    CHECK_EQUAL(cleanOutput("literalParts", R"(crossed := [(0, 1.5), (1.5, 0)]
print(crossed)
small: f32 = 0.5
narrow := [(0.25, 0, 1), (small, 1.5, 0), (1, 0, 2.5)]
print(narrow)
print(narrow[0][0] + small)
rows := [[(0, 1.5)], [], [(1.5, 0)]]
print(rows)
open := [(0, 1.5, 0), (1.5, 0, 1)]
open.append((1, 1, 0.5))
print(open)
p := (2.5, 3.5)
given := [(0, 1.5), p, (1, 2)]
print(given[0][0])
print([(0, 1.5, 3), (2.5, 0, 4)])
)"),
                R"([(0.0, 1.5), (1.5, 0.0)]
[(0.25, 0.0, 1.0), (0.5, 1.5, 0.0), (1.0, 0.0, 2.5)]
0.75
[[(0.0, 1.5)], [], [(1.5, 0.0)]]
[(0.0, 1.5, 0.0), (1.5, 0.0, 1.0), (1.0, 1.0, 0.5)]
0.0
[(0.0, 1.5, 3), (2.5, 0.0, 4)]
)");
}

// Asking a length needs no type, at any depth (the user's go, docs/design/lists.md), so filling a grid by it works.
TEST(askingARowItsLengthLeavesTheGridWaiting) {
    CHECK_EQUAL(cleanOutput("waitingRowLength", R"(grid := [[0, 0], [0, 0]]
for j in 0 ..< grid[0].len() do grid[0][j] = 2.5
print(grid, grid[last].len())
cube := [[[0, 0, 0]], [[0]]]
print(cube[0].len(), cube[0][0].len(), cube[last][last].len())
cube[0][0][1] = 0.5
print(cube)
rows := []
rows.append([])
while rows[0].len() < 2 do
    rows[0].append(1.5)
print(rows)
pairs := [([0, 0], 1)]
named := [(at := [0, 0], id := 1)]
print(pairs[0][0].len(), named[0].at.len())
pairs[0][0][1] = 2.5
named[0].at[1] = 3.5
print(pairs, named)
whole := [[1, 2]]
print(whole[0].len())
small: u8 = 7
whole[0].append(small)
print(whole[0][2] + 1)
)"),
                R"([[2.5, 2.5], [0.0, 0.0]] 2
1 3 1
[[[0.0, 0.5, 0.0]], [[0.0]]]
[[1.5, 1.5]]
2 2
[([0.0, 2.5], 1)] [(at := [0.0, 3.5], id := 1)]
2
8
)");
}

TEST(askingASliceItsLengthLeavesItsListWaiting) {
    CHECK_EQUAL(cleanOutput("waitingSliceLength", R"(none := []
print(none[0 ..].len())
none.append(1.5)
xs := [0, 0, 0]
print(xs[1 ..].len(), xs[0 .. 0].len())
xs[1] = 2.5
grid := [[0, 0], [0, 0]]
print(grid[1 ..].len(), grid[0][0 ..].len())
grid[0][1] = 2.5
print(none, xs, grid)
fill(n: i64) :=
    ys := [0, 0]
    if n > 1 then
        print(ys[1 ..].len())
    ys.append(n * 0.5)
    print(ys)
fill(1)
fill(2)
)"),
                R"(0
2 1
1 2
[1.5] [0.0, 2.5, 0.0] [[0.0, 2.5], [0.0, 0.0]]
[0.0, 0.0, 0.5]
1
[0.0, 0.0, 1.0]
)");
}

// Printed as what it becomes, as the whole list is.
TEST(printingARowOrASliceLeavesItsListWaiting) {
    CHECK_EQUAL(cleanOutput("waitingRowPrinted", R"(grid := [[0, 0], [1]]
print(grid[0], grid[last], decimals = 1)
print(grid[0 ..], grid[0][1 ..])
grid[0][1] = 2.5
print(grid)
xs := [1, 2]
print(xs[1 ..])
xs.append(0.5)
rows := [[]]
print(rows[0])
rows[0].append(1.5)
named := [(at := [1], id := 1)]
print(named[0].at)
named[0].at[0] = 0.5
whole := [[1, 2]]
print(whole[0], whole[0][1 ..])
print(xs, rows, named)
)"),
                R"([0.0, 0.0] [1.0]
[[0.0, 0.0], [1.0]] [0.0]
[[0.0, 2.5], [1.0]]
[2.0]
[]
[1.0]
[1, 2] [2]
[1.0, 2.0, 0.5] [[1.5]] [(at := [0.5], id := 1)]
)");
}
