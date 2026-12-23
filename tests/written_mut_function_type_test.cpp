#include "test.h"

#include "build_helpers.h"

// `f: mut List[i64] -> mut List[i64]`, `-> mut slice List[i64]` and `-> mut i64`: what a function given as a value
// gives back can be changed by the one it is given to (docs/design/given-back-to-change.md). Every program runs on a
// checked heap. Messages: tests/messages/check/fail_written_mut_function_type.car.

// Functions saying it, or not, unnamed too; changed in place, grown, replaced, named with `mut`, given on and given
// back.
TEST(aFunctionsTypeSaysItGivesAListToChange) {
    CHECK_EQUAL(
        outputAtEveryLimit("functionTypeMut", R"(row(mut grid: List[List[i64]], i: i64) -> mut List[i64] := grid[i]
unsaid(mut grid: List[List[i64]], i: i64) := grid[i]
loose(mut grid, i) := grid[i]
grow(mut xs: List[i64], n: i64) := xs.append(n)
change(f: (mut List[List[i64]], i64) -> mut List[i64], mut g: List[List[i64]], i: i64) :=
    f(g, i)[0] = 9
    f(g, i)[0] += 1
    f(g, i).append(5)
    grow(f(g, i), 6)
    r := mut f(g, i)
    r.append(7)
    r[1] = 20
    n := len(r)
    for x in mut f(g, i) do x += 1
    f(g, i)[0 .. 0] = [0]
    print(f(g, i), n)
replace(f: (mut List[List[i64]], i64) -> mut List[i64], mut g: List[List[i64]]) := f(g, 0) = [1, 2, 3]
written(f: (mut List[List[i64]], i64) -> mut List[i64], mut g: List[List[i64]]) -> mut List[i64] := f(g, 0)
left(f: (mut List[List[i64]], i64) -> mut List[i64], mut g: List[List[i64]]) := f(g, 0)
handOn(f: (mut List[List[i64]], i64) -> mut List[i64], mut g: List[List[i64]]) := replace(f, g)
rec(f: (mut List[List[i64]], i64) -> mut List[i64], mut g: List[List[i64]], n: i64) -> mut List[i64] :=
    if n == 0 then return f(g, 0)
    rec(f, g, n - 1).append(n)
    return f(g, 1)

grid := [[1, 1], [2, 2]]
change(row, grid, 1)
change(unsaid, grid, 0)
print(grid)
others := [[3, 3], [4, 4]]
change(loose, others, 1)
change((g, i) => g[i], others, 0)
print(others)
replace(row, grid)
handOn((g, i) => g[i], others)
written(unsaid, grid).append(6)
left(loose, others).append(7)
print(grid[0], others[0])
rec(row, grid, 2).append(8)
print(grid)
)"),
        R"([0, 21, 6, 7, 8] 5
[0, 21, 6, 7, 8] 5
[[0, 21, 6, 7, 8], [0, 21, 6, 7, 8]]
[0, 21, 6, 7, 8] 5
[0, 21, 6, 7, 8] 5
[[0, 21, 6, 7, 8], [0, 21, 6, 7, 8]]
[1, 2, 3, 6] [1, 2, 3, 7]
[[1, 2, 3, 6, 1], [0, 21, 6, 7, 8, 2, 8]]
)");
}

// A slice asked for: functions giving one, a whole list, or either.
TEST(aFunctionsTypeSaysItGivesASliceToChange) {
    CHECK_EQUAL(
        outputAtEveryLimit("functionTypeMutSlice", R"(middle(mut u: List[i64]) -> mut slice List[i64] := u[1 .. 2]
unsaid(mut u: List[i64]) := u[1 .. 2]
whole(mut u: List[i64]) -> mut List[i64] := u
either(mut u: List[i64]) := if len(u) == 2 then u else u[1 .. 2]
double(mut xs) :=
    for x in mut xs do x *= 2
change(f: mut List[i64] -> mut slice List[i64], mut u: List[i64]) :=
    f(u)[0] = 7
    double(f(u))
    m := mut f(u)
    m[last] += 1
    n := len(m)
    f(u)[0 .. 0] = 5
    print(f(u), n)
    f(u)[1 ..] = [30]
written(f: mut List[i64] -> mut slice List[i64], mut u: List[i64]) -> mut slice List[i64] := f(u)
handOn(f: mut List[i64] -> mut List[i64], mut u: List[i64]) := change(f, u)

a := [1, 2, 3, 4]
b := [1, 2, 3, 4]
c := [1, 2]
d := [1, 2, 3, 4]
e := [1, 2]
h := [1, 2, 3, 4]
change(middle, a)
change(unsaid, b)
change(whole, c)
change(either, d)
change(either, e)
change(u => u[1 .. 2], h)
print(a, b, c, d, e, h)
written(middle, a)[0] = 8
written(whole, c)[0] = 8
handOn(whole, e)
print(a, c, e)
)"),
        R"([5, 7] 2
[5, 7] 2
[5, 5] 2
[5, 7] 2
[5, 5] 2
[5, 7] 2
[1, 5, 30, 4] [1, 5, 30, 4] [5, 30] [1, 5, 30, 4] [5, 30] [1, 5, 30, 4]
[5, 61] 2
[1, 8, 30, 4] [8, 30] [5, 30]
)");
}

// Numbers, structs with lists and without, and blanks, settled by what the function gives too.
TEST(aFunctionsTypeSaysItGivesANumberOrAStructToChange) {
    CHECK_EQUAL(outputAtEveryLimit("functionTypeMutNumber", R"(P := struct
    x: i64
    y: i64
    move(mut self, n: i64) := self.x += n
Ship := struct
    fuel: i64
    points: List[i64]
cell(mut u: List[i64], i: i64) -> mut i64 := u[i]
unsaid(mut u: List[i64], i: i64) := u[i]
item[T](mut xs: List[T], i: i64) -> mut T := xs[i]
put(mut x: i64, n: i64) := x = n
numbers(f: (mut List[i64], i64) -> mut i64, mut u: List[i64]) :=
    f(u, 0) = 10
    f(u, 0) += 1
    put(f(u, 1), 20)
    x := mut f(u, 1)
    x += 2
    own := f(u, 1)
    own = 0
    print(f(u, 0) + f(u, 1), own)
structs(f: mut List[P] -> mut P, mut ps: List[P]) :=
    f(ps).x = 5
    f(ps).move(3)
    p := mut f(ps)
    p.y = 6
ships(f: (mut List[Ship], i64) -> mut Ship, mut fleet: List[Ship]) :=
    f(fleet, 1).fuel = 9
    f(fleet, 1).points.append(3)
    s := mut f(fleet, 0)
    s = Ship(5, [])
    f(fleet, 0).points.append(4)
set[T](f: (mut List[T], i64) -> mut T, mut xs: List[T], keep new: T) := f(xs, 0) = new
found[T, U](f: mut T -> mut U, mut x: T, keep new: U) := f(x) = new
itself(f: mut i64 -> mut i64, mut n: i64) := f(n) += 1
one(f: (mut List[i64], i64) -> mut i64, mut u: List[i64]) -> mut i64 := f(u, 1)
left(f: (mut List[i64], i64) -> mut i64, mut u: List[i64]) := f(u, 1)

u := [1, 2]
v := [3, 4]
w := [5, 6]
numbers(cell, u)
numbers(unsaid, v)
numbers((xs, i) => xs[i], w)
print(u, v, w)
numbers(item, u)
one(cell, u) = 30
left((xs, i) => xs[i], v) += 1
print(u, v)
ps := [P(1, 2), P(3, 4)]
structs(qs => qs[1], ps)
print(ps)
fleet := [Ship(1, [1]), Ship(2, [2])]
ships(item, fleet)
print(fleet)
set(cell, u, 40)
set(item, fleet, Ship(7, [7]))
grid := [[1], [2]]
set((g, i) => g[i], grid, [8, 8])
print(u, fleet, grid)
found(xs => xs[1], grid, [9])
found(xs => xs[1], u, 50)
found(p => p.x, ps[0], 60)
print(grid, u, ps[0])
n := 1
itself(x => x, n)
print(n)
)"),
                R"(33 0
33 0
33 0
[11, 22] [11, 22] [11, 22]
33 0
[11, 30] [11, 23]
[P(x = 1, y = 2), P(x = 8, y = 6)]
[Ship(fuel = 5, points = [4]), Ship(fuel = 9, points = [2, 3])]
[40, 30] [Ship(fuel = 7, points = [7]), Ship(fuel = 9, points = [2, 3])] [[8, 8], [2]]
[[8, 8], [9]] [40, 50] P(x = 60, y = 2)
2
)");
}

// One to change given where only a look, a number of the caller's own, a slice or nothing is asked; beside a list
// only looked at, a swap and loops.
TEST(whatAFunctionGivesToChangeFitsATypeAskingForLess) {
    CHECK_EQUAL(outputAtEveryLimit("functionTypeMutFits", R"(row(mut g: List[List[i64]]) -> mut List[i64] := g[0]
part(mut g: List[List[i64]]) := g[0][0 .. 0]
cell(mut u: List[i64]) -> mut i64 := u[0]
looks(f: mut List[List[i64]] -> look List[i64], mut g: List[List[i64]]) :=
    r := f(g)
    print(r, len(r))
number(f: mut List[i64] -> i64, mut u: List[i64]) :=
    n := f(u)
    n += 100
    print(n, u)
decimal(f: mut List[i64] -> f64, mut u: List[i64]) := print(f(u) / 2)
runs(f: mut List[i64] -> nothing, mut u: List[i64]) := f(u)
grows(f: mut List[List[i64]] -> mut List[i64], mut g: List[List[i64]]) :=
    looks(f, g)
    f(g).append(1)
    writes(f, g)
writes(f: mut List[List[i64]] -> mut slice List[i64], mut g: List[List[i64]]) :=
    looks(f, g)
    f(g)[0] = 6
counts(f: mut List[i64] -> mut i64, mut u: List[i64]) :=
    number(f, u)
    decimal(f, u)
    runs(f, u)
    f(u) = 8
several(f: (mut List[i64], List[i64], mut List[i64]) -> mut List[i64], mut a: List[i64], mut b: List[i64]) :=
    other := [5]
    r := mut f(a, other, b)
    other.append(6)
    r.append(len(other))
swap(f: (mut List[i64], i64) -> mut i64, mut u: List[i64]) :=
    a := f(u, 0)
    b := f(u, 1)
    f(u, 0) = b
    f(u, 1) = a
inGrid(f: (mut List[i64], i64) -> mut i64, mut g: List[List[i64]]) :=
    for i in 0 .. 1 do f(g[i], 0) += 10
    for r in mut g do f(r, 1) = 3

g := [[1, 2], [3, 4]]
looks(row, g)
looks(part, g)
grows(row, g)
writes(part, g)
print(g)
u := [5, 7]
number(cell, u)
runs(cell, u)
counts(cell, u)
counts(xs => xs[1], u)
print(u)
a := [1]
b := [2]
several((x, y, z) => if len(y) == 1 then z else x, a, b)
several((x, y, z) => x, a, b)
print(a, b)
swap((xs, i) => xs[i], u)
print(u)
inGrid((xs, i) => xs[i], g)
print(g)
)"),
                R"([1, 2] 2
[1] 1
[1, 2] 2
[1, 2, 1] 3
[6] 1
[[6, 2, 1], [3, 4]]
105 [5, 7]
105 [5, 7]
2.5
107 [8, 7]
3.5
[8, 8]
[1, 2] [2, 2]
[8, 8]
[[16, 3, 1], [13, 3]]
)");
}
