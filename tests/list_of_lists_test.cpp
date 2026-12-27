#include "test.h"

#include "build_helpers.h"

#include <string>

// Lists of lists: a grid owns its rows, moved in and freed with it, and a row read is a look (docs/design/memory.md,
// lists.md). Every program runs on a checked heap, which finds a row never freed, freed twice or read after it was
// freed. Messages: tests/messages/check/fail_lists_of_lists.car.

namespace {

std::string cleanOutput(const std::string& testName, const std::string& source) {
    const ProgramRun run = buildAndRun(testName, source);
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
    return run.output;
}

} // namespace

TEST(aListOfListsIsMadeAndRead) {
    CHECK_EQUAL(cleanOutput("gridMade", R"(grid := [[1, 2], [3, 4, 5]]
print(grid[1][2], grid.len(), grid[1].len(), grid[last][last], grid[0][0] + grid[1][0])
halves: List[List[f64]] = [[1, 2], [], [0.5]]
print(halves[0][1], halves[1].len())
mixed := [[1, 2], [2.5]]
print(mixed[0][0])
n := 7
print([[n, 1], [2, n]][1][1])
print([[n]].len())
for row in grid do
    for x in row do
        print(x)
for x in grid[1] do
    print(x * 10)
for row in [[n], [n, n]] do
    print(row.len())
deep := [[[1], [2, 3]], [[4]]]
print(deep[0][1][1], deep[1].len())
)"),
                "5 2 3 5 4\n2.0 0\n1.0\n7\n1\n1\n2\n3\n4\n5\n30\n40\n50\n1\n2\n3 1\n");
}

// On one line if it fits in 80 characters, otherwise a row a line (the user's choice).
TEST(aListOfListsPrintsARowALineWhenItIsWide) {
    CHECK_EQUAL(cleanOutput("gridPrint", R"(Ball := struct
    x: f64
print([[1, 2, 3], [4, 5, 6]])
print([[1.5], [], [2]])
wide := []
for i in 0 ..< 3 do
    wide.append([i, 100000000, 200000000, 300000000])
print(wide)
print([[0.126, 2]], decimals = 2)
print([[true], [false, true]], 5)
print([[[1], [2, 3]], [[4]]])
print([[Ball(1)], [Ball(2), Ball(3)]])
print([[(1, 2)]])
)"),
                R"([[1, 2, 3], [4, 5, 6]]
[[1.5], [], [2.0]]
[
    [0, 100000000, 200000000, 300000000],
    [1, 100000000, 200000000, 300000000],
    [2, 100000000, 200000000, 300000000]
]
[[0.13, 2.00]]
[[true], [false, true]] 5
[[[1], [2, 3]], [[4]]]
[[Ball(x = 1.0)], [Ball(x = 2.0), Ball(x = 3.0)]]
[[(1, 2)]]
)");
}

// The rows count as a list of structs' elements do, the numbers in a row as a list of numbers'.
TEST(aLongListOfListsPrintsAsASummary) {
    std::string few;
    for (int row = 0; row < 52; ++row) {
        few += row == 51 ? "    [1]\n" : "    [1],\n";
    }
    CHECK_EQUAL(cleanOutput("gridSummary", R"(grid := []
for i in 0 ..< 51 do
    grid.append([i])
print(grid)
few := []
for i in 0 ..< 52 do
    few.append([1])
print(few, all = true)
)"),
                "[[0], [1], [2], ..., [48], [49], [50]] (51 elements)\n[\n" + few + "]\n");
}

// Past 50 numbers a row is cut to its ends too, so a huge grid shows its corners (the user's choice).
TEST(aLongRowIsCutInsideAGrid) {
    const auto upTo = [](int end) {
        std::string row = "[0";
        for (int number = 1; number < end; ++number) {
            row += ", " + std::to_string(number);
        }
        return row + "]";
    };
    CHECK_EQUAL(cleanOutput("gridLongRow", R"(long := []
for i in 0 ..< 1001 do
    long.append(i)
grid := [long]
print(grid)
print(grid, all = true)
print(grid[0])
shorter := []
for i in 0 ..< 50 do
    shorter.append(i)
print([shorter.copy()])
shorter.append(50)
print([shorter.copy()])
print([[shorter]])
)"),
                "[[0, 1, 2, ..., 998, 999, 1000] (1,001 elements)]\n[\n    " + upTo(1001) +
                    "\n]\n[0, 1, 2, ..., 998, 999, 1000] (1,001 elements)\n[\n    " + upTo(50) +
                    "\n]\n[[0, 1, 2, ..., 48, 49, 50] (51 elements)]\n[[[0, 1, 2, ..., 48, 49, 50] (51 elements)]]\n");
}

TEST(aRowIsMovedIntoAListOfLists) {
    CHECK_EQUAL(cleanOutput("gridAppend", R"(grid := []
for i in 0 ..< 3 do
    row := [i, i * 2]
    grid.append(row)
print(grid)
a := [1.5]
b := [2.5]
both := [a, b]
both.append([])
both.append([3, 4])
print(both)
a = [9.5]
both.append(a)
print(both.len())
waits := []
waits.append(7)
decimals: List[List[f64]] = []
decimals.append(waits)
print(decimals)
for i in 0 ..< 20 do
    decimals.append([i, 0.5])
print(decimals[20][0])
f(n: i64) :=
    rows := []
    row := [n]
    if n > 1 then
        rows.append(row)
    else
        rows.append([0])
    print(rows)
f(1)
f(2)
)"),
                "[[0, 0], [1, 2], [2, 4]]\n[[1.5], [2.5], [], [3.0, 4.0]]\n5\n[[7.0]]\n19.0\n[[0]]\n[[2]]\n");
}

// A replaced row is freed there; so are all rows with `clear`.
TEST(aReplacedRowIsFreed) {
    CHECK_EQUAL(cleanOutput("gridReplace", R"(grid := [[1, 2], [3]]
row := [7, 8]
grid[1] = row
grid[0] = []
print(grid)
grid[0] = grid[1].copy()
grid[1][0] = 5
print(grid)
grid.clear()
grid.append([4])
print(grid)
grid.clear()
grid.shrinkToFit()
print(grid, grid.len())
grid = [[1]]
grid = [grid[0].copy(), [2]]
print(grid)
deep := [[[1], [2]], [[3]]]
deep[0] = [[4]]
deep[1][0] = [5, 6]
print(deep)
deep[0].clear()
print(deep)
)"),
                "[[], [7, 8]]\n[[7, 8], [5, 8]]\n[[4]]\n[] 0\n[[1], [2]]\n[[[4]], [[5, 6]]]\n[[], [[5, 6]]]\n");
}

TEST(aNamedRowIsALook) {
    CHECK_EQUAL(cleanOutput("gridLook", R"(grid := [[1, 2], [3]]
row := mut grid[0]
print(row[1], row.len(), row)
grid[0][1] = 5
print(row)
other := grid[1]
print(row, other)
for x in row do
    print(x)
typed: look List[i64] = grid[1]
print(typed)
r := mut grid[1]
r.append(4)
r[0] = 9
r[1] += 1
print(r)
r = [6, 6]
r.append(7)
print(grid)
for item in mut grid do
    item.append(0)
    for x in mut item do
        x += 1
print(grid)
for item in mut grid do
    item = [item.len()]
print(grid)
second := [[8], [9, 10]][1]
print(second)
)"),
                R"(2 2 [1, 2]
[1, 5]
[1, 5] [3]
1
5
[3]
[9, 5]
[[1, 5], [6, 6, 7]]
[[2, 6, 1], [7, 7, 8, 1]]
[[3], [4]]
[9, 10]
)");
}

// Changed where it lies: growing a row gives it another block, its label in the grid kept up to date.
TEST(aRowChangesInItsList) {
    CHECK_EQUAL(cleanOutput("gridRowMethods", R"(grid := [[1], [2]]
for i in 0 ..< 100 do
    grid[0].append(i)
print(grid[0].len(), grid[0][last], grid[1])
grid[0].clear()
grid[0].shrinkToFit()
grid[1].reserve(50)
grid[1].append(3)
print(grid)
deep := [[[1]], [[2]]]
deep[1][0].append(3)
deep[0].append([4])
print(deep)
Big := struct
    a: f64
    b: f64
    c: f64
    d: f64
    e: f64
rows := [[Big(1, 2, 3, 4, 5)]]
for i in 0 ..< 3 do
    rows[0].append(rows[0][0])
rows[0][1].e = 8
print(rows[0][1].e, rows[0][3].e)
xs := [0]
big := rows[0][0]
rows, big = [[Big(6, 7, 8, 9, 10)]], rows[0][1]
print(big.e, rows[0][0].e)
)"),
                "101 99 [2]\n[[], [2, 3]]\n[[[1], [4]], [[2, 3]]]\n8.0 5.0\n8.0 10.0\n");
}

TEST(aCopiedListOfListsHasRowsOfItsOwn) {
    CHECK_EQUAL(cleanOutput("gridCopy", R"(grid := [[1, 2], [], [3]]
other := grid.copy()
other[0][0] = 9
other[1].append(4)
grid[2].append(5)
print(grid, other)
row := grid[0].copy()
row.append(6)
print(grid[0], row)
deep := [[[1], [2]], [[3]]]
same := deep.copy()
same[0][1][0] = 7
print(deep, same)
print([[1], [2]].copy().len())
)"),
                R"([[1, 2], [], [3, 5]] [[9, 2], [4], [3]]
[1, 2] [1, 2, 6]
[[[1], [2]], [[3]]] [[[1], [7]], [[3]]]
2
)");
}

// Every row's block leaks at the line that made it (docs/design/heap.md).
TEST(aRowIsReportedWhereItWasMade) {
    const ProgramRun run =
        buildAndRun("gridLeak", "grid := [[1.5]]\nrow := [2.5]\ngrid.append(row)\nsame := grid.copy()\nprint(same)\n",
                    {}, withoutFreeing());
    CHECK_EQUAL(run.output, "[[1.5], [2.5]]\n");
    CHECK(run.errors.contains("1 block, 64 bytes, a List[f64] made at program.car:1:10\n"));
    CHECK(run.errors.contains("a List[List[f64]] made at program.car:1:9\n"));
    CHECK(run.errors.contains("1 block, 64 bytes, a List[f64] made at program.car:2:8\n"));
    CHECK(run.errors.contains("2 blocks, 128 bytes in all, each a List[f64] made at program.car:4:9\n"));
    CHECK_EQUAL(run.exitCode, leakExitCode);
}
