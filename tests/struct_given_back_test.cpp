#include "test.h"

#include "build_helpers.h"

#include <string>
#include <utility>
#include <vector>

// A struct or tuple holding lists that a function gives back, `pick(fleet, 1).fuel = 9`
// (docs/design/returned-lists.md): given `mut fleet`, it changes `fleet`. Every program runs on a checked heap.
namespace {

const std::string ships = R"(Ship := struct
    fuel: i64
    points: List[i64]
    refuel(mut self, n: i64) := self.fuel += n
pick(mut fleet: List[Ship], i: i64) := fleet[i]
)";

} // namespace

// Its field, its list, itself whole; by a method, a function and a name.
TEST(aStructGivenBackChangesWhereItLies) {
    CHECK_EQUAL(outputAtEveryLimit("structGivenBack", ships + R"(empty(mut s: Ship) := s.points.clear()
fleet := [Ship(1, [1]), Ship(2, [2, 2])]
pick(fleet, 1).fuel = 9
pick(fleet, 1).fuel += 1
print(fleet[1].fuel)
pick(fleet, 1).points.append(3)
pick(fleet, 1).points[0] = 7
print(fleet[1].points)
pick(fleet, 0).refuel(4)
print(fleet[0].fuel)
pick(fleet, 1) = Ship(5, [5, 6])
print(fleet[1].fuel, fleet[1].points)
empty(pick(fleet, 1))
print(fleet[1].points)
s := mut pick(fleet, 0)
s.fuel = 8
s.points.append(4)
fleet[0].fuel += 1
print(s.fuel, s.points, fleet[0].fuel, fleet[0].points)
own := pick(fleet, 0).copy()
own.points.append(100)
print(fleet[0].points.len(), own.points.len())
)"),
                R"(10
[7, 2, 3]
5
5 [5, 6]
[]
9 [1, 4] 9 [1, 4]
2 3
)");
}

// However the function reaches it: itself, one of two, a field, a loop's, through another call, calling itself, a
// tuple.
TEST(aStructGivenBackHoweverItIsReached) {
    CHECK_EQUAL(outputAtEveryLimit("structGivenBackReached", ships + R"(Crew := struct
    left: Ship
    right: Ship
    side(mut self, left: bool) := if left then self.left else self.right
same(mut s: Ship) := s
either(mut a: Ship, mut b: Ship, first: bool) := if first then a else b
found(mut fleet: List[Ship], above: i64) :=
    for s in mut fleet do
        if s.fuel > above then return s
    return fleet[0]
again(mut fleet: List[Ship], i: i64) := pick(fleet, i)
down(mut fleet: List[Ship], i: i64, n: i64) :=
    if n == 0 then return fleet[i]
    return down(fleet, i, n - 1)
pair(mut ps: List[(List[i64], i64)], i: i64) := ps[i]
a := Ship(1, [1])
b := Ship(2, [2])
same(a).fuel = 10
either(a, b, false).fuel = 20
either(a, b, true).points.append(11)
print(a.fuel, a.points, b.fuel, b.points)
crew := Crew(Ship(3, [3]), Ship(4, [4]))
crew.side(false).fuel = 40
crew.side(true).points[0] = 30
print(crew.left.points, crew.right.fuel)
fleet := [Ship(5, [5]), Ship(6, [6])]
found(fleet, 5).fuel = 60
again(fleet, 0).fuel = 50
down(fleet, 1, 3).points.append(61)
print(fleet[0].fuel, fleet[1].fuel, fleet[1].points)
ps := [([1], 2), ([3], 4)]
pair(ps, 1)[0].append(5)
pair(ps, 1)[1] = 6
print(ps[1][0], ps[1][1], ps[0][0])
)"),
                R"(10 [1, 11] 20 [2]
[30] 40
50 60 [6, 61]
[3, 5] 6 [1]
)");
}

// A struct with checks is checked after the change, and those around it, which only the function may know.
TEST(aStructGivenBackIsCheckedAfterAChange) {
    const std::string source = R"(Ship := struct
    fuel: i64
    least: i64
    points: List[i64]
    check fuel > least
Fleet := struct
    ships: List[Ship]
    most: i64
    check ships[0].fuel < most
    ship(mut self, i: i64) := self.ships[i]
set(mut s: Ship, n: i64) := s.fuel = n
pick(mut fleet: List[Ship], i: i64) := fleet[i]
inner(mut all: List[Fleet], i: i64, j: i64) := all[i].ships[j]
usual(mut all: List[Fleet], i: i64 = 1, j: i64 = 0) := all[i].ships[j]
either(mut a: Ship, mut b: Ship, first: bool) := if first then a else b
fleet := [Ship(5, 0, [1]), Ship(50, 10, [2])]
all := [Fleet([Ship(5, 0, [1])], 9), Fleet([Ship(50, 10, [2]), Ship(7, 6, [3])], 90)]
)";
    const std::string ship = "check failed: fuel > least";
    const std::string whole = "check failed: ships[0].fuel < most";
    const std::vector<std::pair<std::string, std::string>> cases = {
        {"pick(fleet, 1).fuel = 4\n", ship},
        {"set(pick(fleet, 1), 4)\n", ship},
        {"s := mut pick(fleet, 1)\ns.fuel = 4\n", ship},
        {"either(fleet[0], fleet[1], false).fuel = 4\n", ship},
        {"all[1].ship(0).fuel = 4\n", ship},
        {"all[1].ship(0).fuel = 95\n", whole},
        {"inner(all, 1, 0).fuel = 95\n", whole},
        {"inner(all, 1, 1).fuel = 5\n", ship},
        {"usual(all).fuel = 95\n", whole},
        {"usual(all).fuel = 4\n", ship},
        {"inner(all, 1, 0) = Ship(95, 0, [])\n", whole},
    };
    int number = 0;
    for (const auto& [line, failed] : cases) {
        const ProgramRun run =
            buildAndRun("structGivenBackCheck" + std::to_string(number++), source + line + "print(fleet, all)\n");
        CHECK_EQUAL(line + std::to_string(run.exitCode), line + std::to_string(runtimeErrorExitCode));
        CHECK(run.errors.contains(failed));
        CHECK_EQUAL(run.output, "");
    }
    CHECK_EQUAL(outputAtEveryLimit("structGivenBackChecked", source + R"(pick(fleet, 0).fuel = 4
inner(all, 1, 0).fuel = 80
inner(all, 1, 1).fuel = 95
print(fleet[0].fuel, all[1].ships[0].fuel, all[1].ships[1].fuel)
)"),
                "4 80 95\n");
}

// Two sides of an `if`, a name replaced whole and a window through it; a checked struct itself runs its check
// when built, after the call and after the change.
TEST(aStructGivenBackIsPickedReplacedAndLookedInto) {
    CHECK_EQUAL(outputAtEveryLimit("structGivenBackNamed", ships + R"(same(mut s: Ship) := s
Told := struct
    n: i64
    points: List[i64]
    check told(n)
told(n: i64) -> bool :=
    print(-1, n)
    return true
itself(mut t: Told) := t
a := Ship(1, [1])
fleet := [Ship(2, [2, 2])]
s := if a.fuel > 3 then mut same(a) else mut pick(fleet, 0)
s.points.append(3)
s = Ship(8, [8, 9])
s.points[0 .. 0] = [7]
s.fuel += 1
print(fleet[0].fuel, fleet[0].points, a.fuel)
t := mut same(a)
t = Ship(4, [4])
t.fuel += 1
print(a.fuel, a.points)
told1 := Told(1, [1])
itself(told1).n = 2
print(told1.n)
)"),
                R"(9 [7, 9] 1
5 [4]
-1 1
-1 1
-1 2
2
)");
}

// A large struct read before a change through one given back is the one from before it.
TEST(aLargeStructReadBeforeAChangeThroughOneGivenBack) {
    CHECK_EQUAL(outputAtEveryLimit("structGivenBackLarge", R"(Body := struct
    a: f64
    b: f64
    c: f64
    d: f64
    e: f64
    trail: List[i64]
Pair := struct
    one: (f64, f64, f64, f64, f64, f64)
    trail: List[i64]
itself(mut p: Pair) := p
first(p: (f64, f64, f64, f64, f64, f64), n: f64) := p[0] + n
pick(mut ps: List[Body], i: i64) := ps[i]
changed(mut p: Pair) :=
    p.one = (10.0, 1.0, 1.0, 1.0, 1.0, 1.0)
    return 1.0
p := Pair((1.0, 1.0, 1.0, 1.0, 1.0, 1.0), [1])
s := mut itself(p)
print(first(p.one, changed(s)), p.one[0])
ps := [Body(1, 1, 1, 1, 1, [1]), Body(2, 2, 2, 2, 2, [2])]
pick(ps, 1).a = 5.0
pick(ps, 1).trail.append(3)
print(ps[1].a, ps[1].e, ps[1].trail)
)"),
                R"(2.0 10.0
5.0 2.0 [2, 3]
)");
}
