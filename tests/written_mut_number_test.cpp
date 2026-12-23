#include "test.h"

#include "build_helpers.h"

#include <string>
#include <utility>
#include <vector>

// `-> mut i64`, `-> mut P` and `-> mut T`, a function saying in its first line that a number, or a struct or tuple
// without lists, it gives back can be changed (docs/design/given-back-to-change.md). Every program runs on a checked
// heap. Messages: tests/messages/check/fail_written_mut_number.car. Structs with lists: written_mut_struct_test.cpp.

// In place, with arithmetic, by a function, named with `mut`; read, it is a copy.
TEST(aFunctionSaysItGivesANumberToChange) {
    CHECK_EQUAL(outputAtEveryLimit("writtenMutNumber", R"(cell(mut u: List[i64], i: i64) -> mut i64 := u[i]
put(mut x: i64, n: i64) := x = n
u := [1, 2, 3]
cell(u, 1) = 99
print(u)
cell(u, 1) += 1
cell(u, 0) *= 7
put(cell(u, 2), 30)
print(u)
x := mut cell(u, 1)
x = 5
u[0] = 6
print(x, u)
own := cell(u, 1)
own = 8
all := [cell(u, 0), cell(u, 1)]
all[0] = 0
print(own, cell(u, 1), cell(u, 0) + cell(u, 2), all)
u.append(cell(u, 0))
print(u)
)"),
                R"([1, 99, 3]
[7, 100, 30]
5 [6, 5, 30]
8 5 36 [0, 5]
[6, 5, 30, 6]
)");
}

// Structs and tuples without lists, their parts and methods; a bool, a u8 and an f32.
TEST(aFunctionSaysItGivesASmallStructToChange) {
    CHECK_EQUAL(outputAtEveryLimit("writtenMutSmallStruct", R"(P := struct
    x: i64
    y: f64
    move(mut self, n: i64) := self.x += n
    left(mut self) -> mut i64 := self.x
    itself(mut self) -> mut P := self
Big := struct
    a: f64
    b: f64
    c: f64
    d: f64
    e: f64
    p: P
at(mut ps: List[P], i: i64) -> mut P := ps[i]
inner(mut bigs: List[Big], i: i64) -> mut P := bigs[i].p
big(mut bigs: List[Big], i: i64) -> mut Big := bigs[i]
pair(mut ps: List[(i64, f64)], i: i64) -> mut (i64, f64) := ps[i]
unnamed(mut ps: List[(x: i64, y: i64)]) -> mut (i64, i64) := ps[0]
flag(mut xs: List[bool], i: i64) -> mut bool := xs[i]
byte(mut xs: List[u8], i: i64) -> mut u8 := xs[i]
half(mut xs: List[f32], i: i64) -> mut f32 := xs[i]
double(mut p: P) := p.x *= 2
ps := [P(1, 2), P(3, 4)]
at(ps, 1).x = 9
at(ps, 1).y += 0.5
at(ps, 0) = P(5, 6)
at(ps, 0).move(3)
double(at(ps, 0))
print(ps)
ps[1].left() += 1
at(ps, 1).left() += 1
at(ps, 0).itself().itself().y = 7
p := mut at(ps, 1)
p.y = 0.25
p.move(10)
own := at(ps, 0)
own.x = 0
print(ps, own.x)
bigs := [Big(1, 2, 3, 4, 5, P(6, 7)), Big(1, 2, 3, 4, 5, P(6, 7))]
big(bigs, 1).p.x = 60
inner(bigs, 1).y = 70
big(bigs, 1).e = 50
big(bigs, 0) = bigs[1]
big(bigs, 0).a = 10
print(bigs[0].a, bigs[0].e, bigs[0].p.x, bigs[0].p.y, bigs[1].a, bigs[1].e)
pairs := [(1, 2.0), (3, 4.0)]
pair(pairs, 1)[0] = 30
pair(pairs, 0) = (10, 0.5)
print(pairs)
points := [(x := 1, y := 2)]
unnamed(points)[1] = 20
print(points[0].x, points[0].y)
flags := [true, false]
flag(flags, 1) = true
flag(flags, 0) = not flags[0]
bytes: List[u8] = [1, 2]
byte(bytes, 1) = 200
halves: List[f32] = [0.5, 1.5]
half(halves, 0) += 2
print(flags, bytes, halves)
)"),
                R"([P(x = 16, y = 6.0), P(x = 9, y = 4.5)]
[P(x = 16, y = 7.0), P(x = 21, y = 0.25)] 0
10.0 50.0 60 70.0 1.0 50.0
[(10, 0.5), (30, 4.0)]
1 20
[false, true] [1, 200] [2.5, 1.5]
)");
}

// `-> mut T` is a number for one call and a list or a struct holding lists for another.
TEST(aFunctionSaysItGivesAnythingToChange) {
    CHECK_EQUAL(outputAtEveryLimit("writtenMutBlank", R"(Ship := struct
    fuel: i64
    points: List[i64]
Box[T] := struct
    item: T
    all: List[T]
    inside(mut self) -> mut T := self.item
    at(mut self, i: i64) -> mut T := self.all[i]
item[T](mut xs: List[T], i: i64) -> mut T := xs[i]
through[T](mut xs: List[T], i: i64) -> mut T := item(xs, i)
back(mut xs, i) := item(xs, i)
same[T](mut x: T) -> mut T := x
pick[T](mut a: T, mut b: T, first: bool) -> mut T := if first then a else b
u := [1, 2, 3]
item(u, 0) = 10
through(u, 1) += 5
back(u, 2) = 30
same(u) = [10, 7, 30, 4]
same(u).append(5)
same(u[0]) += 1
same(u)[0 .. 1][1] = 8
print(u)
grid := [[1], [2]]
item(grid, 0).append(3)
through(grid, 1) = [5, 6]
back(grid, 1)[0] += 1
item(item(grid, 0), 1) = 30
print(grid)
ships := [Ship(1, [1]), Ship(2, [2])]
item(ships, 1).points.append(3)
through(ships, 1).fuel = 9
back(ships, 0) = Ship(7, [])
item(item(ships, 1).points, 0) = 20
print(ships)
a := 1
b := 2
pick(a, b, false) = 20
v := [0]
pick(u, v, false).append(1)
print(a, b, v)
boxes := [Box(1, [2, 3])]
boxes[0].inside() = 4
boxes[0].at(1) += 5
item(boxes, 0).at(0) = 6
print(boxes)
deep := Box([1], [[2]])
deep.inside().append(3)
deep.at(0).append(4)
print(deep)
)"),
                R"([11, 8, 30, 4, 5]
[[1, 30], [6, 6]]
[Ship(fuel = 7, points = []), Ship(fuel = 9, points = [20, 3])]
1 20 [0, 1]
[Box(item = 4, all = [6, 8])]
Box(item = [1, 3], all = [[2, 4]])
)");
}

// The first line is known from the start, so a function changes what a call of itself gives back, or of one further
// down that calls it.
TEST(aWrittenMutNumberIsKnownBeforeTheBody) {
    CHECK_EQUAL(outputAtEveryLimit("writtenMutNumberEarly", R"(down(mut u: List[i64], n: i64) -> mut i64 :=
    if n == 0 then return u[0]
    down(u, n - 1) += n
    return u[n]
even(mut a: i64, mut b: i64, n: i64) -> mut i64 :=
    if n == 0 then return a
    odd(a, b, n - 1) += 10
    return odd(a, b, n - 1)
odd(mut a: i64, mut b: i64, n: i64) -> mut i64 :=
    if n == 0 then return b
    return even(a, b, n - 1)
walk[T](mut xs: List[T], n: i64, new: T) -> mut T :=
    if n == 0 then return xs[0]
    walk(xs, n - 1, new) = new
    return xs[n]
u := [1, 2, 3]
down(u, 2) = 30
print(u)
x := down(u, 1)
x += 1
print(x, u)
a := 1
b := 2
even(a, b, 1) *= 2
print(a, b)
even(a, b, 2) = 7
print(a, b)
walk(u, 2, 0) = 5
print(u)
halves := [0.5, 1.5]
walk(halves, 1, 2.5) += 1
print(halves)
)"),
                R"([2, 4, 30]
5 [3, 4, 30]
1 24
7 24
[0, 0, 5]
[2.5, 2.5]
)");
}

// Beside functions with nothing written, types and defaults left out, an `if`, a name, a loop, a list given back, a
// function in a variable, and where a plain number is asked.
TEST(aWrittenMutNumberMeetsTheOldRules) {
    CHECK_EQUAL(outputAtEveryLimit("writtenMutNumberMeets", R"(Ship := struct
    fuel: i64
    points: List[i64]
    tank(mut self) -> mut i64 := self.fuel
    point(mut self, i: i64) -> mut i64 := self.points[i]
HasTank := interface
    tank(mut self) -> i64
cell(mut u: List[i64], i: i64) -> mut i64 := u[i]
bare(mut u, i) := u[i]
through(mut u: List[i64], i: i64) -> mut i64 := bare(u, i)
back(mut u, i) := cell(u, i)
either(mut a, mut b, first: bool) -> mut i64 := if first then a else b
usual(mut u: List[i64], i: i64 = 1) -> mut i64 := u[i]
oneOf(mut u: List[i64], n: i64) -> mut i64 :=
    if n == 0 then
        return u[0]
    elif n == 1 then
        x := mut u[1]
        x += 1
        return x
    return (if n == 2 then cell(u, 2) else (if n == 3 then u[3] else bare(u, 4)))
found(mut u: List[i64], above: i64) -> mut i64 :=
    for x in mut u do
        if x > above then return x
    return u[0]
row(mut grid: List[List[i64]], i: i64) -> mut List[i64] := grid[i]
middle(mut u: List[i64]) -> mut slice List[i64] := u[1 .. 3]
inGrid(mut grid: List[List[i64]], i: i64, j: i64) -> mut i64 := row(grid, i)[j]
inMiddle(mut u: List[i64], i: i64) -> mut i64 := middle(u)[i]
number(mut u: List[i64], i: i64) -> i64 := cell(u, i)
change(mut u: List[i64]) :=
    cell(u, 0) = 11
    x := mut cell(u, 1)
    x += 1
read(f: (mut List[i64], i64) -> i64, mut u: List[i64]) := f(u, 1) + 1
apply(f, mut u) := f(u, 1) + 1
tankOf(mut s: HasTank) := s.tank() + 1
u := [1, 2, 3, 4, 5]
for n in 0 .. 4 do oneOf(u, n) *= 10
print(u)
found(u, 35) = 0
through(u, 0) = 12
back(u, 1) = 21
usual(u) += 1
usual(u, 4) = 51
print(u)
inMiddle(u, 1) = 33
change(u)
print(u)
print(number(u, 2))
a := 1
b := 2
either(a, b, false) = 20
either(a, b, true) += 1
print(a, b)
grid := [[1, 2], [3, 4]]
inGrid(grid, 1, 0) = 30
cell(row(grid, 0), 1) = 20
print(grid)
s := Ship(1, [1, 2])
s.tank() = 5
s.point(1) = 6
cell(s.points, 0) = 7
print(s)
print(tankOf(s))
x := if u[0] > 5 then mut cell(u, 4) else mut u[0]
x = 9
cellOf := cell
cellOf(u, 0) = 8
print(u)
print(read(cell, u))
print(apply(cell, u))
)"),
                R"([10, 30, 30, 40, 50]
[12, 22, 30, 0, 51]
[11, 23, 33, 0, 51]
33
2 20
[[1, 20], [30, 4]]
Ship(fuel = 5, points = [7, 6])
6
[8, 23, 33, 0, 9]
24
24
)");
}

// The structs with checks around the number are checked after a change, also ones only the function knows, and where
// the first line allows more than the body gives.
TEST(aStructAroundAWrittenMutNumberIsChecked) {
    const std::string source = R"(Tank := struct
    fuel: i64
    least: i64
    check fuel > least
    level(mut self) -> mut i64 := self.fuel
Ship := struct
    tank: Tank
    most: i64
    check tank.fuel < most
put(mut x: i64, n: i64) := x = n
fuelOf(mut fleet: List[Ship], i: i64) -> mut i64 := fleet[i].tank.fuel
tankOf(mut fleet: List[Ship], i: i64) -> mut Tank := fleet[i].tank
usual(mut fleet: List[Ship], i: i64 = 1) -> mut i64 := fleet[i].tank.fuel
down(mut fleet: List[Ship], n: i64) -> mut i64 :=
    if n == 0 then return fleet[1].tank.fuel
    down(fleet, n - 1) += 1
    return down(fleet, n - 1)
either(mut a: i64, mut fleet: List[Ship], first: bool) -> mut i64 := if first then a else fleet[1].tank.fuel
same[T](mut x: T) -> mut T := x
change(mut fleet: List[Ship], n: i64) := fuelOf(fleet, 1) = n
fleet := [Ship(Tank(5, 0), 9), Ship(Tank(50, 10), 90)]
free := 0
)";
    const std::string tank = "check failed: fuel > least";
    const std::string ship = "check failed: tank.fuel < most";
    const std::vector<std::pair<std::string, std::string>> cases = {
        {"fuelOf(fleet, 1) = 4\n", tank},
        {"fuelOf(fleet, 1) += 45\n", ship},
        {"put(fuelOf(fleet, 1), 95)\n", ship},
        {"usual(fleet) = 4\n", tank},
        {"down(fleet, 2) = 95\n", ship},
        {"tankOf(fleet, 1).fuel = 4\n", tank},
        {"tankOf(fleet, 1) = Tank(95, 0)\n", ship},
        {"fleet[1].tank.level() = 95\n", ship},
        {"either(free, fleet, false) = 95\n", ship},
        {"same(fleet[1].tank.fuel) = 95\n", ship},
        {"x := mut fuelOf(fleet, 1)\nx = 95\n", ship},
        {"change(fleet, 95)\n", ship},
    };
    int number = 0;
    for (const auto& [line, failed] : cases) {
        const ProgramRun run =
            buildAndRun("writtenMutNumberCheck" + std::to_string(number++), source + line + "print(1)\n");
        CHECK_EQUAL(line + std::to_string(run.exitCode), line + std::to_string(runtimeErrorExitCode));
        CHECK_EQUAL(line + (run.errors.contains(failed) ? failed : run.errors), line + failed);
        CHECK_EQUAL(run.output, "");
    }
    // `down(fleet, 2)` adds 1 in each of the two calls `down(fleet, 1)`, and 1 itself.
    CHECK_EQUAL(outputAtEveryLimit("writtenMutNumberChecked", source + R"(fuelOf(fleet, 0) = 4
either(free, fleet, true) = -95
tankOf(fleet, 1).fuel = 80
down(fleet, 2) += 2
print(fleet[0].tank.fuel, fleet[1].tank.fuel, free)
)"),
                "4 85 -95\n");
}
