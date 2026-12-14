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
longest(a: List[f64], b: List[f64]) -> look List[f64] := if len(a) > len(b) then a else b
orZero(xs: List[f64]) -> look List[f64] := if len(xs) > 0 then xs else [0.0]
orEmpty(xs: List[f64], n: i64) -> look List[f64] :=
    if n == 0: return []
    if n == 1: return [1, 2]
    return xs
new(xs: List[f64]) -> look List[f64] :=
    mine := xs.copy()
    mine.append(9.0)
    return mine
track(ship: Ship) -> look List[i64] := ship.points
pick(fleet: List[Ship], i: i64) -> look Ship := fleet[i]
grown(xs: mut List[f64]) -> look List[f64] :=
    xs.append(7.0)
    return xs

monday := [1.5]
tuesday := [2.5, 3.5]
best := longest(monday, tuesday)
tuesday[0] = 9.0
print(best, len(best), longest([1.0], [2.0, 3.0]))
print(orZero(monday), orZero([]), orEmpty(monday, 0), orEmpty(monday, 1), orEmpty(monday, 2))
print(new(monday), monday)
mine := longest(monday, tuesday).copy()
mine.append(1.0)
print(mine, grown(monday))
a := Ship(1, [1], [2, 3])
fleet := [a.copy(), Ship(5, [5], [])]
points := track(a)
a.fuel = 2
a.points[0] = 6
print(points, a.path(), a * fleet[1], track(Ship(0, [8], [])))
s := pick(fleet, 1)
fleet[1].points.append(4)
print(s, track(pick(fleet, 1)))
for x in track(pick(fleet, 1)): print(x)
for i in 0 .. 1:
    each := pick(fleet, i)
    if i == 0: continue
    print(each.points)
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
    if n == 0: return a
    rest := late(b, a, n - 1)
    print(rest)
    return b
isEven(a: List[i64], b: List[i64], n: i64) -> look List[i64] :=
    if n == 0: return a
    return isOdd(a, b, n - 1)
isOdd(a: List[i64], b: List[i64], n: i64) -> look List[i64] :=
    if n == 0: return b
    return isEven(a, b, n - 1)
early(xs: List[i64], n: i64) -> look List[i64] :=
    if n == 0: return [0]
    if n > 1:
        mine := [n, n]
        return early(mine, n - 1)
    return xs
Ship := struct
    points: List[i64]
earlyShip(ship: Ship, n: i64) -> look Ship :=
    if n == 0: return Ship([0])
    if n > 1:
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
orElse(xs: List[i64], other: List[i64] = [0, 5]) -> look List[i64] := if len(xs) > 0 then xs else other
addAll(xs: mut List[i64], ys: List[i64]) :=
    for y in ys: xs.append(y)
Stack[T] := struct
    items: List[T] = []
inside[T](s: Stack[T]) -> look List[T] := s.items
longer(p: (List[i64], i64), q: (List[i64], i64)) -> look (List[i64], i64) := if len(p[0]) > len(q[0]) then p else q
kept(xs: List[i64]) -> List[i64] := orElse(xs).copy()

numbers := [3, 4]
grid := [[1], [2, 2]]
n := head(numbers)
n += 1
row := head(grid)
grid[0][0] = 8
print(n, row, same(2.5), same(numbers), head(head([[7]])))
print(pick(numbers, [1], true), pick(numbers, [1], false), orElse([]), orElse(numbers), orElse([], [6]))
other := [1]
addAll(other, orElse(numbers))
print(other)
for i in 0 .. 2:
    if i == 0:
        seen := orElse(numbers)
    elif i == 1:
        seen := [i]
    else:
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
    top(self, other: List[T]) -> look List[T] := if len(self.items) > 1 then self.items else other
Ship := struct
    points: List[i64]
    trail: List[i64]
named(p: (List[i64], i64)) -> look (xs: List[i64], n: i64) := p
unnamed(p: (xs: List[i64], n: i64)) -> look (List[i64], i64) := p
apply(f, x) := len(f(x))
typed(f: List[i64] -> i64, x: List[i64]) -> i64 := f(x)
track(s: Ship) -> look List[i64] := s.points
count(xs: List[i64]) -> i64 := len(xs)
changes(s: mut Ship) -> look List[i64] :=
    s.points.append(5)
    s.trail = []
    return s.points
find(rows: List[List[i64]], n: i64) -> look List[i64] :=
    for row in rows:
        if len(row) == n: return row
    return []

w := Stack()
print(len(w.all()))
w.items.append(2)
print(w.all(), w.top([7, 7]))
pair := ([1], 2)
part := named(pair)
pair[1] = 5
pair[0].append(3)
print(part.xs, part.n, unnamed(named(pair).copy())[0])
s := Ship([1], [2])
print(apply(track, s), typed(count, track(s)), apply(x => track(x), s))
print(changes(s))
c := changes(s)
print(c, count(c), s)
rows := [[1, 2], [3]]
for n in 1 .. 3:
    r := find(rows, n)
    if n == 2: continue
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
