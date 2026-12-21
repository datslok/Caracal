#include "test.h"

#include "build_helpers.h"

#include <string>
#include <utility>
#include <vector>

// A number or a small struct a function gives back, `cell(u, 1) = 99` (docs/design/returned-lists.md): given `mut u`,
// it changes `u`, and read it is a number as before. Every program runs on a checked heap. Messages:
// tests/messages/check/fail_numbers_given_back.car.

// In place, with arithmetic, by a function, named with `mut`; read, it is a copy.
TEST(aNumberGivenBackChangesItsList) {
    CHECK_EQUAL(outputAtEveryLimit("numberGivenBack", R"(cell(mut u: List[i64], i: i64) := u[i]
put(mut x: i64, n: i64) := x = n
u := [1, 2, 3]
cell(u, 1) = 99
print(u)
cell(u, 1) += 1
cell(u, 0) *= 7
print(u)
put(cell(u, 2), 30)
put(n = 70, x = cell(u, 0))
print(u)
x := mut cell(u, 1)
x = 5
u[0] = 6
print(x, u)
own := cell(u, 1)
own = 8
print(own, cell(u, 1), cell(u, 0) + cell(u, 2))
(cell(u, 2)) = 31
i := 0
while i < 3 do
    cell(u, i) += i
    i += 1
print(u)
)"),
                R"([1, 99, 3]
[7, 100, 3]
[70, 100, 30]
5 [6, 5, 30]
8 5 36
[6, 6, 33]
)");
}

// Structs and tuples without lists, their parts, and each way to change them; a large one, a bool and a u8.
TEST(aSmallStructGivenBackChangesWhereItLies) {
    CHECK_EQUAL(outputAtEveryLimit("smallStructGivenBack", R"(P := struct
    x: i64
    y: f64
    move(mut self, n: i64) := self.x += n
    left(mut self) := self.x
Big := struct
    a: f64
    b: f64
    c: f64
    d: f64
    e: f64
    p: P
at(mut ps: List[P], i: i64) := ps[i]
any(mut xs, i) := xs[i]
double(mut p: P) := p.x *= 2
put(mut x: i64, n: i64) := x = n
ps := [P(1, 2), P(3, 4)]
at(ps, 1).x = 9
at(ps, 1).y += 0.5
print(ps[1].x, ps[1].y, ps[0].x)
at(ps, 0) = P(5, 6)
at(ps, 0).move(3)
double(at(ps, 0))
print(ps[0].x, ps[0].y)
put(at(ps, 0).x, 4)
ps[1].left() += 1
at(ps, 1).left() += 1
p := mut at(ps, 1)
p.y = 0.25
p.move(10)
print(ps[0].x, ps[1].x, ps[1].y)
pairs := [(1, 2.0), (3, 4.0)]
any(pairs, 1)[0] = 30
any(pairs, 0) = (10, 0.5)
print(pairs[0][0], pairs[0][1], pairs[1][0])
bigs := [Big(1, 2, 3, 4, 5, P(6, 7)), Big(1, 2, 3, 4, 5, P(6, 7))]
any(bigs, 1).p.x = 60
any(bigs, 1).e = 50
any(bigs, 0) = bigs[1]
any(bigs, 0).a = 10
print(bigs[0].a, bigs[0].e, bigs[0].p.x, bigs[1].a, bigs[1].e)
flags := [true, false]
any(flags, 1) = true
any(flags, 0) = not flags[0]
bytes: List[u8] = [1, 2]
any(bytes, 1) = 200
print(flags, bytes)
)"),
                R"(9 4.5 1
16 6.0
4 21 0.25
10 0.5 30
10.0 50.0 60 1.0 50.0
[false, true] [1, 200]
)");
}

// However the function reaches it: itself, one of two, a field, a loop's, a name, a row's, through another call, a
// default left out, calling itself, blanks in its types.
TEST(aNumberGivenBackHoweverItIsReached) {
    CHECK_EQUAL(outputAtEveryLimit("numberGivenBackReached", R"(Ship := struct
    fuel: i64
    points: List[i64]
    tank(mut self) := self.fuel
    point(mut self, i: i64) := self.points[i]
same(mut x: i64) := x
either(mut a: i64, mut b: i64, first: bool) := if first then a else b
oneOf(mut u: List[i64], n: i64) :=
    if n == 0 then
        return u[0]
    elif n == 1 then
        x := mut u[1]
        return x
    return (if n == 2 then u[2] else (if n == 3 then u[3] else u[4]))
found(mut u: List[i64], above: i64) :=
    for x in mut u do
        if x > above then return x
    return u[0]
cell(mut u: List[i64], i: i64) := u[i]
again(mut u: List[i64], i: i64) := cell(u, i)
inGrid(mut grid: List[List[i64]], i: i64, j: i64) := cell(grid[i], j)
usual(mut u: List[i64], i: i64 = 1) := u[i]
down(mut u: List[i64], i: i64, n: i64) :=
    if n == 0 then return u[i]
    j := i
    return down(u, j, n - 1)
item[T](mut xs: List[T], i: i64) := xs[i]
change(mut u: List[i64]) :=
    cell(u, 0) = 11
    x := mut again(u, 1)
    x += 1
a := 1
b := 2
same(a) = 10
either(a, b, false) = 20
either(a, b, true) += 1
print(a, b)
s := Ship(1, [1, 2])
s.tank() = 5
s.point(1) = 6
same(s.fuel) += 1
print(s.fuel, s.points)
u := [1, 2, 3, 4, 5]
for n in 0 .. 4 do oneOf(u, n) *= 10
print(u)
found(u, 25) = 0
again(u, 3) = 41
usual(u) = 21
usual(u, 0) = 12
down(u, 4, 3) = 51
item(u, 2) += 1
print(u)
grid := [[1, 2], [3, 4]]
inGrid(grid, 1, 0) = 30
print(grid)
change(u)
print(u)
x := if u[0] > 5 then mut cell(u, 4) else mut same(a)
x = 7
print(u[4], a)
)"),
                R"(11 20
6 [1, 6]
[10, 20, 30, 40, 50]
[12, 21, 1, 41, 51]
[[1, 2], [30, 4]]
[11, 22, 1, 41, 51]
7 11
)");
}

// The list it lies in lasts until the last change of it, and is freed once.
TEST(aNumberGivenBackKeepsItsList) {
    CHECK_EQUAL(outputAtEveryLimit("numberGivenBackKept", R"(cell(mut u: List[i64], i: i64) := u[i]
show(mut x: i64) :=
    other := [7, 7, 7]
    x += other[0]
    print(x)
run() :=
    u := [1, 2, 3]
    show(cell(u, 1))
    v := [4, 5, 6]
    x := mut cell(v, 2)
    w := [8, 9, 10]
    x += w[0]
    return x
print(run())
)"),
                "9\n14\n");
}

// The structs with checks around the number are checked after a change, also ones only the function knows, whether they
// hold lists or not.
TEST(aStructAroundANumberGivenBackIsChecked) {
    const std::string source = R"(Tank := struct
    fuel: i64
    least: i64
    check fuel > least
    level(mut self) := self.fuel
Ship := struct
    tank: Tank
    most: i64
    check tank.fuel < most
put(mut x: i64, n: i64) := x = n
fuelOf(mut fleet: List[Ship], i: i64) := fleet[i].tank.fuel
again(mut fleet: List[Ship], i: i64) := fuelOf(fleet, i)
tankOf(mut fleet: List[Ship], i: i64) := fleet[i].tank
usual(mut fleet: List[Ship], i: i64 = 1) := fleet[i].tank.fuel
down(mut fleet: List[Ship], n: i64) :=
    if n == 0 then return fleet[1].tank.fuel
    return down(fleet, n - 1)
either(mut a: i64, mut b: i64, first: bool) := if first then a else b
change(mut fleet: List[Ship], n: i64) := fuelOf(fleet, 1) = n
fleet := [Ship(Tank(5, 0), 9), Ship(Tank(50, 10), 90)]
free := 0
)";
    const std::string tank = "check failed: fuel > least";
    const std::string ship = "check failed: tank.fuel < most";
    const std::vector<std::pair<std::string, std::string>> cases = {
        {"fuelOf(fleet, 1) = 4\n", tank},
        {"fuelOf(fleet, 1) = 95\n", ship},
        {"fuelOf(fleet, 1) += 45\n", ship},
        {"put(fuelOf(fleet, 1), 4)\n", tank},
        {"put(fuelOf(fleet, 1), 95)\n", ship},
        {"again(fleet, 1) = 95\n", ship},
        {"usual(fleet) = 4\n", tank},
        {"down(fleet, 2) = 95\n", ship},
        {"tankOf(fleet, 1).fuel = 4\n", tank},
        {"tankOf(fleet, 1).fuel = 95\n", ship},
        {"tankOf(fleet, 1) = Tank(95, 0)\n", ship},
        {"fleet[1].tank.level() = 4\n", tank},
        {"fleet[1].tank.level() = 95\n", ship},
        {"either(free, fleet[1].tank.fuel, false) = 95\n", ship},
        {"x := mut fuelOf(fleet, 1)\nx = 95\n", ship},
        {"change(fleet, 95)\n", ship},
    };
    int number = 0;
    for (const auto& [line, failed] : cases) {
        const ProgramRun run =
            buildAndRun("numberGivenBackCheck" + std::to_string(number++), source + line + "print(1)\n");
        CHECK_EQUAL(line + std::to_string(run.exitCode), line + std::to_string(runtimeErrorExitCode));
        CHECK_EQUAL(line + (run.errors.contains(failed) ? failed : run.errors), line + failed);
        CHECK_EQUAL(run.output, "");
    }
    CHECK_EQUAL(outputAtEveryLimit("numberGivenBackChecked", source + R"(fuelOf(fleet, 0) = 4
either(free, fleet[1].tank.fuel, true) = -95
tankOf(fleet, 1).fuel = 80
print(fleet[0].tank.fuel, fleet[1].tank.fuel, free)
)"),
                "4 80 -95\n");
}
