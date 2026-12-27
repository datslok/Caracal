#include "test.h"

#include "build_helpers.h"

#include <string>
#include <utility>
#include <vector>

// `-> mut List[i64]` and `-> mut slice List[i64]`, a function saying in its first line that what it gives back can be
// changed, a slice keeping its size (docs/design/given-back-to-change.md). Every program runs on a checked heap.
// Messages: tests/messages/check/fail_written_mut.car.

// A list grows and is replaced, a slice is written into; by functions and by methods.
TEST(aFunctionSaysItGivesAListToChange) {
    CHECK_EQUAL(outputAtEveryLimit("writtenMut", R"(Ship := struct
    fuel: i64
    points: List[i64]
    track(mut self) -> mut List[i64] := self.points
    start(mut self) -> mut slice List[i64] := self.points[0 .. 0]
row(mut grid: List[List[i64]], i: i64) -> mut List[i64] := grid[i]
middle(mut u: List[i64]) -> mut slice List[i64] := u[1 .. 3]
double(mut xs: slice List[i64]) :=
    for x in mut xs do x *= 2
grid := [[1, 2], [3, 4]]
row(grid, 1)[0] = 30
row(grid, 1).append(5)
print(grid)
row(grid, 0) = [7, 8, 9]
r := mut row(grid, 0)
r.append(10)
double(row(grid, 1))
print(grid)
print(row(grid, 0))
u := [1, 2, 3, 4, 5]
middle(u)[0] = 20
middle(u)[last] += 1
print(u)
middle(u) = [6, 7, 8]
m := mut middle(u)
m[0] = 9
print(u)
print(middle(u))
middle(u) = 0
for x in mut middle(u) do x += 1
double(middle(u))
print(u)
ship := Ship(1, [1, 2])
ship.track().append(3)
ship.start()[0] = 11
print(ship)
own := row(grid, 1).copy()
own.append(1)
print(own.len(), grid[1].len())
)"),
                R"([[1, 2], [30, 4, 5]]
[[7, 8, 9, 10], [60, 8, 10]]
[7, 8, 9, 10]
[1, 20, 3, 5, 5]
[1, 9, 7, 8, 5]
[9, 7, 8]
[1, 2, 2, 2, 5]
Ship(fuel = 1, points = [11, 2, 3])
4 3
)");
}

// The first line is known from the start, so a function changes what a call of itself gives back, or of one further
// down that calls it.
TEST(aWrittenMutIsKnownBeforeTheBody) {
    CHECK_EQUAL(outputAtEveryLimit("writtenMutEarly", R"(down(mut grid: List[List[i64]], n: i64) -> mut List[i64] :=
    if n == 0 then return grid[0]
    down(grid, n - 1).append(n)
    return grid[n]
even(mut a: List[i64], mut b: List[i64], n: i64) -> mut List[i64] :=
    if n == 0 then return a
    odd(a, b, n - 1)[0] += 10
    return odd(a, b, n - 1)
odd(mut a: List[i64], mut b: List[i64], n: i64) -> mut List[i64] :=
    if n == 0 then return b
    return even(a, b, n - 1)
past(mut u: List[i64], n: i64) -> mut slice List[i64] :=
    if n == 0 then return u[0 .. 1]
    past(u, n - 1)[0] += 1
    return past(u, n - 1)
grid := [[1], [2], [3]]
down(grid, 2)[0] = 30
print(grid)
a := [1]
b := [2]
even(a, b, 1).append(5)
print(a, b)
even(a, b, 2)[0] = 7
print(a, b)
u := [0, 0, 0]
past(u, 2)[1] = 9
print(u)
)"),
                R"([[1, 1], [2, 2], [30]]
[1] [12, 5]
[7] [12, 5]
[3, 9, 0]
)");
}

// Beside functions with nothing written, blanks, types and defaults left out, an `if`, a name, a loop; a whole list
// given where the first line says a slice is one.
TEST(aWrittenMutMeetsTheOldRules) {
    CHECK_EQUAL(outputAtEveryLimit("writtenMutMeets",
                                   R"(row(mut grid: List[List[i64]], i: i64) -> mut List[i64] := grid[i]
bare(mut grid, i) := grid[i]
through(mut grid: List[List[i64]], i: i64) -> mut List[i64] := bare(grid, i)
back(mut grid, i) := row(grid, i)
item[T](mut xs: List[List[T]], i: i64) -> mut List[T] := xs[i]
pick(mut a, mut b, first: bool) -> mut List[i64] := if first then a else b
usual(mut grid: List[List[i64]], i: i64 = 1) -> mut List[i64] := grid[i]
tail(mut u: List[i64], start: i64 = 1) -> mut slice List[i64] := u[start ..]
whole(mut u: List[i64]) -> mut slice List[i64] := u
some(mut u: List[i64], all: bool) -> mut slice List[i64] := if all then u else u[1 ..]
named(mut u: List[i64]) -> mut slice List[i64] :=
    part := mut u[0 .. 1]
    part[0] += 1
    return part
found(mut grid: List[List[i64]], above: i64) -> mut List[i64] :=
    for r in mut grid do
        if r.len() > above then return r
    return grid[0]
inner(mut u: List[i64]) -> mut slice List[i64] := tail(u)[1 ..]
rows(mut grid: List[List[i64]]) -> mut slice List[List[i64]] := grid[1 ..]
grid := [[1], [2, 3]]
through(grid, 0).append(4)
back(grid, 1).append(5)
item(grid, 0) = [6, 7]
usual(grid).append(8)
usual(grid, 0)[0] = 9
found(grid, 2).append(10)
print(grid)
rows(grid)[0].append(11)
rows(grid)[0][0] = 12
print(grid)
u := [1, 2, 3]
v := [4, 5, 6]
pick(u, v, false).append(7)
pick(u, v, true) = [8, 9, 10]
print(u, v)
tail(u)[0] = 20
tail(u, 2)[0] = 30
whole(v)[0] = 40
print(u, v)
whole(v) = [1, 2, 3, 4]
some(v, true)[0] = 50
some(v, false)[0] = 60
named(u)[1] = 70
inner(v)[0] = 80
print(u, v)
picked := if u.len() > 1 then mut row(grid, 0) else mut grid[1]
picked.append(90)
rowOf := row
rowOf(grid, 0).append(91)
print(grid[0])
names := [[0.5]]
item(names, 0).append(1.5)
print(names)
)"),
                R"([[9, 7], [2, 3, 5, 8, 10]]
[[9, 7], [12, 3, 5, 8, 10, 11]]
[8, 9, 10] [4, 5, 6, 7]
[8, 20, 30] [40, 5, 6, 7]
[9, 70, 30] [50, 60, 80, 4]
[9, 7, 90, 91]
[[0.5, 1.5]]
)");
}

// The structs with checks around what is given back are checked after a change, also ones only the function knows, and
// where the first line allows more than one.
TEST(aStructAroundAWrittenMutIsChecked) {
    const std::string source = R"(Ship := struct
    points: List[i64]
    least: i64
    check points[0] > least
    track(mut self) -> mut List[i64] := self.points
    start(mut self) -> mut slice List[i64] := self.points[0 .. 0]
pointsOf(mut fleet: List[Ship], i: i64) -> mut List[i64] := fleet[i].points
head(mut fleet: List[Ship], i: i64) -> mut slice List[i64] := fleet[i].points[0 .. 0]
down(mut fleet: List[Ship], i: i64, n: i64) -> mut List[i64] :=
    if n == 0 then return fleet[i].points
    down(fleet, i, n - 1)[1] += 1
    return down(fleet, i, n - 1)
either(mut u: List[i64], mut fleet: List[Ship], first: bool) -> mut List[i64] := if first then u else fleet[1].points
fill(mut xs: List[i64], n: i64) :=
    for x in mut xs do x = n
fleet := [Ship([1, 2], 0), Ship([10, 20], 5)]
u := [1, 2]
)";
    const std::vector<std::string> stopped = {
        "fleet[1].track()[0] = 3\n",       "fleet[1].track() = [3]\n",   "fleet[1].start()[0] = 3\n",
        "pointsOf(fleet, 1)[0] = 3\n",     "pointsOf(fleet, 1) = [3]\n", "r := mut pointsOf(fleet, 1)\nr[0] = 3\n",
        "fill(pointsOf(fleet, 1), 3)\n",   "head(fleet, 1)[0] = 3\n",    "head(fleet, 1) = 3\n",
        "down(fleet, 1, 2)[0] = 3\n",      "down(fleet, 1, 2) = [3]\n",  "either(u, fleet, false)[0] = 3\n",
        "either(u, fleet, false) = [3]\n",
    };
    int number = 0;
    for (const std::string& line : stopped) {
        const ProgramRun run =
            buildAndRun("writtenMutChecked" + std::to_string(number++), source + line + "print(fleet, u)\n");
        CHECK_EQUAL(line + std::to_string(run.exitCode), line + std::to_string(runtimeErrorExitCode));
        CHECK(run.errors.contains("check failed: points[0] > least"));
    }
    CHECK_EQUAL(outputAtEveryLimit("writtenMutCheckedFine", source + R"(pointsOf(fleet, 1)[0] = 6
head(fleet, 0)[0] = 3
down(fleet, 0, 2).append(4)
either(u, fleet, true) = [0]
either(u, fleet, false).append(7)
print(fleet, u)
)"),
                "[Ship(points = [3, 5, 4], least = 0), Ship(points = [6, 20, 7], least = 5)] [0]\n");
}
