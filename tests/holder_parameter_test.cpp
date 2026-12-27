#include "test.h"

#include "build_helpers.h"

// Structs and tuples holding lists, given to functions and with methods (docs/design/parameters.md): looked at where
// they lie, never copied, and changed there through `mut`. Every program runs on a checked heap, which finds a list
// never freed, freed twice, or read after it was freed. Messages: tests/messages/check/fail_holder_parameters.car and
// fail_holder_looks.car; two of one call that meet: call_apart_test.cpp.

namespace {

const std::string ship = R"(Ship := struct
    id: i64
    points: List[i64] = []

    total(self, more: i64 = 0) :=
        sum := self.id + more
        for p in self.points do sum += p
        return sum
    add(mut self, n: i64) -> i64 :=
        self.points.append(n)
        return self.points.len()
    join(mut self, other: Ship) :=
        for p in other.points do self.points.append(p)

size(ship: Ship) := ship.points.len()
grow(mut ship: Ship, n: i64) :=
    for i in 1 .. n do ship.points.append(i)
)";

} // namespace

// A variable's, an element, a look, one of two, and one with no name, freed after the call.
TEST(aFunctionLooksAtAStructHoldingAList) {
    CHECK_EQUAL(outputAtEveryLimit("holderLook", ship + R"(name(ship) := ship.id
both(a: Ship, b: Ship) := size(a) * 10 + size(b)
s := Ship(1, [1, 2])
print(size(s), name(s), s.total(), s.total(5), s)
print(size(Ship(3, [1, 2, 3])), Ship(3, [4]).total(), both(s, s))
fleet := [Ship(4, [5]), Ship(6)]
print(size(fleet[0]), fleet[last].total(), both(fleet[0], fleet[0]))
for item in fleet do print(name(item), item.total())
first := fleet[0]
print(size(first), first.total())
print(size(if fleet.len() > 5 then fleet[0] else fleet[1]), (if s.id == 1 then s else Ship(8)).total())
)"),
                R"(2 1 4 9 Ship(id = 1, points = [1, 2])
3 7 22
1 6 11
4 9
6 6
1 9
0 4
)");
}

// The caller's own, its elements moving as it grows: a variable, an element, each in turn, and a look.
TEST(aFunctionChangesAStructHoldingAList) {
    CHECK_EQUAL(outputAtEveryLimit("holderChange", ship + R"(s := Ship(1, [1, 2])
n := s.add(5)
print(n, s)
grow(s, 40)
print(size(s), s.total())
fleet := [Ship(4, [5]), Ship(6)]
grow(fleet[1], 2)
fleet[1].join(fleet[0])
fleet[0].join(s.copy())
for item in mut fleet do item.add(9)
last2 := mut fleet[last]
last2.add(7)
grow(last2, 1)
print(size(fleet[0]), fleet[1])
s.points.append(s.add(3))
s.points.append(s.points[0] + s.add(3))
print(s.points[43], s.points[44], s.points[45], s.points[46], size(s))
)"),
                R"(3 Ship(id = 1, points = [1, 2, 5])
43 829
45 Ship(id = 6, points = [1, 2, 5, 9, 7, 1])
3 44 3 47 47
)");
}

// What is replaced, traded or moved out inside is the caller's, the old lists freed once.
TEST(aFunctionGivesANewStructHoldingAList) {
    CHECK_EQUAL(outputAtEveryLimit("holderNew", ship + R"(renew(mut ship: Ship) := ship = Ship(9, [9, 9])
empty(mut ship: Ship) := ship.points = []
swapPoints(mut a: Ship, mut b: Ship) := a.points, b.points = b.points, a.points
swapShips(mut a: Ship, mut b: Ship) := a, b = b, a
store(mut ship: Ship, mut log: List[Ship]) :=
    log.append(ship)
    ship = Ship(0)
storePoints(mut ship: Ship, mut log: List[List[i64]]) :=
    log.append(ship.points)
    ship.points = [ship.id]

remake(mut ship: Ship) -> i64 :=
    ship = Ship(8, [8])
    return 5

a, b := Ship(1, [1]), Ship(2, [2, 2])
swapPoints(a, b)
print(a, b)
swapShips(a, b)
print(a, b)
log := [Ship(5)]
rows := [[0]]
store(a, log)
storePoints(b, rows)
print(a, b, rows)
print(log)
renew(a)
empty(b)
print(a, b)
fleet := [Ship(1, [1]), Ship(2)]
swapShips(fleet[0], fleet[1])
store(fleet[1], log)
renew(fleet[0])
print(fleet, log.len())
b.points.append(remake(b))
print(b)
)"),
                R"(Ship(id = 1, points = [2, 2]) Ship(id = 2, points = [1])
Ship(id = 2, points = [1]) Ship(id = 1, points = [2, 2])
Ship(id = 0, points = []) Ship(id = 1, points = [1]) [[0], [2, 2]]
[Ship(id = 5, points = []), Ship(id = 2, points = [1])]
Ship(id = 9, points = [9, 9]) Ship(id = 1, points = [])
[Ship(id = 9, points = [9, 9]), Ship(id = 0, points = [])] 3
Ship(id = 8, points = [8, 5])
)");
}

TEST(aFunctionTakesATupleHoldingLists) {
    CHECK_EQUAL(outputAtEveryLimit("holderTuple", R"(first(pair: (List[i64], i64)) := pair[0][0] + pair[1]
push(mut pair: (List[i64], i64)) :=
    pair[0].append(pair[1])
    pair[1] += 1
fill(mut x: ((List[i64], i64), List[List[i64]])) :=
    push(x[0])
    x[1][0].append(5)
    x[1].append([6])

pair := ([1, 2], 3)
push(pair)
print(first(pair), pair, first(([5], 1)))
deep := (([1], 2), [[3]])
fill(deep)
print(deep, first(deep[0]))
)"),
                R"(5 ([1, 2, 3], 4) 6
(([1, 2], 3), [[3, 5], [6]]) 4
)");
}

// Every other way a function comes by its parameter's type, or is come by itself.
TEST(anyFunctionMayTakeAStructHoldingAList) {
    CHECK_EQUAL(outputAtEveryLimit("holderKinds", R"(Stack[T] := struct
    tag: T
    rows: List[i64]
    push(mut self, n: i64) := self.rows.append(n)
    sum(self) -> i64 :=
        total := 0
        for row in self.rows do total += row
        return total
Base := struct
    points: List[i64]
    count(self) := self.points.len()
    add(mut self, n: i64) := self.points.append(n)
Ship := struct
    use base: Base
    id: i64
Pushed := interface
    push(mut self, n: i64)

(a: Ship) + (b: Ship) := a.count() + b.count()
fill(mut p: Pushed) :=
    p.push(1)
    p.push(2)
tagOf[T](s: Stack[T]) := s.tag
change(mut s: Stack) := s.push(9)
larger(a, b) := if a.sum() > b.sum() then 1 else 2
fillDown(mut s: Stack[f64], n: i64) -> i64 :=
    if n == 0 then return s.sum()
    s.push(n)
    return fillDown(s, n - 1)
sumDown(s: Stack[f64], n: i64) -> i64 := if n == 0 then s.sum() else sumDown(s, n - 1)
apply(f: Stack[f64] -> i64, s: Stack[f64]) := f(s)
scaled(s: Stack[f64], by2: bool = true, more: List[i64] = [1, 2]) := (if by2 then 2 else 1) * s.sum() + more.len()

s := Stack(0.5, [1])
s.push(3)
fill(s)
change(s)
print(s, s.sum(), tagOf(s), larger(s, Stack(true, [100])))
print(fillDown(s, 5), sumDown(s, 5), apply(t => t.rows.len(), s))
print(scaled(s), scaled(more = [4], s = s, by2 = false))
ship := Ship(points = [1, 2], id = 3)
ship.add(4)
print(ship.count(), ship.base.count(), ship + ship)
)"),
                R"(Stack(tag = 0.5, rows = [1, 3, 1, 2, 9]) 16 0.5 2
31 31 10
64 32
3 3 6
)");
}

// A struct in a list is read where it lies when it is large, so the call that empties the list gets a copy made first.
TEST(aLargeElementOutlivesItsListInACall) {
    CHECK_EQUAL(outputAtEveryLimit("holderLarge", R"(Big := struct
    a: i64
    b: i64
    c: i64
    d: i64
    e: i64
Ship := struct
    id: i64
    bigs: List[Big]
    wipe(mut self, kept: Big) -> i64 :=
        self.bigs = []
        self.bigs.append(Big(0, 0, 0, 0, 0))
        return kept.a + kept.e
    empty(mut self) -> i64 :=
        self.bigs.clear()
        self.bigs.shrinkToFit()
        other := [Big(9, 9, 9, 9, 9)]
        return other.len()

make() := Big(1, 2, 3, 4, 5)
show(b: Big, n: i64) := print(b, n)
replace(mut ship: Ship, kept: Big) :=
    ship = Ship(0, [])
    print(kept)

ships := [Ship(1, [make()]), Ship(2, [make()])]
print(ships[0].wipe(ships[0].bigs[0]), ships[0].bigs.len())
show(ships[1].bigs[0], ships[1].empty())
ship := Ship(5, [make()])
replace(ship, ship.bigs[0])
ship.bigs.append(make())
pair := (ship.bigs[0], ship.empty())
print(pair)
)"),
                R"(6 1
Big(a = 1, b = 2, c = 3, d = 4, e = 5) 1
Big(a = 1, b = 2, c = 3, d = 4, e = 5)
(Big(a = 1, b = 2, c = 3, d = 4, e = 5), 1)
)");
}

// What lies among the struct's own numbers stays where it is, whatever the function does: a field, and its list itself.
TEST(aLookAtAFieldOutlivesTheCall) {
    CHECK_EQUAL(outputAtEveryLimit("holderLooks", ship + R"(Point := struct
    x: i64
Boat := struct
    at: Point
    points: List[i64]
    add(mut self, n: i64) -> i64 :=
        self.points.append(n)
        return self.points.len()

boat := Boat(Point(1), [1])
at := mut boat.at
points := mut boat.points
boat.add(2)
at.x = 4
print(points, boat.at)
boat.at.x = boat.add(3)
boat.at.x += boat.add(4)
print(boat)
fleet := [Ship(1, [1]), Ship(2)]
seen := mut fleet[0]
grow(fleet[0], 2)
grow(fleet[1], 2)
fleet[0].id = fleet[1].add(3)
print(seen)
)"),
                R"([1, 2] Point(x = 4)
Boat(at = Point(x = 7), points = [1, 2, 3, 4])
Ship(id = 3, points = [1, 1, 2])
)");
}
