#include "test.h"

#include "build_helpers.h"

// Structs and tuples holding lists, given back by the function they were given to (docs/design/returned-lists.md): the
// caller looks at them where they lie. Every program runs on a checked heap, which finds a list never freed, freed
// twice, or read after it was freed. Messages: tests/messages/check/fail_returned_holder_looks.car.

// Every change of what was given shows through a look with `mut`, a list's size too: it looks at the struct, not into
// it.
TEST(aFunctionGivesBackAStructItWasGiven) {
    CHECK_EQUAL(outputAtEveryLimit("returnedHolderLook", R"(Ship := struct
    fuel: i64
    points: List[i64]
slower(x, y) := if x.fuel < y.fuel then x else y
slowest(mut x: Ship, mut y: Ship) := if x.fuel < y.fuel then x else y
same[T](x: T) := x

a := Ship(10, [1, 2])
b := Ship(20, [3])
s := mut slowest(a, b)
a.fuel = 5
a.points[0] = 9
a.points.append(7)
print(s, s.fuel, s.points[last], s.points.len())
b.points.append(4)
b.fuel = 6
t := slower(b, Ship(30, [8]))
print(t, a, b)
mine := slower(a, b).copy()
mine.points.append(1)
print(mine, a)
print(same(a), same(same(b)).points, same(Ship(1, [2])))
a = Ship(0, [])
print(a, slower(a, b).fuel)
)"),
                R"(Ship(fuel = 5, points = [9, 2, 7]) 5 7 3
Ship(fuel = 6, points = [3, 4]) Ship(fuel = 5, points = [9, 2, 7]) Ship(fuel = 6, points = [3, 4])
Ship(fuel = 5, points = [9, 2, 7, 1]) Ship(fuel = 5, points = [9, 2, 7])
Ship(fuel = 5, points = [9, 2, 7]) [3, 4] Ship(fuel = 1, points = [2])
Ship(fuel = 0, points = []) 0
)");
}

// One it was given or a new one, which is freed after its last use; in loops, where each round makes one anew.
TEST(aFunctionGivesBackAStructInputOrANewOne) {
    CHECK_EQUAL(outputAtEveryLimit("returnedHolderLookOrNew", R"(Ship := struct
    fuel: i64
    points: List[i64]
orNew(ship: Ship) := if ship.fuel > 1 then ship else Ship(1, [0])
upTo(ship: Ship, n: i64) :=
    if ship.points.len() >= n then return ship
    more := ship.copy()
    while more.points.len() < n do more.points.append(n)
    return more

a := Ship(3, [1])
empty := Ship(0, [])
a.fuel = 4
kept := orNew(a)
new := orNew(empty)
print(kept, new, orNew(empty).points, orNew(a).fuel)
for n in 1 .. 4 do
    s := upTo(a, n)
    if n == 3 then continue
    print(s)
orNew(empty)
print(a, empty)
)"),
                R"(Ship(fuel = 4, points = [1]) Ship(fuel = 1, points = [0]) [0] 4
Ship(fuel = 4, points = [1])
Ship(fuel = 4, points = [1, 2])
Ship(fuel = 4, points = [1, 4, 4, 4])
Ship(fuel = 4, points = [1]) Ship(fuel = 0, points = [])
)");
}

// One made for the call lasts as long as what may be it; a function's own is handed over, whichever it was.
TEST(aReturnedStructLookKeepsItsListsAlive) {
    CHECK_EQUAL(outputAtEveryLimit("returnedHolderLookLives", R"(Ship := struct
    fuel: i64
    points: List[i64]
slower(x, y) := if x.fuel < y.fuel then x else y
made(n) := Ship(n, [n, n])
slowest(a, b, c) := slower(slower(a, b), c)
orMine(ship: Ship, n: i64) :=
    mine := made(n)
    best := slower(mine, ship)
    print(best.fuel)
    return best
either(ship, n) :=
    mine := made(n)
    return if n > 2 then mine else ship
ofTwo(n: i64) -> Ship := slower(made(n), made(3))
branches(ship, n) :=
    if n > 0 then
        best := slower(made(n), ship)
    else
        best := Ship(n, [])
    return best

s := slower(made(1), made(2))
print(s, s.points)
print(slowest(made(3), made(2), made(4)), slowest(s, made(5), made(0)))
a := Ship(4, [1])
print(orMine(a, 1), orMine(a, 6))
print(either(a, 1), either(a, 3))
x := ofTwo(1)
x.points.append(5)
print(x, ofTwo(9))
print(branches(a, 1), branches(a, 8), branches(a, 0))
a.points.append(2)
print(a)
)"),
                R"(Ship(fuel = 1, points = [1, 1]) [1, 1]
Ship(fuel = 2, points = [2, 2]) Ship(fuel = 0, points = [0, 0])
1
4
Ship(fuel = 1, points = [1, 1]) Ship(fuel = 4, points = [1])
Ship(fuel = 4, points = [1]) Ship(fuel = 3, points = [3, 3])
Ship(fuel = 1, points = [1, 1, 5]) Ship(fuel = 3, points = [3, 3])
Ship(fuel = 1, points = [1, 1]) Ship(fuel = 4, points = [1]) Ship(fuel = 0, points = [])
Ship(fuel = 4, points = [1, 2])
)");
}

// Elements, fields and choices as inputs, and the result picked by an `if`.
TEST(aReturnedStructLookMeetsOtherLooks) {
    CHECK_EQUAL(outputAtEveryLimit("returnedHolderLookMeets", R"(Ship := struct
    fuel: i64
    points: List[i64]
Fleet := struct
    name: i64
    lead: Ship
slower(x, y) := if x.fuel < y.fuel then x else y
ships := [Ship(5, [1]), Ship(2, [2]), Ship(9, [3])]
fleet := Fleet(1, Ship(4, [4]))
ships[1].fuel = 3
ships[1].points.append(6)
s := slower(ships[0], ships[1])
print(s)
fleet.lead.fuel = 1
t := slower(fleet.lead, ships[2])
print(t, fleet)
for i in 0 .. 2 do
    if i == 0 then
        u := slower(ships[i], fleet.lead)
    elif i == 1 then
        u := ships[i]
    else
        u := Ship(i, [i])
    print(u)
ships[0].fuel = 6
v := if ships.len() > 1 then slower(ships[0], ships[2]) else fleet.lead
print(v, slower(if v.fuel > 1 then ships[2] else ships[1], ships[0]))
points := slower(ships[0], ships[2]).points
print(points)
for x in slower(ships[1], ships[2]).points do print(x)
for ship in ships do print(slower(ship, fleet.lead).fuel)
)"),
                R"(Ship(fuel = 3, points = [2, 6])
Ship(fuel = 1, points = [4]) Fleet(name = 1, lead = Ship(fuel = 1, points = [4]))
Ship(fuel = 1, points = [4])
Ship(fuel = 3, points = [2, 6])
Ship(fuel = 2, points = [2])
Ship(fuel = 6, points = [1]) Ship(fuel = 6, points = [1])
[1]
2
6
1
1
1
)");
}

// Tuples, methods, operators, `mut` inputs, defaults left out, unnamed functions, and a struct of many numbers.
TEST(everyKindOfFunctionGivesBackAStructInput) {
    CHECK_EQUAL(outputAtEveryLimit("returnedHolderLookKinds", R"(Ship := struct
    fuel: i64
    points: List[i64]

    itself(self) := self
    over(self, other: Ship) := if self.fuel > other.fuel then self else other
(a: Ship) * (b: Ship) := if a.points.len() > b.points.len() then a else b
burn(mut ship: Ship, n: i64) :=
    ship.fuel -= n
    ship.points.append(n)
    return ship
orElse(ship: Ship, other: Ship = Ship(0, [7]), n: i64 = 1) := if ship.fuel > n then ship else other
same(x) := x
longer(p, q) := if p[0].len() > q[0].len() then p else q
chosen(f, a, b) := f(a, b).fuel
World := struct
    size: (f64, f64, f64, f64, f64)
    ships: List[Ship]
larger(mut a: World, mut b: World) := if a.size[0] > b.size[0] then a else b
grow(mut w: World) :=
    w.size[0] = 9.0
    return 1.0
added(size: (f64, f64, f64, f64, f64), n: f64) := size[0] + n

a, b := Ship(5, [1]), Ship(8, [2, 3])
print(a.itself(), a.over(b), a * b)
more := burn(a, 1)
print(more, more.points.len())
a.points.append(9)
print(a)
print(orElse(a), orElse(a, n = 6), orElse(a, b, 6))
other := orElse(a, n = 9)
print(other)
pair := ([1, 2], 3)
print(same(pair), longer(pair, ([4], 5)), longer(([1], 0), pair)[1])
print(chosen((x, y) => if x.fuel > y.fuel then x else y, a, b))
w := World((1.0, 2.0, 3.0, 4.0, 5.0), [a.copy()])
low := World((0.5, 0.0, 0.0, 0.0, 0.0), [])
big := mut larger(w, low)
w.size[4] = 6.0
w.ships.append(Ship(1, []))
print(big)
print(added(big.size, grow(w)), big.size[0])
)"),
                R"(Ship(fuel = 5, points = [1]) Ship(fuel = 8, points = [2, 3]) Ship(fuel = 8, points = [2, 3])
Ship(fuel = 4, points = [1, 1]) 2
Ship(fuel = 4, points = [1, 1, 9])
Ship(fuel = 4, points = [1, 1, 9]) Ship(fuel = 0, points = [7]) Ship(fuel = 8, points = [2, 3])
Ship(fuel = 0, points = [7])
([1, 2], 3) ([1, 2], 3) 3
8
World(size = (1.0, 2.0, 3.0, 4.0, 6.0), ships = [Ship(fuel = 4, points = [1, 1, 9]), Ship(fuel = 1, points = [])])
2.0 9.0
)");
}

// A function calling itself, also before a `return` says it gives back an input.
TEST(aReturnedStructLookComesFromAFunctionCallingItself) {
    CHECK_EQUAL(outputAtEveryLimit("returnedHolderLookItself", R"(Ship := struct
    fuel: i64
    points: List[i64]
swapped(a, b, n: i64) :=
    if n == 0 then return a
    return swapped(b, a, n - 1)
grow(ship: Ship, n: i64) :=
    if ship.points.len() >= n then return ship
    more := ship.copy()
    more.points.append(n)
    return grow(more, n)
early(ship: Ship, n: i64) :=
    if n == 0 then return Ship(0, [0])
    if n > 1 then
        mine := Ship(n, [n, n])
        return early(mine, n - 1)
    return ship
late(a: Ship, b: Ship, n: i64) :=
    if n == 0 then return a
    rest := late(b, a, n - 1).copy()
    rest.points.append(n)
    if rest.points.len() > 2 then return rest
    return b
build(n: i64) :=
    if n == 0 then return Ship(0, [])
    ship := build(n - 1)
    ship.points.append(n)
    return ship

a, b := Ship(1, [1]), Ship(2, [2, 2])
b.fuel = 3
one := swapped(a, b, 3)
print(one, swapped(a, b, 2))
print(grow(a, 1), grow(a, 3), grow(Ship(0, []), 2))
print(early(a, 0), early(a, 1), early(a, 3))
print(late(a, b, 1), late(b, a, 1))
print(build(3))
)"),
                R"(Ship(fuel = 3, points = [2, 2]) Ship(fuel = 1, points = [1])
Ship(fuel = 1, points = [1]) Ship(fuel = 1, points = [1, 3, 3]) Ship(fuel = 0, points = [2, 2])
Ship(fuel = 0, points = [0]) Ship(fuel = 1, points = [1]) Ship(fuel = 2, points = [2, 2])
Ship(fuel = 3, points = [2, 2, 1]) Ship(fuel = 1, points = [1])
Ship(fuel = 0, points = [1, 2, 3])
)");
}

// The same for a list: what the call gives is the caller's once, whether it was the function's own or new.
TEST(aListComesFromACallBeforeAnInputIsGivenBack) {
    CHECK_EQUAL(outputAtEveryLimit("returnedLookEarly", R"(early(xs: List[i64], n: i64) :=
    if n == 0 then return [0]
    if n > 1 then
        mine := [n, n]
        return early(mine, n - 1)
    return xs
earlyNew(xs: List[i64], n: i64) :=
    if n == 0 then return [0]
    if n > 1 then
        mine := [n]
        return earlyNew(mine, n - 2)
    return xs
print(early([1], 0), early([1], 1), early([1], 3), earlyNew([1], 2), earlyNew([1], 3))
)"),
                R"([0] [1] [2, 2] [0] [3]
)");
}
