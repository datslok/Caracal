#include "test.h"

#include "build_helpers.h"

#include <string>

// `grid[i], grid[j] = grid[j], grid[i]` on what holds lists: the two places exchange what they hold, nothing copied or
// freed, whatever they are, elements, fields and variables (docs/design/memory.md). Every program runs on the checked
// heap, so a list freed twice or never fails it. Messages: tests/messages/check/fail_swap.car.

TEST(swapExchangesRows) {
    const ProgramRun run = buildAndRun("swapRows", R"(grid := [[1, 2, 3], [9], []]
grid[0], grid[1] = grid[1], grid[0]
print(grid)
i, j := 1, 1
grid[i], grid[j] = grid[j], grid[i]
print(grid)
j = 0
grid[j], grid[j + 1] = grid[j + 1], grid[j]
print(grid)
grid[0], grid[last] = grid[last], grid[0]
grid[last].append(4)
print(grid)
deep := [[[1], [2]], [[3]]]
deep[0][1], deep[1][0] = deep[1][0], deep[0][1]
print(deep)
grid[0], deep[0][0] = deep[0][0], grid[0]
print(grid, deep)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, R"([[9], [1, 2, 3], []]
[[9], [1, 2, 3], []]
[[1, 2, 3], [9], []]
[[], [9], [1, 2, 3, 4]]
[[[1], [3]], [[2]]]
[[1], [9], [1, 2, 3, 4]] [[[], [3]], [[2]]]
)");
}

// What a program sorting rows writes, each position a sum.
TEST(swapSortsRowsByLength) {
    const ProgramRun run = buildAndRun("swapSorts", R"(rows := [[1, 1, 1], [2, 2], [], [4]]
for turn in 1 .. rows.len() do
    for j in 0 ..< rows.len() - 1 do
        if rows[j].len() > rows[j + 1].len() then
            rows[j], rows[j + 1] = rows[j + 1], rows[j]
print(rows)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "[[], [4], [2, 2], [1, 1, 1]]\n");
}

// The variable keeps a list of its own, freed after its last use, whichever it then holds.
TEST(swapExchangesAVariableAndARow) {
    const ProgramRun run = buildAndRun("swapVariable", R"(grid := [[1, 2], [3]]
row := [7, 8, 9]
grid[0], row = row, grid[0]
print(grid, row)
row, grid[1] = grid[1], row
row.append(5)
print(grid, row)
for step in 0 ..< 3 do
    row, grid[step % 2] = grid[step % 2], row
    if step == 1 then
        row = [step]
print(grid, row)
unread := [6]
unread, grid[0] = grid[0], unread
print(grid)
waiting := []
waiting, grid[0] = grid[0], waiting
print(grid, waiting)
halves := [[0.5]]
numbers := [1, 2]
halves[0], numbers = numbers, halves[0]
print(halves, numbers)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, R"([[7, 8, 9], [3]] [1, 2]
[[7, 8, 9], [1, 2]] [3, 5]
[[1], [7, 8, 9]] [3, 5]
[[6], [7, 8, 9]]
[[], [7, 8, 9]] [6]
[[1.0, 2.0]] [0.5]
)");
}

TEST(swapExchangesThroughLooks) {
    const ProgramRun run = buildAndRun("swapLooks", R"(grid := [[1], [2], [3]]
first := mut grid[0]
second := mut grid[1]
first, second = second, first
print(first, second, grid)
first, grid[2] = grid[2], first
print(grid)
spare := [0]
for row in mut grid do
    row, spare = spare, row
print(grid, spare)
picked := if grid.len() > 2 then mut grid[0] else mut grid[1]
picked, spare = spare, picked
print(grid, spare)
picked, grid[0] = grid[0], picked
print(grid)
waiting := [[1], [2]]
seen := mut waiting[0]
mine := [5]
seen, mine = mine, seen
print(waiting, mine)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, R"([2] [1] [[2], [1], [3]]
[[3], [1], [2]]
[[0], [3], [1]] [2]
[[2], [3], [1]] [0]
[[2], [3], [1]]
[[5], [2]] [1]
)");
}

TEST(swapExchangesStructsAndFields) {
    const std::string output = outputAtEveryLimit("swapStructs", R"(Ship := struct
    id: i64
    points: List[i64]
    rows: List[List[i64]] = []
ships := [Ship(1, [1]), Ship(2, [2, 2], [[5]]), Ship(3, [])]
ships[0], ships[1] = ships[1], ships[0]
for ship in ships do
    print(ship)
ships[0].points, ships[2].points = ships[2].points, ships[0].points
for ship in ships do
    print(ship)
own := Ship(4, [4])
own, ships[0] = ships[0], own
print(own, ships[0])
own.points, ships[1].points = ships[1].points, own.points
own.points.append(6)
print(own, ships[1])
pairs := [(1, [1]), (2, [2, 2])]
pairs[0], pairs[1] = pairs[1], pairs[0]
pairs[0][1], own.points = own.points, pairs[0][1]
print(pairs, own.points)
)");
    CHECK_EQUAL(output, R"(Ship(id = 2, points = [2, 2], rows = [[5]])
Ship(id = 1, points = [1], rows = [])
Ship(id = 3, points = [], rows = [])
Ship(id = 2, points = [], rows = [[5]])
Ship(id = 1, points = [1], rows = [])
Ship(id = 3, points = [2, 2], rows = [])
Ship(id = 2, points = [], rows = [[5]]) Ship(id = 4, points = [4], rows = [])
Ship(id = 2, points = [1, 6], rows = [[5]]) Ship(id = 1, points = [], rows = [])
[(2, [1, 6]), (1, [1])] [2, 2]
)");
}

// Fields of two variables move as two lists do, nothing new.
TEST(swapExchangesFieldsOfVariables) {
    const std::string output = outputAtEveryLimit("swapFields", R"(Ship := struct
    id: i64
    points: List[i64]
    spare: List[i64] = []
a := Ship(1, [1])
b := Ship(2, [2, 2])
a.points, b.points = b.points, a.points
print(a, b)
a.points, a.spare = a.spare, a.points
print(a)
)");
    CHECK_EQUAL(output, R"(Ship(id = 1, points = [2, 2], spare = []) Ship(id = 2, points = [1], spare = [])
Ship(id = 1, points = [], spare = [2, 2])
)");
}

// Solving equations trades two rows of a matrix and two of its answers on one line.
TEST(swapStandsBesideOtherChanges) {
    const ProgramRun run = buildAndRun("swapBeside", R"(a := [[1, 2], [3, 4], [5, 6]]
b := [10, 20, 30]
i, j := 0, 2
a[i], a[j], b[i], b[j] = a[j], a[i], b[j], b[i]
print(a, b)
n := 0
a[0], n, a[1] = a[1], a[0].len() + a[0][0], a[0]
print(a, n)
i, a[i], a[j] = 1, a[j], a[i]
print(a, i)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, R"([[5, 6], [3, 4], [1, 2]] [30, 20, 10]
[[3, 4], [5, 6], [1, 2]] 7
[[1, 2], [5, 6], [3, 4]] 1
)");
}

// The old rows are freed, also where two positions meet.
TEST(severalRowsAreReplacedOnOneLine) {
    const ProgramRun run = buildAndRun("swapReplaced", R"(grid := [[1], [2], [3]]
row := [7]
i, j := 1, 1
n := 0
grid[0], n = row, 5
grid[i], grid[j] = [4], [5, 5]
print(grid, n)
settled: List[List[f64]] = [[1], [2]]
settled[1], settled[0] = [0.5], []
print(settled)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "[[7], [5, 5], [3]] 5\n[[], [0.5]]\n");
}

// A large struct read on the line lies in a row the line then trades or frees.
TEST(swapKeepsWhatTheLineRead) {
    const std::string output = outputAtEveryLimit("swapReads", R"(Cell := struct
    a: i64
    b: i64
    c: i64
    d: i64
grid := [[Cell(1, 1, 1, 1)], [Cell(2, 2, 2, 2)]]
other := [Cell(3, 3, 3, 3)]
kept := Cell(0, 0, 0, 0)
grid[0], other, kept = other, grid[0], grid[0][0]
print(grid[0][0].d, other[0].d, kept.d)
grid[1], kept = [Cell(4, 4, 4, 4)], grid[1][0]
print(grid[1][0].d, kept.d)
)");
    CHECK_EQUAL(output, "3 1 1\n4 2\n");
}

// So does one lying in what is traded itself.
TEST(swapKeepsAPartOfWhatItTrades) {
    const std::string output = outputAtEveryLimit("swapParts", R"(Cell := struct
    a: i64
    b: i64
    c: i64
    d: i64
Ship := struct
    cell: Cell
    points: List[i64]
ships := [Ship(Cell(1, 1, 1, 1), [1]), Ship(Cell(2, 2, 2, 2), [2])]
kept := Cell(0, 0, 0, 0)
ships[0], ships[1], kept = ships[1], ships[0], ships[0].cell
print(ships[0].cell.d, ships[1].cell.d, kept.d)
own := Ship(Cell(3, 3, 3, 3), [3])
own, ships[0], kept = ships[0], own, own.cell
print(own.cell.d, ships[0].cell.d, kept.d)
)");
    CHECK_EQUAL(output, "2 1 1\n2 3 3\n");
}

// Any number of places trade, in any order (the user's rule, docs/design/tuples.md); two found to be one only as the
// program runs pass where numbers would end the same.
TEST(rowsTradeInACircle) {
    const ProgramRun run = buildAndRun("circleRows", R"(grid := [[1, 2], [3], [], [4, 5, 6]]
grid[0], grid[1], grid[2] = grid[1], grid[2], grid[0]
print(grid)
grid[0], grid[1], grid[2] = grid[2], grid[0], grid[1]
print(grid)
i, j, k := 0, 1, 3
grid[i], grid[j], grid[k] = grid[j], grid[k], grid[i]
print(grid)
grid[0], grid[1], grid[2], grid[last] = grid[last], grid[2], grid[0], grid[1]
grid[1].append(7)
print(grid)
i, j, k = 1, 1, 3
grid[i], grid[j], grid[k] = grid[j], grid[k], grid[i]
print(grid)
i, j, k = 0, 3, 3
grid[i], grid[j], grid[k] = grid[j], grid[k], grid[i]
print(grid)
i, j, k = 2, 2, 2
grid[i], grid[j], grid[k] = grid[j], grid[k], grid[i]
print(grid)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, R"([[3], [], [1, 2], [4, 5, 6]]
[[1, 2], [3], [], [4, 5, 6]]
[[3], [4, 5, 6], [], [1, 2]]
[[1, 2], [7], [3], [4, 5, 6]]
[[1, 2], [4, 5, 6], [3], [7]]
[[7], [4, 5, 6], [3], [1, 2]]
[[7], [4, 5, 6], [3], [1, 2]]
)");
}

// Variables, looks and parameters among the rows, and a number beside them.
TEST(aCircleMixesRowsAndVariables) {
    const ProgramRun run = buildAndRun("circleMixed", R"(grid := [[1], [2, 2], [3]]
row := [7, 8]
row, grid[0], grid[2] = grid[0], grid[2], row
row.append(9)
print(grid, row)
first := mut grid[0]
first, row, grid[1] = row, grid[1], first
print(first, grid, row)
n := 0
grid[0], n, grid[1], grid[2] = grid[2], grid[0].len(), grid[0], grid[1]
print(grid, n)
empty := []
other := []
empty, other, grid[0] = other, grid[0], empty
print(grid, empty, other)
turned(mut a: List[i64], mut b: List[i64], mut c: List[i64]) :=
    a, b, c = b, c, a
mine, yours, theirs := [1], [2, 2], [3, 3, 3]
turned(mine, yours, theirs)
print(mine, yours, theirs)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, R"([[3], [2, 2], [7, 8]] [1, 9]
[1, 9] [[1, 9], [3], [7, 8]] [2, 2]
[[7, 8], [1, 9], [3]] 2
[[], [1, 9], [3]] [] [7, 8]
[2, 2] [3, 3, 3] [1]
)");
}

TEST(structsAndFieldsTradeInACircle) {
    const std::string output = outputAtEveryLimit("circleStructs", R"(Ship := struct
    id: i64
    points: List[i64]
ships := [Ship(1, [1]), Ship(2, [2, 2]), Ship(3, [])]
own := Ship(4, [4])
ships[0], ships[1], ships[2] = ships[2], ships[0], ships[1]
print(ships[0], ships[1], ships[2])
own, ships[0], ships[2] = ships[2], own, ships[0]
print(own, ships[0], ships[1], ships[2])
ships[0].points, own.points, ships[1].points = own.points, ships[1].points, ships[0].points
print(own, ships[0], ships[1], ships[2])
)");
    CHECK_EQUAL(output, R"(Ship(id = 3, points = []) Ship(id = 1, points = [1]) Ship(id = 2, points = [2, 2])
Ship(id = 2, points = [2, 2]) Ship(id = 4, points = [4]) Ship(id = 1, points = [1]) Ship(id = 3, points = [])
Ship(id = 2, points = [1]) Ship(id = 4, points = [2, 2]) Ship(id = 1, points = [4]) Ship(id = 3, points = [])
)");
}

// Numbers would leave one row twice and another nowhere, so the program stops (the user's rule).
TEST(aTradeStopsWhereNumbersWouldDiffer) {
    const std::string start = "grid := [[1], [2], [3]]\n";
    const ProgramRun circle = buildAndRun("circleMeets", start + R"(i, j, k := 0, 1, 0
grid[i], grid[j], grid[k] = grid[j], grid[k], grid[i]
print(grid)
)");
    CHECK_EQUAL(circle.exitCode, runtimeErrorExitCode);
    CHECK_EQUAL(circle.output, "");
    CHECK(circle.errors.starts_with(runtimeError("`grid[i]` and `grid[k]` are the same element", 3, 19)));
    // Two trades on one line.
    const ProgramRun pairs = buildAndRun("pairsMeet", start + R"(i, j, k, m := 0, 1, 0, 2
grid[i], grid[j], grid[k], grid[m] = grid[j], grid[i], grid[m], grid[k]
print(grid)
)");
    CHECK_EQUAL(pairs.exitCode, runtimeErrorExitCode);
    CHECK_EQUAL(pairs.output, "");
    CHECK(pairs.errors.starts_with(runtimeError("`grid[i]` and `grid[k]` are the same element", 3, 19)));
    // Four places found to be two, as in a swap.
    const ProgramRun twice = buildAndRun("circleTwice", start + R"(i, j, k, m := 0, 1, 0, 1
grid[i], grid[j], grid[k], grid[m] = grid[j], grid[k], grid[m], grid[i]
print(grid)
)");
    CHECK_EQUAL(twice.errors, "");
    CHECK_EQUAL(twice.output, "[[2], [1], [3]]\n");
}

// A loop's row is the second of the circle, then the third.
TEST(aTradeStopsWhereALookMeetsAnother) {
    const ProgramRun run = buildAndRun("looksMeet", R"(grid := [[1], [2], [3]]
for row in mut grid do
    row, grid[1], grid[2] = grid[1], grid[2], row
    print(grid)
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK_EQUAL(run.output, "[[2], [3], [1]]\n[[2], [1], [3]]\n");
    CHECK(run.errors.starts_with(runtimeError("`row` and `grid[2]` are the same place", 3, 19)));
}

// A new list written where a trade lands later on the line would be lost for numbers, and outlive the trade for lists
// (the user's rule, docs/design/tuples.md); one written after the trade stays for both.
TEST(aNewListMeetingALaterTradeStops) {
    const std::string start = "grid := [[1], [2], [3]]\ni, j, k := 0, 1, 0\n";
    const ProgramRun before = buildAndRun("givenBefore", start + R"(grid[k], grid[i], grid[j] = [5], grid[j], grid[i]
print(grid)
)");
    CHECK_EQUAL(before.exitCode, runtimeErrorExitCode);
    CHECK_EQUAL(before.output, "");
    CHECK(before.errors.starts_with(runtimeError("`grid[k]` and `grid[i]` are the same element", 3, 10)));
    const ProgramRun between = buildAndRun("givenBetween", start + R"(grid[i], grid[k], grid[j] = grid[j], [5], grid[i]
print(grid)
k = 1
grid[i], grid[k], grid[j] = grid[j], [6], grid[i]
print(grid)
)");
    CHECK_EQUAL(between.exitCode, runtimeErrorExitCode);
    CHECK_EQUAL(between.output, "[[5], [1], [3]]\n");
    CHECK(between.errors.starts_with(runtimeError("`grid[k]` and `grid[j]` are the same element", 6, 19)));
    const ProgramRun fine = buildAndRun("givenAfter", start + R"(grid[i], grid[j], grid[k] = grid[j], grid[i], [5]
print(grid)
k = 2
grid[k], grid[i], grid[j] = [6], grid[j], grid[i]
print(grid)
)");
    CHECK_EQUAL(fine.errors, "");
    CHECK_EQUAL(fine.output, "[[5], [1], [3]]\n[[1], [5], [6]]\n");
}

TEST(aNewStructOrFieldMeetingALaterTradeStops) {
    const std::string start = R"(Ship := struct
    id: i64
    points: List[i64]
ships := [Ship(1, [1]), Ship(2, [2])]
i, j, k := 0, 1, 1
)";
    const ProgramRun whole =
        buildAndRun("givenStruct", start + R"(ships[k], ships[i], ships[j] = Ship(3, [3]), ships[j], ships[i]
)");
    CHECK_EQUAL(whole.exitCode, runtimeErrorExitCode);
    CHECK(whole.errors.starts_with(runtimeError("`ships[k]` and `ships[j]` are the same element", 6, 21)));
    const ProgramRun field = buildAndRun("givenField", start + R"(a := mut ships[i]
b := mut ships[j]
ships[k].points, a.points, b.points = [3], b.points, a.points
)");
    CHECK_EQUAL(field.exitCode, runtimeErrorExitCode);
    CHECK(field.errors.starts_with(runtimeError("`ships[k].points` and `b.points` are the same place", 8, 28)));
}

// The structs around the two places are checked once both have changed.
TEST(swapChecksTheStructsAround) {
    const std::string start = R"(Crew := struct
    names: List[i64]
    check names.len() < 3
crews := [Crew([1]), Crew([2, 2])]
)";
    const ProgramRun fine = buildAndRun("swapChecked", start + R"(extra := [3]
crews[0].names, extra = extra, crews[0].names
crews[0].names, crews[1].names = crews[1].names, crews[0].names
print(crews, extra)
)");
    CHECK_EQUAL(fine.errors, "");
    CHECK_EQUAL(fine.output, "[Crew(names = [2, 2]), Crew(names = [3])] [1]\n");
    const ProgramRun broken = buildAndRun("swapCheckFails", start + R"(extra := [3, 3, 3]
crews[0].names, extra = extra, crews[0].names
)");
    CHECK_EQUAL(broken.exitCode, runtimeErrorExitCode);
    CHECK(broken.errors.contains("check"));
}

TEST(swapOutOfRangeStopsTheProgram) {
    const ProgramRun run = buildAndRun("swapRange", R"(grid := [[1], [2]]
i := 2
grid[0], grid[i] = grid[i], grid[0]
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK(run.errors.starts_with(runtimeError("index 2 is out of range for a list of length 2", 3, 14)));
}
