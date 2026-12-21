#include "test.h"

#include "build_helpers.h"

#include <string>
#include <utility>
#include <vector>

// A whole list a function gives back, `row(grid, 1)[0] = 99` (docs/design/returned-lists.md): given `mut grid`, it
// changes `grid`, its size too. Every program runs on a checked heap. Messages:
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

// Its size too, `row(grid, 1).append(5)`, and the row replaced, `= [9, 8, 7]`: in place, by a function, named with
// `mut`, also after the grid's own name grew it.
TEST(aRowGivenBackGrows) {
    CHECK_EQUAL(outputAtEveryLimit("rowGivenBackGrows", R"(row(mut grid: List[List[i64]], i: i64) := grid[i]
grow(mut xs: List[i64], n: i64) := xs.append(n)
replace(mut xs: List[i64], n: i64) := xs = [n]
grid := [[1, 2], [3, 4]]
row(grid, 1).append(5)
print(grid)
for n in 6 .. 20 do row(grid, 1).append(n)
print(len(grid[1]), grid[1][last], grid[0])
row(grid, 1).clear()
row(grid, 1).reserve(4)
row(grid, 1).append(7)
(row(grid, 1)).append(8)
row(grid, 1).shrinkToFit()
print(grid)
row(grid, 0) = [9, 8, 7]
row(grid, 0)[1] = 80
print(grid)
grow(row(grid, 0), 6)
replace(row(grid, 1), 30)
print(grid)
r := mut row(grid, 1)
r.append(31)
grid[1].append(32)
r[0] = 29
print(r, grid)
r = [1]
r.append(2)
grow(r, 3)
print(r, grid)
own := row(grid, 0).copy()
own.append(5)
print(len(own), len(row(grid, 0)))
)"),
                R"([[1, 2], [3, 4, 5]]
18 20 [1, 2]
[[1, 2], [7, 8]]
[[9, 80, 7], [7, 8]]
[[9, 80, 7, 6], [30]]
[29, 31, 32] [[9, 80, 7, 6], [29, 31, 32]]
[1, 2, 3] [[9, 80, 7, 6], [1, 2, 3]]
5 4
)");
}

// However the function reaches it, and inside functions: a field, a method, one of two, a loop's, a name, through
// another call, a default left out, calling itself, picked by an `if`, blanks in its types, a row of rows.
TEST(aRowGivenBackGrowsHoweverItIsReached) {
    CHECK_EQUAL(outputAtEveryLimit("rowGivenBackGrowsReached", R"(Ship := struct
    fuel: i64
    points: List[i64]
    track(mut self) := self.points
    log(mut self, n: i64) := self.track().append(n)
same(mut u: List[i64]) := u
either(mut a: List[i64], mut b: List[i64], first: bool) := if first then a else b
pointsOf(mut fleet: List[Ship], i: i64) := fleet[i].points
found(mut grid: List[List[i64]], above: i64) :=
    for r in mut grid do
        if len(r) > above then return r
    return grid[0]
named(mut grid: List[List[i64]]) :=
    r := mut grid[1]
    return r
row(mut grid: List[List[i64]], i: i64) := grid[i]
again(mut grid: List[List[i64]], i: i64) := row(grid, i)
usual(mut grid: List[List[i64]], i: i64 = 1) := grid[i]
down(mut grid: List[List[i64]], i: i64, n: i64) :=
    if n == 0 then return grid[i]
    return down(grid, i, n - 1)
item[T](mut xs: List[T], i: i64) := xs[i]
change(mut grid: List[List[i64]]) :=
    row(grid, 0).append(50)
    r := mut again(grid, 1)
    r.append(51)
extend(mut u: List[i64]) :=
    same(u).append(60)
    x := mut same(u)
    x.append(61)
u := [1]
v := [2]
same(u).append(10)
either(u, v, false).append(20)
either(u, v, true) = [11, 12]
print(u, v)
extend(v)
print(v)
fleet := [Ship(1, [1]), Ship(2, [2, 3])]
fleet[1].track().append(4)
fleet[0].log(5)
pointsOf(fleet, 1).append(6)
same(fleet[0].points).append(7)
print(fleet)
grid := [[1], [2, 3]]
found(grid, 1).append(4)
named(grid).append(5)
again(grid, 0).append(6)
usual(grid).append(7)
usual(grid, 0).append(8)
down(grid, 0, 3).append(9)
print(grid)
change(grid)
print(grid)
picked := if len(u) > 1 then mut row(grid, 0) else mut grid[1]
picked.append(70)
other := if len(u) > 9 then mut row(grid, 0) else mut same(v)
other.append(71)
print(grid[0], v)
names := [[(1, 0.5)], []]
item(names, 1).append((2, 1.5))
print(len(names[1]), names[1][0][0])
deep := [[[1]], [[2], [3]]]
item(deep, 1).append([4])
item(deep, 0) = [[8], [9]]
item(item(deep, 1), 0).append(5)
print(deep)
)"),
                R"([11, 12] [2, 20]
[2, 20, 60, 61]
[Ship(fuel = 1, points = [1, 5, 7]), Ship(fuel = 2, points = [2, 3, 4, 6])]
[[1, 6, 8, 9], [2, 3, 4, 5, 7]]
[[1, 6, 8, 9, 50], [2, 3, 4, 5, 7, 51]]
[1, 6, 8, 9, 50, 70] [2, 20, 60, 61, 71]
1 2
[[[8], [9]], [[2, 5], [3], [4]]]
)");
}

// The grid lasts until the last change of its row, and each block is freed once.
TEST(aRowGivenBackGrowingKeepsItsGrid) {
    CHECK_EQUAL(outputAtEveryLimit("rowGivenBackGrowsKept", R"(row(mut grid: List[List[i64]], i: i64) := grid[i]
show(mut xs: List[i64]) :=
    other := [7, 7, 7]
    xs.append(other[0])
    print(xs)
run() :=
    grid := [[1], [2]]
    show(row(grid, 1))
    more := [[3], [4]]
    r := mut row(more, 0)
    w := [8, 9]
    r.append(w[0])
    r = [5, w[1]]
    r.append(6)
    return r.copy()
print(run())
)"),
                R"([2, 7]
[5, 9, 6]
)");
}

// Beside another row of its grid, by where the two lie: apart it runs, the same one stops the program.
TEST(aRowGivenBackIsComparedWithTheOthers) {
    const std::string source = R"(row(mut grid: List[List[i64]], i: i64) := grid[i]
join(mut a: List[i64], b: List[i64]) :=
    for x in b do a.append(x)
both(mut a: List[i64], mut b: List[i64]) :=
    a.append(1)
    b.append(2)
grid := [[1], [2, 3]]
r := mut row(grid, 0)
)";
    CHECK_EQUAL(outputAtEveryLimit("rowGivenBackBeside", source + R"(join(r, grid[1])
both(r, grid[1])
both(row(grid, 1), grid[0])
print(grid)
)"),
                "[[1, 2, 3, 1, 2], [2, 3, 2, 1]]\n");
    const std::vector<std::string> stopped = {
        "join(r, grid[0])\n",
        "both(r, grid[0])\n",
        "both(row(grid, 1), grid[1])\n",
    };
    int number = 0;
    for (const std::string& line : stopped) {
        const ProgramRun run = buildAndRun("rowGivenBackMeets" + std::to_string(number++), source + line);
        CHECK_EQUAL(line + std::to_string(run.exitCode), line + std::to_string(runtimeErrorExitCode));
    }
}

// A window given on and back is still a window: written into, its list keeping its size.
TEST(aWindowGivenBackWholeIsWrittenInto) {
    CHECK_EQUAL(outputAtEveryLimit("rowGivenBackWindow", R"(same(mut u: List[i64]) := u
u := [1, 2, 3]
same(u[0 .. 1]) = [7, 8]
same(u[1 .. 2])[1] = 9
same(u[2 .. 2]) = 6
print(u)
)"),
                "[7, 8, 6]\n");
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
replace(mut xs: List[i64], n: i64) := xs = [n]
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
        "pointsOf(fleet, 1) = [3]\n",
        "again(fleet, 1) = [3]\n",
        "usual(fleet) = [3]\n",
        "fleet[1].track() = [3]\n",
        "either(free, fleet[1].points, false) = [3]\n",
        "replace(pointsOf(fleet, 1), 3)\n",
        "r := mut pointsOf(fleet, 1)\nr = [3]\n",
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
