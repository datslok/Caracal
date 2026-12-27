#include "test.h"

#include "build_helpers.h"

// `-> look List[f64]`, a function saying in its first line that what it gives back is only to look at
// (docs/design/returned-lists.md). Every program runs on a checked heap, which finds a list never freed, freed twice,
// or read after it was freed. Messages: tests/messages/check/fail_written_looks.car.

// What it was given, a part of it, or a new list, by each kind of function; read as any look is.
TEST(aFunctionSaysItGivesALook) {
    CHECK_EQUAL(outputAtEveryLimit("writtenLook", R"(Ship := struct
    fuel: i64
    points: List[i64]
    trail: List[i64]

    path(self) -> look List[i64] := self.points
(a: Ship) * (b: Ship) -> look Ship := if a.fuel > b.fuel then a else b
longest(a: List[f64], b: List[f64]) -> look List[f64] := if a.len() > b.len() then a else b
orZero(xs: List[f64]) -> look List[f64] := if xs.len() > 0 then xs else [0.0]
orEmpty(xs: List[f64], n: i64) -> look List[f64] :=
    if n == 0 then return []
    if n == 1 then return [1, 2]
    return xs
new(xs: List[f64]) -> look List[f64] :=
    mine := xs.copy()
    mine.append(9.0)
    return mine
track(ship: Ship) -> look List[i64] := ship.points
pick(fleet: List[Ship], i: i64) -> look Ship := fleet[i]
grown(mut xs: List[f64]) -> look List[f64] :=
    xs.append(7.0)
    return xs

monday := [1.5]
tuesday := [2.5, 3.5]
tuesday[0] = 9.0
best := longest(monday, tuesday)
print(best, best.len(), longest([1.0], [2.0, 3.0]))
print(orZero(monday), orZero([]), orEmpty(monday, 0), orEmpty(monday, 1), orEmpty(monday, 2))
print(new(monday), monday)
mine := longest(monday, tuesday).copy()
mine.append(1.0)
print(mine, grown(monday))
a := Ship(1, [1], [2, 3])
fleet := [a.copy(), Ship(5, [5], [])]
a.fuel = 2
a.points[0] = 6
points := track(a)
print(points, a.path(), a * fleet[1], track(Ship(0, [8], [])))
fleet[1].points.append(4)
s := pick(fleet, 1)
print(s, track(pick(fleet, 1)))
for x in track(pick(fleet, 1)) do print(x)
for i in 0 .. 1 do
    item := pick(fleet, i)
    if i == 0 then continue
    print(item.points)
)"),
                R"([9.0, 3.5] 2 [2.0, 3.0]
[1.5] [0.0] [] [1.0, 2.0] [1.5]
[1.5, 9.0] [1.5]
[9.0, 3.5, 1.0] [1.5, 7.0]
[6] [6] Ship(fuel = 5, points = [5], trail = []) [8]
Ship(fuel = 5, points = [5, 4], trail = []) [5, 4]
5
4
[5, 4]
)");
}

// The first line is known from the start, so a function calling itself, or one further down, says all it may give.
TEST(aWrittenLookIsKnownBeforeTheBody) {
    CHECK_EQUAL(outputAtEveryLimit("writtenLookEarly", R"(late(a: List[i64], b: List[i64], n: i64) -> look List[i64] :=
    if n == 0 then return a
    rest := late(b, a, n - 1)
    print(rest)
    return b
isEven(a: List[i64], b: List[i64], n: i64) -> look List[i64] :=
    if n == 0 then return a
    return isOdd(a, b, n - 1)
isOdd(a: List[i64], b: List[i64], n: i64) -> look List[i64] :=
    if n == 0 then return b
    return isEven(a, b, n - 1)
early(xs: List[i64], n: i64) -> look List[i64] :=
    if n == 0 then return [0]
    if n > 1 then
        mine := [n, n]
        return early(mine, n - 1)
    return xs
Ship := struct
    points: List[i64]
earlyShip(ship: Ship, n: i64) -> look Ship :=
    if n == 0 then return Ship([0])
    if n > 1 then
        mine := Ship([n, n])
        return earlyShip(mine, n - 1)
    return ship
print(late([1], [2, 2], 2))
print(isEven([1], [2], 3), isEven([1], [2], 2))
print(early([1], 0), early([1], 1), early([1], 3))
print(earlyShip(Ship([1]), 0), earlyShip(Ship([1]), 1), earlyShip(Ship([1]), 3))
)"),
                R"([1]
[1]
[2, 2]
[2] [1]
[0] [1] [2, 2]
Ship(points = [0]) Ship(points = [1]) Ship(points = [2, 2])
)");
}

// With a blank, where a small `T` is copied; with types left out; with defaults left out; beside looks of other kinds.
TEST(aWrittenLookMeetsTheOldRules) {
    CHECK_EQUAL(outputAtEveryLimit("writtenLookMeets", R"(head[T](xs: List[T]) -> look T := xs[0]
same[T](x: T) -> look T := x
pick(a, b, first: bool) -> look List[i64] := if first then a else b
orElse(xs: List[i64], other: List[i64] = [0, 5]) -> look List[i64] := if xs.len() > 0 then xs else other
addAll(mut xs: List[i64], ys: List[i64]) :=
    for y in ys do xs.append(y)
Stack[T] := struct
    items: List[T] = []
inside[T](s: Stack[T]) -> look List[T] := s.items
longer(p: (List[i64], i64), q: (List[i64], i64)) -> look (List[i64], i64) := if p[0].len() > q[0].len() then p else q
kept(xs: List[i64]) -> List[i64] := orElse(xs).copy()

numbers := [3, 4]
grid := [[1], [2, 2]]
n := head(numbers)
n += 1
grid[0][0] = 8
row := head(grid)
print(n, row, same(2.5), same(numbers), head(head([[7]])))
print(pick(numbers, [1], true), pick(numbers, [1], false), orElse([]), orElse(numbers), orElse([], [6]))
other := [1]
addAll(other, orElse(numbers))
print(other)
for i in 0 .. 2 do
    if i == 0 then
        seen := orElse(numbers)
    elif i == 1 then
        seen := [i]
    else
        seen := grid[1]
    print(seen)
chosen := if n > 3 then orElse([], other) else grid[0]
print(chosen)
s := Stack()
s.items.append(1.5)
print(inside(s), inside(Stack([1])))
pair := ([1, 2], 3)
print(longer(pair, ([4], 5)), longer(([1], 0), pair)[1])
mine := kept(numbers)
mine.append(1)
print(mine, numbers)
orElse(numbers)
)"),
                R"(4 [8] 2.5 [3, 4] 7
[3, 4] [1] [0, 5] [3, 4] [6]
[1, 3, 4]
[3, 4]
[1]
[2, 2]
[1, 3, 4]
[1.5] [1]
([1, 2], 3) 3
[3, 4, 1] [3, 4]
)");
}

// A struct still waiting for its type, parts' names that differ, functions given to functions, and a search.
TEST(aWrittenLookMeetsWaitingStructsNamesAndFunctionsGiven) {
    CHECK_EQUAL(outputAtEveryLimit("writtenLookMore", R"(Stack[T] := struct
    items: List[T] = []

    all(self) -> look List[T] := self.items
    top(self, other: List[T]) -> look List[T] := if self.items.len() > 1 then self.items else other
Ship := struct
    points: List[i64]
    trail: List[i64]
named(p: (List[i64], i64)) -> look (xs: List[i64], n: i64) := p
unnamed(p: (xs: List[i64], n: i64)) -> look (List[i64], i64) := p
apply(f, x) := f(x).len()
typed(f: List[i64] -> i64, x: List[i64]) -> i64 := f(x)
track(s: Ship) -> look List[i64] := s.points
count(xs: List[i64]) -> i64 := xs.len()
changes(mut s: Ship) -> look List[i64] :=
    s.points.append(5)
    s.trail = []
    return s.points
find(rows: List[List[i64]], n: i64) -> look List[i64] :=
    for row in rows do
        if row.len() == n then return row
    return []

w := Stack()
print(w.all().len())
w.items.append(2)
print(w.all(), w.top([7, 7]))
pair := ([1], 2)
pair[1] = 5
pair[0].append(3)
part := named(pair)
print(part.xs, part.n, unnamed(named(pair).copy())[0])
s := Ship([1], [2])
print(apply(track, s), typed(count, track(s)), apply(x => track(x), s))
print(changes(s))
c := changes(s)
print(c, count(c), s)
rows := [[1, 2], [3]]
for n in 1 .. 3 do
    r := find(rows, n)
    if n == 2 then continue
    print(r)
)"),
                R"(0
[2] [7, 7]
[1, 3] 5 [1, 3]
1 1 1
[1, 5]
[1, 5, 5] 3 Ship(points = [1, 5, 5], trail = [])
[3]
[]
)");
}

// Asked for by an interface: methods and operators giving a look, saying so or not, or a new list; a small `ThisType`
// copied; handed on from function to function, called on something new, and by a function calling itself.
TEST(anInterfaceAsksForALook) {
    CHECK_EQUAL(outputAtEveryLimit("interfaceLook", R"(HasTrack := interface
    track(self) -> look List[i64]
Ship := struct
    implements HasTrack
    points: List[i64]
    trail: List[i64]
    track(self) := self.trail
Dock := struct
    implements HasTrack
    n: i64
    track(self) -> List[i64] := [self.n, self.n]
Said := struct
    implements HasTrack
    points: List[i64]
    track(self) -> look List[i64] := if self.points.len() > 1 then self.points else [0]
Best := interface
    (a: ThisType) * (b: ThisType) -> look ThisType
    same(self) -> look ThisType
Mass := struct
    kg: i64
    same(self) := self
(a: Mass) * (b: Mass) := if a.kg > b.kg then a else b
Load := struct
    items: List[i64]
    same(self) := self
(a: Load) * (b: Load) := if a.items.len() > b.items.len() then a else b
Picks := interface
    pick(self, other: ThisType, xs: List[i64], n: i64) -> look List[i64]
Picker := struct
    own: List[i64]
    pick(self, other: Picker, xs: List[i64], n: i64) :=
        if n == 0 then return self.own
        if n == 1 then return other.own
        return xs

show(t: HasTrack) :=
    p := t.track()
    print(p, t.track().len())
    mine := t.track().copy()
    mine.append(9)
    for x in t.track() do mine.append(x)
    print(mine)
given(t: HasTrack) := t.track()
written(t: HasTrack) -> look List[i64] := given(t)
longest[T: HasTrack](ts: List[T]) -> look List[i64] :=
    best := ts[0].track()
    for t in ts do
        if t.track().len() > best.len() then return t.track()
    return best
second[T: HasTrack](ts: List[T]) :=
    t := ts[1]
    return t.track()
better[T: Best](a: T, b: T) := a * b
twice[T: Best](a: T, b: T) := print((a * b).same(), (a.same() * b).same())
late(t: HasTrack, n: i64) -> look List[i64] := if n == 0 then t.track() else late(t, n - 1)
picks[T: Picks](a: T, b: T, n: i64) :=
    xs := [7]
    print(a.pick(b, xs, n), a.pick(b, [8, n], n))

ship := Ship([1], [2, 3])
show(ship)
show(Dock(4))
show(Said([5]))
show(Said([5, 6]))
ship.trail[0] = 8
t := written(ship)
print(t, given(Ship([1], [6])), given(Dock(2)), late(ship, 3), late(Said([1]), 2))
print(longest([Ship([], [1]), Ship([], [1, 2])]), longest([Dock(3)]), second([Ship([], [1]), Ship([], [4])]))
print(better(Mass(2), Mass(3)), better(Load([1]), Load([])))
twice(Mass(2), Mass(3))
twice(Load([1]), Load([2, 3]))
for n in 0 .. 2 do picks(Picker([1]), Picker([2]), n)
)"),
                R"([2, 3] 2
[2, 3, 9, 2, 3]
[4, 4] 2
[4, 4, 9, 4, 4]
[0] 1
[0, 9, 0]
[5, 6] 2
[5, 6, 9, 5, 6]
[8, 3] [6] [2, 2] [8, 3] [0]
[1, 2] [3, 3] [4]
Mass(kg = 3) Load(items = [1])
Mass(kg = 3) Mass(kg = 3)
Load(items = [2, 3]) Load(items = [2, 3])
[1] [1]
[2] [2]
[7] [8, 2]
)");
}

// Into a new one of the function's own: what lies there is handed to the caller, found by a call of itself too.
TEST(anInterfacesLookIntoANewOneIsHandedOver) {
    CHECK_EQUAL(outputAtEveryLimit("interfaceLookNew", R"(Twins := interface
    track(self) -> look List[i64]
    twin(self) -> ThisType
Dock := struct
    n: i64
    track(self) := [self.n]
    twin(self) := Dock(self.n + 1)
Ship := struct
    fuel: i64
    points: List[i64]
    track(self) := self.points
    twin(self) := Ship(0, [self.points.len(), 2])
HasPoints := interface
    points: List[i64]
ofNew(t: Twins) :=
    u := t.twin()
    return u.track()
late(t: Twins, n: i64) :=
    if n == 0 then return t.track()
    return late(t.twin(), n - 1)
lookLate(t: Twins, n: i64) -> look List[i64] :=
    if n == 0 then return t.track()
    return lookLate(t.twin(), n - 1)
pointsOf(t: HasPoints) := t.points
pointsOfNew[T: Twins](t: T) :=
    ship := Ship(5, [6])
    return (pointsOf(ship).len(), t.track().copy())

ship := Ship(1, [7])
print(ofNew(Dock(1)), late(Dock(1), 2), lookLate(Dock(1), 0))
print(ofNew(ship), late(ship, 2), lookLate(ship, 1), lookLate(ship, 0))
print(pointsOf(ship), pointsOfNew(ship), pointsOfNew(Dock(3)))
)"),
                R"([2] [3] [1]
[1, 2] [2, 2] [1, 2] [7]
[7] (1, [7]) (1, [3])
)");
}

// Asked for by a function's type: functions giving a look, saying so or not, a new list, unnamed ones, handed on, with
// two inputs and a part; under a type without `look`, a new list is the caller's to change.
TEST(aFunctionTypeAsksForALook) {
    CHECK_EQUAL(outputAtEveryLimit("functionTypeLook", R"(same(xs: List[i64]) -> look List[i64] := xs
firstOf(grid: List[List[i64]]) -> look List[i64] := grid[0]
fresh(xs: List[i64]) -> List[i64] := [xs.len()]
worked(xs: List[i64]) := if xs.len() > 1 then xs else [0]
longer(a: List[i64], b: List[i64]) := if a.len() > b.len() then a else b
apply(f: List[i64] -> look List[i64], a: List[i64]) := f(a)
twice(f: List[i64] -> look List[i64], a: List[i64]) -> look List[i64] := f(f(a))
handOn(f: List[i64] -> look List[i64], a: List[i64]) := apply(f, a)
pick(f: (List[i64], List[i64]) -> look List[i64], a: List[i64], b: List[i64]) :=
    p := f(a, b)
    total := 0
    for x in p do total += x
    print(p, total)
rows(f: List[List[i64]] -> look List[i64], g: List[List[i64]]) := print(f(g), f(g).len())
mine(f: List[i64] -> List[i64], a: List[i64]) :=
    m := f(a)
    m.append(9)
    print(m)

a := [1, 2, 3]
print(apply(same, a), apply(fresh, a), apply(worked, a), apply(worked, [5]))
print(apply(xs => xs, a), apply(xs => [7], a), handOn(same, a), handOn(fresh, [1]))
t := twice(same, a)
u := twice(fresh, a)
print(t, u)
pick(longer, a, [4])
pick((x, y) => y, a, [4])
rows(firstOf, [[1], [2, 3]])
mine(fresh, a)
mine(xs => xs.copy(), a)
a.append(4)
print(a)
)"),
                R"([1, 2, 3] [3] [1, 2, 3] [0]
[1, 2, 3] [7] [1, 2, 3] [1]
[1, 2, 3] [1]
[1, 2, 3] 6
[4] 4
[1] 1
[3, 9]
[1, 2, 3, 9]
[1, 2, 3, 4]
)");
}
