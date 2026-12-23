#include "test.h"

#include "build_helpers.h"

#include <string>

// A type written beside `mut` (docs/design/plain-names.md): `row: List[i64] = mut grid[0]` is what `row := mut grid[0]`
// is, the element or field itself; `part: slice List[i64] = mut u[1 .. 3]` is a slice, a whole list named so too. Every
// program runs on a checked heap. Messages: tests/messages/check/fail_typed_looks.car, fail_typed_slices.car.

namespace {

const std::string ships = R"(Ship := struct
    fuel: f64
    crew: List[i64] = []

Point := struct
    x: f64
    y: f64

)";

} // namespace

TEST(aTypedLookChangesItsPlace) {
    CHECK_EQUAL(outputAtEveryLimit("typedLook", ships + R"(grid := [[1, 2], [3, 4]]
row: List[i64] = mut grid[0]
row.append(9)
row[0] = 7
print(grid)
xs := [1, 2]
n: i64 = mut xs[last]
n += 5
copied: i64 = xs[0]
copied += 5
print(xs, copied)
points := [Point(1, 2), Point(3, 4)]
p: Point = mut points[1]
p.x *= 10
x: f64 = mut points[0].x
x = 8
print(points)
ship := Ship(5, [1])
crew: List[i64] = mut ship.crew
crew.append(2)
fleet := [ship.copy()]
first: Ship = mut fleet[0]
first.fuel = 6
first.crew.append(3)
print(ship, fleet)
)"),
                R"([[7, 2, 9], [3, 4]]
[1, 7] 6
[Point(x = 8.0, y = 2.0), Point(x = 30.0, y = 4.0)]
Ship(fuel = 5.0, crew = [1, 2]) [Ship(fuel = 6.0, crew = [1, 2, 3])]
)");
}

// What a call gives back to change, its body or its first line saying so.
TEST(aTypedLookNamesWhatACallGaveBack) {
    CHECK_EQUAL(outputAtEveryLimit("typedLookGiven", ships + R"(row(mut grid: List[List[i64]], i: i64) := grid[i]
written(mut grid: List[List[i64]], i: i64) -> mut List[i64] := grid[i]
pick(mut fleet: List[Ship], i: i64) := fleet[i]
cell(mut u: List[i64], i: i64) := u[i]
change[T](mut xs: List[T], new: T) :=
    one: T = mut xs[0]
    one = new
grid := [[1], [2]]
a: List[i64] = mut row(grid, 0)
a.append(5)
b: List[i64] = mut written(grid, 1)
b.append(6)
fleet := [Ship(1), Ship(2)]
s: Ship = mut pick(fleet, 1)
s.fuel = 9
u := [1, 2]
c: i64 = mut cell(u, 1)
c = 8
change(u, 4)
print(grid, fleet[1].fuel, u)
)"),
                "[[1, 5], [2, 6]] 9.0 [4, 8]\n");
}

// On each side of an `if` on one line, and in each branch of a long one.
TEST(aTypedLookIsPickedByAnIf) {
    CHECK_EQUAL(outputAtEveryLimit("typedLookPicked", R"(cell(mut u: List[i64], i: i64) := u[i]
grid := [[1], [2]]
xs := [1.5, 2.5]
u := [1, 2]
for n in 0 ..< 2 do
    row: List[i64] = if n == 0 then mut grid[0] else mut grid[1]
    row.append(n)
    if n == 0 then
        x: f64 = mut xs[0]
    else
        x: f64 = mut xs[1]
    x *= 2
    c: i64 = if n == 0 then mut cell(u, 0) else mut u[1]
    c += 10
print(grid, xs, u)
)"),
                "[[1, 0], [2, 1]] [3.0, 5.0] [11, 12]\n");
}

// The type written is the first to say what an empty struct holds.
TEST(aTypedLookSettlesAWaitingStruct) {
    CHECK_EQUAL(outputAtEveryLimit("typedLookWaits", R"(Stack[T] := struct
    items: List[T] = []
small: u8 = 200
s := Stack()
items: List[u8] = mut s.items
items.append(small)
items.append(3)
print(s)
)"),
                "Stack(items = [200, 3])\n");
}

// What `part := mut u[1 .. 3]` and `row := mut grid[1][0 ..]` do.
TEST(aTypedSliceChangesItsList) {
    CHECK_EQUAL(outputAtEveryLimit("typedSlice", ships + R"(double(mut xs: slice List[i64]) :=
    for x in mut xs do x *= 2
u := [10, 20, 30, 40, 50]
part: slice List[i64] = mut u[1 .. 3]
part[0] = 99
print(part, u)
part = [7, 8, 9]
print(u)
part = 0
inner: slice List[i64] = mut part[1 ..]
inner[0] = 4
print(part, u)
grid := [[1, 2], [3, 4]]
row: slice List[i64] = mut grid[1]
row = [8, 9]
row[0] += 1
double(row)
print(row, len(row), grid)
rows: slice List[List[i64]] = mut grid[0 .. 0]
rows[0].append(5)
print(grid)
fleet := [Ship(1, [3, 4]), Ship(2, [5])]
crew: slice List[i64] = mut fleet[0].crew
crew[last] = 6
all: slice List[Ship] = mut fleet[0 ..]
all[1].crew.append(7)
print(fleet)
grid[0], grid[1] = grid[1], grid[0]
one: slice List[i64] = mut grid[0]
other: slice List[i64] = mut grid[1]
one[0], other[0] = other[0], one[0]
print(grid)
)"),
                R"([99, 30, 40] [10, 99, 30, 40, 50]
[10, 7, 8, 9, 50]
[0, 4, 0] [10, 0, 4, 0, 50]
[18, 18] 2 [[1, 2], [18, 18]]
[[1, 2, 5], [18, 18]]
[Ship(fuel = 1.0, crew = [3, 6]), Ship(fuel = 2.0, crew = [5, 7])]
[[1, 18], [18, 2, 5]]
)");
}

// A slice, a whole list or either given back; an `if` with a slice on one side and a whole list on the other, which
// `=` overwrites; a round of a loop, a blank, and an empty struct's list.
TEST(aTypedSliceNamesAnyList) {
    CHECK_EQUAL(outputAtEveryLimit("typedSliceAny", R"(middle(mut u: List[i64]) := u[1 .. 2]
row(mut grid: List[List[i64]], i: i64) := grid[i]
written(mut grid: List[List[i64]], i: i64) -> mut List[i64] := grid[i]
either(mut u: List[i64], all: bool) :=
    if all then
        return u
    return u[0 .. 1]
change[T](mut xs: List[T], new: T) :=
    first: slice List[T] = mut xs[0 .. 0]
    first[0] = new
overwrite(mut grid: List[List[i64]], i: i64) :=
    into: slice List[i64] = mut grid[i]
    into = [i, i]
Stack[T] := struct
    items: List[T] = []
u := [1, 2, 3]
grid := [[1, 2], [3, 4], [5, 6]]
a: slice List[i64] = mut middle(u)
a = [7, 8]
b: slice List[i64] = mut row(grid, 0)
b = [9, 9]
c: slice List[i64] = mut written(grid, 1)
c[0] = 5
print(u, grid)
for all in [true, false] do
    d: slice List[i64] = mut either(u, all)
    d[0] += 1
    d = if all then [4, 5, 6] else [0, 0]
    print(u)
for n in 0 ..< 2 do
    picked: slice List[i64] = if n == 0 then mut u[0 .. 1] else mut grid[2]
    picked = [n + 1, n + 2]
    picked[0] *= 10
    if n == 0 then
        long: slice List[i64] = mut grid[0]
    else
        long: slice List[i64] = mut u[1 .. 2]
    long = 3
print(u, grid)
change(u, 6)
overwrite(grid, 1)
print(u, grid)
small: u8 = 200
s := Stack()
items: slice List[u8] = mut s.items
print(len(items))
s.items.append(small)
print(s)
)"),
                R"([1, 7, 8] [[9, 9], [5, 4], [5, 6]]
[4, 5, 6]
[0, 0, 6]
[10, 3, 3] [[3, 3], [5, 4], [20, 3]]
[6, 3, 3] [[3, 3], [1, 1], [20, 3]]
0
Stack(items = [200])
)");
}

// `=` never replaces the whole list named so, on either side of an `if`: another length stops the program.
TEST(aTypedSliceKeepsItsLength) {
    const std::string told = std::string("error at run time: the slice holds 3 elements, but the list written in ") +
                             "has 2\n --> program.car:3:5\n";
    const std::string grid = "grid := [[1, 2], [3, 4, 5]]\n";
    CHECK_EQUAL(buildAndRun("typedSliceLength", grid + R"(row: slice List[i64] = mut grid[len(grid) - 1]
row = [7, 8]
)")
                    .errors,
                told);
    CHECK_EQUAL(buildAndRun("typedSlicePickLength",
                            grid + R"(row: slice List[i64] = if len(grid) == 1 then mut grid[0][0 .. 1] else mut grid[1]
row = [7, 8]
)")
                    .errors,
                told);
}

// A struct with a check around it, a method, a function calling itself, and what a function's type asks for.
TEST(aTypedSliceMeetsTheOldRules) {
    CHECK_EQUAL(outputAtEveryLimit("typedSliceOld", R"(Path := struct
    points: List[i64]
    check points[0] >= 0
    fill(mut self, n: i64) :=
        all: slice List[i64] = mut self.points
        all = n
        all[last] += 1
halve(mut xs: slice List[i64], n: i64) :=
    if len(xs) < 2 then
        return
    rest: slice List[i64] = mut xs[1 ..]
    rest[0] += n
    halve(rest, n * 2)
eachRow(f: mut slice List[i64] -> nothing, mut grid: List[List[i64]]) :=
    for i in 0 ..< len(grid) do
        row: slice List[i64] = mut grid[i]
        f(row)
set(mut xs: slice List[i64]) := xs[0] = 7
back(mut grid: List[List[i64]]) -> mut slice List[i64] :=
    row: slice List[i64] = mut grid[1]
    return row
path := Path([1, 2, 3])
path.fill(4)
points: slice List[i64] = mut path.points
points[1] = 9
print(path)
halve(points, 1)
print(path)
grid := [[1, 2], [3, 4]]
eachRow(set, grid)
back(grid)[1] = 5
print(grid)
own := points.copy()
own.append(1)
print(own, points)
)"),
                R"(Path(points = [4, 9, 5])
Path(points = [4, 10, 7])
[[7, 2], [7, 5]]
[4, 10, 7, 1] [4, 10, 7]
)");
    CHECK_EQUAL(buildAndRun("typedSliceCheck", R"(Path := struct
    points: List[i64]
    check points[0] >= 0
path := Path([1, 2])
points: slice List[i64] = mut path.points
points[0] = -1
)")
                    .errors.starts_with("error at run time"),
                true);
}

// `row: look List[i64] = grid[0]` is what `row := grid[0]` is: it only reads. A struct, a tuple, a slice, a part of a
// look, and what a function gives back to look at.
TEST(aTypedNameSaysItOnlyLooks) {
    CHECK_EQUAL(outputAtEveryLimit("typedOnlyLooks",
                                   ships + R"(longest(a: List[i64], b: List[i64]) := if len(a) > len(b) then a else b
orNew(a: List[i64], n: i64) -> look List[i64] := if n > 0 then a else [n]
middle(u: List[i64]) := u[1 .. 2]
grid := [[1, 2], [3]]
row: look List[i64] = grid[0]
print(row, row[1], len(row))
fleet := [Ship(1, [4, 5]), Ship(2)]
s: look Ship = fleet[0]
crew: look List[i64] = s.crew
print(s.fuel, crew)
pairs := [(1, [6])]
pair: look (i64, List[i64]) = pairs[0]
print(pair)
u := [1, 2, 3, 4]
part: look List[i64] = u[1 .. 3]
inner: look List[i64] = part[1 ..]
print(part, inner)
best: look List[i64] = longest(grid[0], grid[1])
kept: look List[i64] = orNew(u, 0)
two: look List[i64] = middle(u)
print(best, kept, two)
own: List[i64] = grid[0].copy()
own.append(9)
fresh: List[i64] = [longest(u, own)[0], 7]
fresh.append(8)
print(own, fresh, grid)
for i in 0 ..< 2 do
    each: look List[i64] = grid[i]
    print(each)
)"),
                R"([1, 2] 2 2
1.0 [4, 5]
(1, [6])
[2, 3, 4] [3, 4]
[1, 2] [0] [2, 3]
[1, 2, 9] [1, 7, 8] [[1, 2], [3]]
[1, 2]
[3]
)");
}

// On one line, one side only looking is enough: the name only reads. In a long `if` each branch says its own.
TEST(aTypedLookOnlyReadsWhatAnIfPicked) {
    CHECK_EQUAL(outputAtEveryLimit("typedOnlyLooksPicked", R"(grid := [[1, 2], [3]]
u := [4, 5, 6]
for n in 0 ..< 3 do
    row: look List[i64] = if n == 0 then grid[0] else grid[1]
    mixed: look List[i64] = if n == 0 then [7] else if n == 1 then grid[1] else u[0 .. 1]
    live: look List[i64] = if n == 0 then mut grid[0] else grid[1]
    slices: look List[i64] = if n == 0 then mut u[0 .. 0] else u[1 .. 2]
    half: look List[i64] = if n == 0 then mut grid[0] else [8]
    own: List[i64] = if n == 0 then grid[0].copy() else [9]
    own.append(n)
    if n == 1 then
        long: look List[i64] = grid[0]
    else
        long: List[i64] = [n]
    print(row, mixed, live, slices, half, own, long)
)"),
                R"([1, 2] [7] [1, 2] [4] [1, 2] [1, 2, 0] [0]
[3] [3] [3] [5, 6] [8] [9, 1] [1, 2]
[3] [4, 5] [3] [5, 6] [8] [9, 2] [2]
)");
}

// `look T` looks at a big value and copies a small one, as `-> look T` does; a method's own, and a struct's blank.
TEST(aTypedLookInAnyType) {
    CHECK_EQUAL(outputAtEveryLimit("typedOnlyLooksBlank", R"(Stack[T] := struct
    items: List[T] = []
    top(self) :=
        x: look T = self.items[last]
        print(x)
        all: look List[T] = self.items
        return len(all)
first[T](xs: List[T], c: bool) :=
    x: look T = xs[0]
    rest: look List[T] = xs[1 ..]
    picked: look T = if c then xs[0] else xs[last]
    print(x, rest, picked)
small[T](xs: List[T]) :=
    x: T = xs[0]
    print(x)
never[T](xs: List[T]) :=
    x: look T = xs[0]
    y: look List[T] = xs[0 .. 0]
    print(x, y)
walk(rows: List[List[i64]], i: i64) :=
    if i == len(rows) then
        return
    row: look List[i64] = rows[i]
    print(row)
    walk(rows, i + 1)
first([1, 2], false)
first([[1], [2, 3]], false)
small([4, 5])
print(Stack([1, 2]).top(), Stack([[1], [2]]).top())
walk([[5], [6]], 0)
wide: u8 = 200
s := Stack()
items: look List[u8] = s.items
print(len(items))
s.items.append(wide)
print(s)
)"),
                R"(1 [2] 2
[1] [[2, 3]] [2, 3]
4
2
[2]
2 2
[5]
[6]
0
Stack(items = [200])
)");
}
