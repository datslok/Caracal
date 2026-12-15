#include "test.h"

#include "build_helpers.h"

// Parts of what a function was given, given back (docs/design/returned-lists.md): the caller looks at them where they
// lie. Every program runs on a checked heap, which finds a list never freed, freed twice, or read after it was freed.
// Messages: tests/messages/check/fail_returned_parts.car.

// A list or a struct inside what was given, by fields, positions, methods and operators: later changes show.
TEST(aFunctionGivesBackAPartOfAnInput) {
    CHECK_EQUAL(outputAtEveryLimit("returnedParts", R"(Ship := struct
    fuel: i64
    points: List[i64]
    trail: List[u8]

    path(self) := self.points
Fleet := struct
    lead: Ship
    ships: List[Ship]
track(ship) := ship.points
wake(ship: Ship) := ship.trail
first(grid) := grid[0]
pick(fleet, i) := fleet[i]
lead(fleet: Fleet) := fleet.lead
deep(fleet: Fleet, i) := fleet.ships[i].points
half(pair, second) := if second then pair[1] else pair[0]
head[T](xs: List[T]) := xs[0]
(a: Ship) * (i: i64) := a.points

a := Ship(10, [1, 2], [3])
points := track(a)
a.fuel = 5
a.points[0] = 7
a.trail.append(4)
print(points, len(points), points[last], wake(a), a.path(), a * 2)
a.points.append(8)
print(track(a), a)

grid := [[1], [2, 3]]
row := first(grid)
grid[0][0] = 6
print(row, first(grid), pick(grid, 1), head(grid))
grid.append([9])
print(pick(grid, 2))

fleet := Fleet(Ship(1, [1], []), [Ship(2, [2], [2]), Ship(3, [3], [3])])
s := pick(fleet.ships, 1)
fleet.ships[1].fuel = 30
fleet.ships[1].points.append(33)
print(s, s.fuel, s.points)
fleet.ships[1] = Ship(4, [4, 4], [])
print(s, head(fleet.ships))
l := lead(fleet)
fleet.lead.fuel = 11
fleet.ships.append(Ship(5, [], []))
print(l, deep(fleet, 0), deep(fleet, 1))
pair := ([1], [2, 2])
print(half(pair, true), half(pair, false))
mine := pick(fleet.ships, 0).copy()
mine.points.append(1)
print(mine, fleet.ships[0], track(Ship(1, [5, 5], [])), track(mine.copy()).copy())
)"),
                R"([7, 2] 2 2 [3, 4] [7, 2] [7, 2]
[7, 2, 8] Ship(fuel = 5, points = [7, 2, 8], trail = [3, 4])
[6] [6] [2, 3] [6]
[9]
Ship(fuel = 30, points = [3, 33], trail = [3]) 30 [3, 33]
Ship(fuel = 4, points = [4, 4], trail = []) Ship(fuel = 2, points = [2], trail = [2])
Ship(fuel = 11, points = [1], trail = []) [2] [4, 4]
[2, 2] [1]
Ship(fuel = 2, points = [2, 1], trail = [2]) Ship(fuel = 2, points = [2], trail = [2]) [5, 5] [2, 1]
)");
}

// Found by a loop, named in a branch, of a `mut` input, beside a new one or a part of the function's own.
TEST(aReturnedPartIsFoundOrPickedOrNew) {
    CHECK_EQUAL(outputAtEveryLimit("returnedPartsFound", R"(Ship := struct
    fuel: i64
    points: List[i64]
fuelled(fleet, n) :=
    for s in fleet do
        if s.fuel > n then return s
    return fleet[0]
orNew(fleet: List[Ship], n) :=
    for s in fleet do
        if s.fuel == n then return s
    return Ship(n, [n, n])
longRow(grid, n) :=
    for row in grid do
        if len(row) >= n then return row
    return []
named(grid, i) :=
    if i > 0 then
        row := grid[i]
    else
        row := [0]
    return row
refuel(mut fleet: List[Ship], i) :=
    ship := mut fleet[i]
    ship.fuel += 1
    ship.points.append(ship.fuel)
    return ship
refill(mut ship: Ship) :=
    ship.points = [ship.fuel]
    return ship.points
trim(mut ship: Ship) :=
    points := ship.points
    ship.points = [0]
    return points
either(ship, n) :=
    mine := Ship(n, [n])
    return if n > 2 then mine.points else ship.points
slower(x, y) := if x.fuel < y.fuel then x else y
longer(a, b) := if len(a) > len(b) then a else b
slowestOf(fleet, n) :=
    mine := (Ship(n, [n]), [n, n])
    best := slower(mine[0], slower(fleet[0], fleet[1]))
    return best
longOf(ship, n) :=
    mine := (Ship(n, [n, n]), [n])
    return longer(ship.points, mine[0].points)
through(fleet, n) := slower(fleet[0], Ship(n, [n])).points

fleet := [Ship(1, [1]), Ship(5, [5]), Ship(9, [9])]
f := fuelled(fleet, 3)
fleet[1].points.append(6)
print(f, fuelled(fleet, 20).points)
for n in [5, 7] do
    s := orNew(fleet, n)
    fleet[1].fuel = 6
    print(s)
fleet[1].fuel = 5
for x in orNew(fleet, 8).points do print(x)
grid := [[1], [2, 3]]
print(longRow(grid, 2), longRow(grid, 1), longRow(grid, 5), named(grid, 1), named(grid, 0))
r := refuel(fleet, 2)
fleet[2].fuel += 10
print(r)
print(refuel(fleet, 0).points)
a := Ship(3, [1, 2])
print(refill(a), a)
print(either(a, 1), either(a, 4), a)
print(slowestOf(fleet, 0), slowestOf(fleet, 100), longOf(a, 4), longOf(Ship(0, [1, 2, 3]), 4))
print(trim(a), a)
print(through(fleet, 0), through(fleet, 50), fleet[0], a)
)"),
                R"(Ship(fuel = 5, points = [5, 6]) [1]
Ship(fuel = 6, points = [5, 6])
Ship(fuel = 7, points = [7, 7])
8
8
[2, 3] [1] [] [2, 3] [0]
Ship(fuel = 20, points = [9, 10])
[1, 2]
[3] Ship(fuel = 3, points = [3])
[3] [4] Ship(fuel = 3, points = [3])
Ship(fuel = 0, points = [0]) Ship(fuel = 2, points = [1, 2]) [4, 4] [1, 2, 3]
[0] Ship(fuel = 3, points = [0])
[0] [1, 2] Ship(fuel = 2, points = [1, 2]) Ship(fuel = 3, points = [0])
)");
}

// Also before a `return` says which part it gives back, where a part of the function's own may be it.
TEST(aReturnedPartComesFromAFunctionCallingItself) {
    CHECK_EQUAL(outputAtEveryLimit("returnedPartsItself", R"(Ship := struct
    fuel: i64
    points: List[i64]
Fleet := struct
    name: i64
    lead: Ship
    spare: Ship
early(ship: Ship, n: i64) :=
    if n == 0 then return [0]
    if n > 1 then
        mine := Ship(n, [n, n])
        return early(mine, n - 1)
    return ship.points
earlyLead(fleet: Fleet, n: i64) :=
    if n == 0 then return Ship(0, [0])
    if n > 1 then
        mine := Fleet(n, Ship(n, [n]), Ship(n + 1, [n, n]))
        return earlyLead(mine, n - 1)
    return if fleet.name > 2 then fleet.lead else fleet.spare
search(fleet, n: i64, i: i64) :=
    if fleet[i].fuel == n or i == len(fleet) - 1 then return fleet[i]
    return search(fleet, n, i + 1)
swapped(fleet: Fleet, x: Ship, n: i64) :=
    if n == 0 then return x
    return swapped(fleet, if n == 1 then fleet.lead else fleet.spare, n - 1)
last2(xs: List[List[i64]], n: i64) :=
    if n == 0 then return xs[0]
    more := last2(xs, n - 1).copy()
    more.append(n)
    return more

a := Ship(1, [1])
print(early(a, 0), early(a, 1), early(a, 3))
fleet := Fleet(1, Ship(7, [7]), Ship(8, [8, 8]))
other := Fleet(3, Ship(6, [6]), Ship(5, [5]))
print(earlyLead(fleet, 0), earlyLead(fleet, 1), earlyLead(other, 1), earlyLead(fleet, 4))
ships := [Ship(1, [1]), Ship(2, [2]), Ship(3, [3])]
s := search(ships, 2, 0)
ships[1].points.append(4)
print(s, search(ships, 9, 0))
print(swapped(fleet, a, 0), swapped(fleet, a, 1), swapped(fleet, a, 2))
grid := [[5], [6]]
print(last2(grid, 0), last2(grid, 2), grid)
)"),
                R"([0] [1] [2, 2]
Ship(fuel = 0, points = [0]) Ship(fuel = 8, points = [8, 8]) Ship(fuel = 6, points = [6]) Ship(fuel = 3, points = [2, 2])
Ship(fuel = 2, points = [2, 4]) Ship(fuel = 3, points = [3])
Ship(fuel = 1, points = [1]) Ship(fuel = 7, points = [7]) Ship(fuel = 7, points = [7])
[5] [5, 1, 2] [[5], [6]]
)");
}

// In loops, branches and calls changing another part, of a list made for the call, and in a large struct.
TEST(aReturnedPartMeetsTheOldRules) {
    CHECK_EQUAL(outputAtEveryLimit("returnedPartsMeet", R"(Ship := struct
    fuel: i64
    points: List[i64]
    spare: List[i64]
World := struct
    size: (f64, f64, f64, f64, f64)
    ships: List[Ship]
track(ship) := ship.points
pick(fleet, i) := fleet[i]
world(ws, i) := ws[i]
made(n) := Ship(n, [n], [n, n])
fleetOf(n) := [made(n), made(n + 1)]
addAll(mut xs: List[i64], ys: List[i64]) :=
    for y in ys do xs.append(y)
size(w: World) := w.size
asked(f, fleet) := f(fleet).fuel

a := made(1)
fleet := fleetOf(2)
addAll(a.spare, track(a))
addAll(a.points, track(fleet[0]))
print(a)
for x in track(a) do print(x)
for i in 0 .. 1 do
    p := pick(fleet, i)
    if i == 0 then continue
    print(p)
best := if a.fuel > 0 then track(a) else track(fleet[1])
a.fuel = 0
print(best)
if a.fuel > 0 then
    seen := track(a)
else
    seen := pick(fleet, 1).spare
print(seen, pick(fleetOf(7), 1), track(pick(fleetOf(8), 0)))
kept := pick(fleetOf(5), 1)
print(kept)
grid := [track(a).copy(), pick([[1], [2]], 1).copy()]
print(grid, asked(f => pick(f, 1), fleet), track(a)[0] + pick(fleet, 1).points[0])
ws := [World((1.0, 2.0, 3.0, 4.0, 5.0), [made(1)]), World((6.0, 7.0, 8.0, 9.0, 0.0), fleetOf(3))]
w := world(ws, 1)
ws[1].size[0] = 0.5
ws[1].ships.append(made(9))
print(w.size, len(w.ships), pick(w.ships, 2), world(ws, 0))
moved := fleet
print(pick(moved, 0))
pick(moved, 0)
track(a)
)"),
                R"(Ship(fuel = 1, points = [1, 2], spare = [1, 1, 1])
1
2
Ship(fuel = 3, points = [3], spare = [3, 3])
[1, 2]
[3, 3] Ship(fuel = 8, points = [8], spare = [8, 8]) [8]
Ship(fuel = 6, points = [6], spare = [6, 6])
[[1, 2], [2]] 3 4
(0.5, 7.0, 8.0, 9.0, 0.0) 3 Ship(fuel = 9, points = [9], spare = [9, 9]) World(size = (1.0, 2.0, 3.0, 4.0, 5.0), ships = [Ship(fuel = 1, points = [1], spare = [1, 1])])
Ship(fuel = 2, points = [2], spare = [2, 2])
)");
}

// Through functions that only hand it on, that may give a new one, that call each other or leave a default out.
TEST(aReturnedPartGoesOnThroughOtherFunctions) {
    CHECK_EQUAL(outputAtEveryLimit("returnedPartsThrough", R"(Ship := struct
    fuel: i64
    points: List[i64]
World := struct
    name: i64
    rows: List[List[i64]]
    ships: List[Ship]
    best: (Ship, i64)
rowsOf(w) := w.rows
first(grid) := grid[0]
cell(w) := first(rowsOf(w))
bestOf(w) := w.best[0]
bestPoints(w) := bestOf(w).points
pick(fleet, i) := fleet[i]
pickPoints(w, i) := pick(w.ships, i).points
orNew(w, n) := if w.name > n then w.best[0] else Ship(n, [n])
orNewPoints(w, n) := orNew(w, n).points
orOne(w, n) :=
    if w.name > n then return ([1, 2], 0)
    return (w.rows[0].copy(), n)
isEven(w: World, n: i64) :=
    if n == 0 then return w.rows
    return isOdd(w, n - 1)
isOdd(w: World, n: i64) :=
    if n == 0 then return w.rows
    return isEven(w, n - 1)
orNewLater(w, n) :=
    if w.name > n then return w.best[0]
    return Ship(n, [n, 0])
orNewLaterPoints(w, n) := orNewLater(w, n).points
orPair(pair: (List[i64], i64), n) :=
    if n > 0 then return ([n, n], 0)
    return pair
orPairPoints(pair, n) := orPair(pair, n)[0]
second(w: World, i: i64 = 1, extra: List[i64] = [7]) := if i < len(w.ships) then w.ships[i].points else extra
slower(x, y) := if x.fuel < y.fuel then x else y
mineOrParts(w, n) :=
    mine := World(n, [[n]], [], (Ship(n, [n, n]), n))
    return slower(bestOf(mine), bestOf(w))
minePoints(w, n) :=
    mine := World(n, [[n]], [], (Ship(n, [n, n]), n))
    s := if n > 3 then mine.best[0] else w.best[0]
    return s.points
total(xs: List[i64]) :=
    sum := 0
    for x in xs do sum += x
    return sum
refuel(mut ship: Ship, n: i64) :=
    ship.fuel += n
    ship.points.append(n)

w := World(2, [[1, 2], [3]], [Ship(1, [1]), Ship(2, [2])], (Ship(5, [5]), 6))
other := World(0, [[9]], [], (Ship(8, [8]), 1))
print(cell(w), bestPoints(w), pickPoints(w, 1), orNewPoints(w, 1), orNewPoints(w, 9), orOne(w, 1), orOne(w, 3))
print(orNewLaterPoints(w, 1), orNewLaterPoints(w, 9), orPairPoints(([3], 4), 0), orPairPoints(([3], 4), 7))
print(isEven(w, 3), second(w), second(w, 5), second(w, 0))
print(mineOrParts(w, 1), mineOrParts(w, 9), minePoints(w, 1), minePoints(w, 4))
print(bestPoints(if w.name > 1 then other else w), total(cell(w)), w.best, other.ships)
b := bestOf(w)
refuel(w.best[0], 3)
refuel(w.ships[0], total(bestPoints(w)))
print(b, pickPoints(w, 0))
for i in 0 .. 1 do
    for p in pickPoints(w, i) do
        w.ships[i].fuel += p
print(w.ships)
row := cell(w)
w.name = total(row)
print(w.name, row)
)"),
                R"([1, 2] [5] [2] [5] [9] ([1, 2], 0) ([1, 2], 3)
[5] [9, 0] [3] [7, 7]
[[1, 2], [3]] [2] [7] [1]
Ship(fuel = 1, points = [1, 1]) Ship(fuel = 5, points = [5]) [5] [4, 4]
[8] 3 (Ship(fuel = 5, points = [5]), 6) []
Ship(fuel = 8, points = [5, 3]) [1, 8]
[Ship(fuel = 18, points = [1, 8]), Ship(fuel = 4, points = [2])]
3 [1, 2]
)");
}

// An element of a list with no name, given to a function that may give it back: the whole list lasts as long as the
// result, and its lists are freed once.
TEST(anElementOfANamelessListIsGivenBack) {
    CHECK_EQUAL(outputAtEveryLimit("namelessElementGiven", R"(Ship := struct
    id: i64
    points: List[i64]
    rows: List[List[i64]] = []
made(n: i64) := [[n, 5], [n, n + 1, 7], []]
fleet(n: i64) := [Ship(n, [n, 5], [[n]]), Ship(2, [n])]
shipOf(n: i64) := Ship(n, [4], [[n, 6], [n]])
longer(xs, ys) := if len(xs) > len(ys) then xs else ys
same(xs: List[i64]) -> look List[i64] := xs
lighter(a: Ship, b: Ship) := if a.id < b.id then a else b
apply(f: List[i64] -> look List[i64], n: i64) := print(f(made(n)[1]))
first(rows: List[List[i64]]) := rows[0]
print(longer(made(1)[0], [1]))
print(longer([8, 8, 8], made(1)[0]))
print(longer(made(2)[0], made(3)[1]))
longer(made(1)[0], [1])
x := longer(made(4)[1], [1])
for i in 0 ..< 2 do print(same(made(i)[i]), x)
print(same(shipOf(3).rows[0]), same(fleet(5)[0].points), same(fleet(6)[0].rows[0]))
best := lighter(fleet(1)[0], fleet(9)[1])
print(best, lighter(fleet(3)[1], best).points)
own := longer(made(6)[1], [1]).copy()
own.append(1)
print(own, x)
print(first([made(7)][0]), same([made(7)][0][1]))
print(len(longer(if len(own) > 2 then made(1)[1] else made(2)[0], [1])))
apply(same, 8)
apply(xs => longer(xs, made(1)[0]), 9)
)"),
                R"([1, 5]
[8, 8, 8]
[3, 4, 7]
[0, 5] [4, 5, 7]
[1, 2, 7] [4, 5, 7]
[3, 6] [5, 5] [6]
Ship(id = 1, points = [1, 5], rows = [[1]]) [1, 5]
[6, 7, 7, 1] [4, 5, 7]
[7, 5] [7, 8, 7]
3
[8, 9, 7]
[9, 10, 7]
)");
}
