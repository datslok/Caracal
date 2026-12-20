#include "test.h"

#include "build_helpers.h"

#include <string>
#include <utility>
#include <vector>

// A whole list a function gives back, `row(grid, 1)[0] = 99` (docs/design/returned-lists.md): given `mut grid`, its
// elements change `grid`. Every program runs on a checked heap. Messages:
// tests/messages/check/fail_rows_given_back.car.

// Its elements, in place, named with `mut`, looped over, by a function, through a window of it; another row untouched.
TEST(aRowGivenBackChangesItsGrid) {
    CHECK_EQUAL(outputAtEveryLimit("rowGivenBack", R"(row(mut grid: List[List[i64]], i: i64) := grid[i]
double(mut xs: List[i64]) :=
    for x in mut xs do x *= 2
grid := [[1, 2], [3, 4, 5]]
row(grid, 1)[0] = 99
row(grid, 1)[last] += 1
print(grid[0], grid[1])
r := mut row(grid, 0)
r[0] = 7
grid[0][1] = 8
print(r, grid[0])
for x in mut row(grid, 0) do x += 1
double(row(grid, 1))
print(grid[0], grid[1])
row(grid, 1)[1 ..] = [0, 5]
row(grid, 1)[0 .. 0][0] = 4
print(grid[1])
own := row(grid, 1).copy()
own.append(6)
print(len(own), len(grid[1]))
print(row(grid, 0))
addTo(mut a: List[i64], b: List[i64]) := a[0] += b[0]
low := mut row(grid, 0)
addTo(low, grid[1])
print(grid[0])
)"),
                R"([1, 2] [99, 4, 6]
[7, 8] [7, 8]
[8, 9] [198, 8, 12]
[4, 0, 5]
4 3
[8, 9]
[12, 9]
)");
}

// However the function reaches it: the list itself, a field, one of two, by a loop, through another call, calling
// itself, a method; a whole list on one path and a window on another; rows that hold lists, which may grow.
TEST(aRowGivenBackHoweverItIsReached) {
    CHECK_EQUAL(outputAtEveryLimit("rowGivenBackReached", R"(Ship := struct
    fuel: i64
    points: List[i64]
    track(mut self) := self.points
same(mut u: List[i64]) := u
either(mut a: List[i64], mut b: List[i64], first: bool) := if first then a else b
pointsOf(mut fleet: List[Ship], i: i64) := fleet[i].points
found(mut grid: List[List[i64]], above: i64) :=
    for r in mut grid do
        if r[0] > above then return r
    return grid[0]
row(mut grid: List[List[i64]], i: i64) := grid[i]
again(mut grid: List[List[i64]], i: i64) := row(grid, i)
down(mut grid: List[List[i64]], i: i64, n: i64) :=
    if n == 0 then return grid[i]
    return down(grid, i, n - 1)
some(mut u: List[i64], all: bool) := if all then u else u[1 ..]
inner(mut deep: List[List[List[i64]]], i: i64) := deep[i]
u := [1, 2, 3]
v := [4, 5]
same(u)[0] = 10
either(u, v, false)[1] = 50
some(u, true)[1] = 20
some(u, false)[1] = 30
print(u, v)
fleet := [Ship(1, [1]), Ship(2, [2, 3])]
fleet[1].track()[0] = 22
pointsOf(fleet, 1)[1] = 33
print(fleet[0].points, fleet[1].points)
grid := [[1, 2], [3, 4]]
found(grid, 2)[0] = 30
again(grid, 0)[1] = 20
down(grid, 1, 3)[1] = 40
print(grid)
picked := if len(u) > 2 then mut row(grid, 0) else mut same(v)
picked[0] = 11
print(grid[0], v)
deep := [[[1]], [[2], [3]]]
inner(deep, 1)[0].append(4)
inner(deep, 1)[1] = [5, 6]
print(deep[0], deep[1])
)"),
                R"([10, 20, 30] [4, 50]
[1] [22, 33]
[[1, 20], [30, 40]]
[11, 20] [4, 50]
[[1]] [[2, 4], [5, 6]]
)");
}

// The structs with checks around the row are checked after a change, also one only the function knows.
TEST(aStructAroundARowGivenBackIsChecked) {
    const std::string source = R"(Ship := struct
    points: List[i64]
    least: i64
    check points[0] > least
    track(mut self) := self.points
pointsOf(mut fleet: List[Ship], i: i64) := fleet[i].points
again(mut fleet: List[Ship], i: i64) := pointsOf(fleet, i)
usual(mut fleet: List[Ship], i: i64 = 1) := fleet[i].points
either(mut a: List[i64], mut b: List[i64], first: bool) := if first then a else b
fill(mut xs: List[i64], n: i64) :=
    for x in mut xs do x = n
fleet := [Ship([1, 2], 0), Ship([10, 20], 5)]
free := [0]
)";
    const std::vector<std::string> stopped = {
        "pointsOf(fleet, 1)[0] = 3\n",
        "again(fleet, 1)[0] = 3\n",
        "usual(fleet)[0] = 3\n",
        "fleet[1].track()[0] = 3\n",
        "either(free, fleet[1].points, false)[0] = 3\n",
        "fill(pointsOf(fleet, 1), 3)\n",
        "r := mut pointsOf(fleet, 1)\nr[0] = 3\n",
        "for x in mut pointsOf(fleet, 1) do x = 3\n",
    };
    int number = 0;
    for (const std::string& line : stopped) {
        const ProgramRun run = buildAndRun("rowGivenBackCheck" + std::to_string(number++), source + line);
        CHECK_EQUAL(line + std::to_string(run.exitCode), line + std::to_string(runtimeErrorExitCode));
        CHECK(run.errors.contains("check failed: points[0] > least"));
    }
    CHECK_EQUAL(outputAtEveryLimit("rowGivenBackChecked", source + R"(pointsOf(fleet, 0)[0] = 3
either(free, fleet[1].points, true)[0] = 3
print(fleet[0].points, free)
)"),
                "[3, 2] [3]\n");
}
