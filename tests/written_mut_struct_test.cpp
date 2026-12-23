#include "test.h"

#include "build_helpers.h"

#include <string>
#include <utility>
#include <vector>

// `-> mut Ship` and `-> mut (i64, List[i64])`, a function saying in its first line that a struct or tuple holding lists
// it gives back can be changed (docs/design/given-back-to-change.md). Every program runs on a checked heap. Messages:
// tests/messages/check/fail_written_mut_struct.car. Lists: written_mut_test.cpp.

// Its fields, its lists' sizes and the whole of it change where it lies; by functions and by methods.
TEST(aFunctionSaysItGivesAStructToChange) {
    CHECK_EQUAL(outputAtEveryLimit("writtenMutStruct", R"(Ship := struct
    fuel: i64
    points: List[i64]
Fleet := struct
    ships: List[Ship]
    flag: Ship
    at(mut self, i: i64) -> mut Ship := self.ships[i]
    lead(mut self) -> mut Ship := self.flag
    itself(mut self) -> mut Fleet := self
pick(mut fleet: List[Ship], i: i64) -> mut Ship := fleet[i]
pair(mut ps: List[(i64, List[i64])], i: i64) -> mut (i64, List[i64]) := ps[i]
refuel(mut s: Ship) := s.fuel += 100
fleet := [Ship(1, [1]), Ship(2, [2])]
pick(fleet, 1).fuel = 9
pick(fleet, 1).points.append(3)
pick(fleet, 1).points[0] += 5
print(fleet)
s := mut pick(fleet, 1)
s.fuel += 1
s = Ship(5, [])
s.points.append(6)
print(fleet)
pick(fleet, 0) = Ship(7, [7, 8])
refuel(pick(fleet, 0))
print(fleet)
print(pick(fleet, 0))
own := pick(fleet, 0).copy()
own.fuel = 0
print(own.fuel, fleet[0].fuel)
f := Fleet([Ship(1, [1])], Ship(2, []))
f.at(0).fuel = 3
f.lead().points.append(4)
f.itself().flag.fuel = 8
f.itself().at(0).points.append(5)
print(f)
ps := [(1, [1]), (2, [2])]
pair(ps, 1)[0] = 20
pair(ps, 1)[1].append(3)
pair(ps, 0) = (10, [9])
print(ps)
)"),
                R"([Ship(fuel = 1, points = [1]), Ship(fuel = 9, points = [7, 3])]
[Ship(fuel = 1, points = [1]), Ship(fuel = 5, points = [6])]
[Ship(fuel = 107, points = [7, 8]), Ship(fuel = 5, points = [6])]
Ship(fuel = 107, points = [7, 8])
0 107
Fleet(ships = [Ship(fuel = 3, points = [1, 5])], flag = Ship(fuel = 8, points = [4]))
[(10, [9]), (20, [2, 3])]
)");
}

// Beside functions with nothing written, blanks, types and defaults left out, an `if`, a name, a loop and a list given
// back.
TEST(aWrittenMutStructMeetsTheOldRules) {
    CHECK_EQUAL(outputAtEveryLimit("writtenMutStructMeets", R"(Ship := struct
    fuel: i64
    points: List[i64]
Box[T] := struct
    item: T
    all: List[T]
    itself(mut self) -> mut Box[T] := self
box[T](mut bs: List[Box[T]], i: i64) -> mut Box[T] := bs[i]
boxed[T](mut bs: List[(T, Box[T])]) -> mut (T, Box[T]) := bs[0]
pick(mut fleet: List[Ship], i: i64) -> mut Ship := fleet[i]
bare(mut fleet, i) := fleet[i]
through(mut fleet: List[Ship], i: i64) -> mut Ship := bare(fleet, i)
back(mut fleet, i) := pick(fleet, i)
either(mut a, mut b, first: bool) -> mut Ship := if first then a else b
usual(mut fleet: List[Ship], i: i64 = 1) -> mut Ship := fleet[i]
second[T](mut ps: List[(i64, List[T])]) -> mut (i64, List[T]) := ps[1]
named(mut fleet: List[Ship]) -> mut Ship :=
    s := mut fleet[0]
    s.fuel += 1
    return s
found(mut fleet: List[Ship], above: i64) -> mut Ship :=
    for s in mut fleet do
        if s.fuel > above then return s
    return fleet[0]
points(mut fleet: List[Ship], i: i64) -> mut List[i64] := pick(fleet, i).points
fleet := [Ship(1, [1]), Ship(2, [2])]
through(fleet, 0).fuel = 10
back(fleet, 1).points.append(3)
usual(fleet).fuel = 20
usual(fleet, 0).points.append(4)
named(fleet).fuel *= 2
found(fleet, 21).points[0] = 50
points(fleet, 1).append(6)
print(fleet)
a := Ship(1, [])
b := Ship(2, [])
either(a, b, false).points.append(1)
either(a, b, true) = Ship(3, [3])
print(a, b)
picked := if a.fuel > 2 then mut pick(fleet, 0) else mut fleet[1]
picked.fuel = 0
pickOf := pick
pickOf(fleet, 1).fuel = 30
print(fleet)
halves := [(1, [0.5]), (2, [1.5])]
second(halves)[1].append(2.5)
second(halves)[0] = 3
print(halves)
boxes := [Box(1, [2]), Box(3, [4])]
box(boxes, 1).item = 5
box(boxes, 1).all.append(6)
boxes[0].itself().all[0] = 7
box(boxes, 0).itself().item = 8
print(boxes)
pairs := [(0.5, Box(1.5, [2.5]))]
boxed(pairs)[0] = 3.5
boxed(pairs)[1].all.append(4.5)
print(pairs)
)"),
                R"([Ship(fuel = 22, points = [50, 4]), Ship(fuel = 20, points = [2, 3, 6])]
Ship(fuel = 3, points = [3]) Ship(fuel = 2, points = [1])
[Ship(fuel = 0, points = [50, 4]), Ship(fuel = 30, points = [2, 3, 6])]
[(1, [0.5]), (3, [1.5, 2.5])]
[Box(item = 8, all = [7]), Box(item = 5, all = [4, 6])]
[(3.5, Box(item = 1.5, all = [2.5, 4.5]))]
)");
}

// The first line is known from the start, so a function changes what a call of itself gives back, or of one further
// down that calls it.
TEST(aWrittenMutStructIsKnownBeforeTheBody) {
    CHECK_EQUAL(outputAtEveryLimit("writtenMutStructEarly", R"(Ship := struct
    fuel: i64
    points: List[i64]
down(mut fleet: List[Ship], n: i64) -> mut Ship :=
    if n == 0 then return fleet[0]
    down(fleet, n - 1).fuel += n
    down(fleet, n - 1).points.append(n)
    return fleet[n]
even(mut a: Ship, mut b: Ship, n: i64) -> mut Ship :=
    if n == 0 then return a
    odd(a, b, n - 1).fuel += 10
    return odd(a, b, n - 1)
odd(mut a: Ship, mut b: Ship, n: i64) -> mut Ship :=
    if n == 0 then return b
    return even(a, b, n - 1)
fleet := [Ship(1, [1]), Ship(2, [2]), Ship(3, [3])]
down(fleet, 2).fuel = 30
print(fleet[0], fleet[1], fleet[2])
a := Ship(1, [])
b := Ship(2, [])
even(a, b, 1).points.append(5)
print(a, b)
even(a, b, 2) = Ship(7, [7])
print(a, b)
)"),
                R"(Ship(fuel = 3, points = [1, 1, 1]) Ship(fuel = 4, points = [2, 2]) Ship(fuel = 30, points = [3])
Ship(fuel = 1, points = []) Ship(fuel = 12, points = [5])
Ship(fuel = 7, points = [7]) Ship(fuel = 12, points = [5])
)");
}

// A struct with checks is checked after the change, and those around it, which only the function may know, or which the
// first line alone allows.
TEST(aWrittenMutStructIsCheckedAfterAChange) {
    const std::string source = R"(Ship := struct
    fuel: i64
    least: i64
    points: List[i64]
    check fuel > least
    itself(mut self) -> mut Ship := self
Fleet := struct
    ships: List[Ship]
    most: i64
    check ships[0].fuel < most
    ship(mut self, i: i64) -> mut Ship := self.ships[i]
set(mut s: Ship, n: i64) := s.fuel = n
pick(mut fleet: List[Ship], i: i64) -> mut Ship := fleet[i]
inner(mut all: List[Fleet], i: i64, j: i64) -> mut Ship := all[i].ships[j]
usual(mut all: List[Fleet], i: i64 = 1, j: i64 = 0) -> mut Ship := all[i].ships[j]
either(mut fleet: List[Ship], mut all: List[Fleet], first: bool) -> mut Ship :=
    if first then return fleet[1]
    return all[1].ships[0]
down(mut all: List[Fleet], n: i64) -> mut Ship :=
    if n == 0 then return all[1].ships[0]
    down(all, n - 1).fuel += 1
    return down(all, n - 1)
fleet := [Ship(5, 0, [1]), Ship(50, 10, [2])]
all := [Fleet([Ship(5, 0, [1])], 9), Fleet([Ship(50, 10, [2]), Ship(7, 6, [3])], 90)]
)";
    const std::string ship = "check failed: fuel > least";
    const std::string whole = "check failed: ships[0].fuel < most";
    const std::vector<std::pair<std::string, std::string>> cases = {
        {"pick(fleet, 1).fuel = 4\n", ship},     {"set(pick(fleet, 1), 4)\n", ship},
        {"fleet[1].itself().fuel = 4\n", ship},  {"s := mut pick(fleet, 1)\ns.fuel = 4\n", ship},
        {"all[1].ship(0).fuel = 4\n", ship},     {"all[1].ship(0).fuel = 95\n", whole},
        {"inner(all, 1, 0).fuel = 95\n", whole}, {"inner(all, 1, 0) = Ship(95, 0, [0])\n", whole},
        {"usual(all).fuel = 95\n", whole},       {"either(fleet, all, false).fuel = 95\n", whole},
        {"down(all, 2).fuel = 95\n", whole},     {"all[1].ship(0).fuel = 89\ndown(all, 1).points.append(1)\n", whole},
    };
    int number = 0;
    for (const auto& [line, failed] : cases) {
        const ProgramRun run =
            buildAndRun("writtenMutStructCheck" + std::to_string(number++), source + line + "print(fleet, all)\n");
        CHECK_EQUAL(line + std::to_string(run.exitCode), line + std::to_string(runtimeErrorExitCode));
        CHECK(run.errors.contains(failed));
        CHECK_EQUAL(run.output, "");
    }
    // `down(all, 2)` adds 1 in each of the two calls `down(all, 1)`, and 1 itself.
    CHECK_EQUAL(outputAtEveryLimit("writtenMutStructChecked", source + R"(pick(fleet, 0).fuel = 4
inner(all, 1, 0).fuel = 80
down(all, 2).points.append(1)
either(fleet, all, true).fuel = 95
print(fleet[0].fuel, fleet[1].fuel, all[1].ships[0].fuel, all[1].ships[0].points)
)"),
                "4 95 83 [2, 1]\n");
}
