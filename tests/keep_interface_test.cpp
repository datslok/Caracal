#include "test.h"

#include "build_helpers.h"

// `keep` in an interface, `add(mut self, keep xs: List[f64])`: what the method is given is handed over to it
// (docs/design/parameters.md). Every program runs on a checked heap, which finds a list never freed, freed twice, or
// read after it was freed. Messages: tests/messages/check/fail_keep_interfaces.car.

// One that stores it, one that changes it first, and one that only looks: freed once whoever takes it.
TEST(anInterfaceHandsItsInputOver) {
    CHECK_EQUAL(outputAtEveryLimit("keepInterfaceHands", R"(Holder := interface
    add(mut self, keep xs: List[f64])
Shelf := struct
    implements Holder
    rows: List[List[f64]]
    add(mut self, keep xs: List[f64]) := self.rows.append(xs)
Longer := struct
    rows: List[List[f64]]
    add(mut self, keep xs) :=
        xs.append(9.5)
        self.rows.append(xs)
Tally := struct
    implements Holder
    n: i64
    add(mut self, xs: List[f64]) := self.n += xs.len()
fill(mut h: Holder) :=
    row := [1.5, 2.5]
    h.add(row)
    h.add([3.5])

shelf := Shelf([])
fill(shelf)
print(shelf)
longer := Longer([])
fill(longer)
print(longer)
tally := Tally(0)
fill(tally)
print(tally)
)"),
                R"(Shelf(rows = [[1.5, 2.5], [3.5]])
Longer(rows = [[1.5, 2.5, 9.5], [3.5, 9.5]])
Tally(n = 3)
)");
}

// Given back, beside an input only looked at, a struct holding a list, a part of one, and the function's own kept one.
TEST(anInterfaceKeepsOneOfItsInputs) {
    CHECK_EQUAL(outputAtEveryLimit("keepInterfaceOneInput", R"(Ship := struct
    id: i64
    points: List[f64]
Changes := interface
    joined(self, keep xs: List[f64], ys: List[f64]) -> List[f64]
    renamed(self, keep ship: Ship) -> Ship
Appends := struct
    id: i64
    joined(self, keep xs: List[f64], ys: List[f64]) -> List[f64] :=
        for y in ys do xs.append(y)
        return xs
    renamed(self, keep ship: Ship) -> Ship := Ship(self.id, ship.points)
Counts := struct
    id: i64
    joined(self, xs: List[f64], ys: List[f64]) -> List[f64] := [xs[0] + ys[0]]
    renamed(self, ship: Ship) -> Ship := Ship(self.id + ship.points.len(), [0.5])
both(c: Changes, keep xs: List[f64]) -> List[f64] :=
    ys := [7.5]
    zs := c.joined(xs, ys)
    zs.append(ys[0])
    return zs
rename(c: Changes, keep ship: Ship) -> Ship := c.renamed(ship)
onPart(c: Changes) -> Ship :=
    ship := Ship(3, [1.5, 2.5])
    zs := c.joined(ship.points, [4.5])
    ship.points = zs
    return ship

print(both(Appends(8), [1.5]))
print(both(Counts(8), [1.5]))
print(rename(Appends(8), Ship(1, [4.5])))
print(rename(Counts(8), Ship(1, [4.5])))
print(onPart(Appends(8)))
print(onPart(Counts(8)))
)"),
                R"([1.5, 7.5, 7.5]
[9.0, 7.5]
Ship(id = 8, points = [4.5])
Ship(id = 9, points = [0.5])
Ship(id = 3, points = [1.5, 2.5, 4.5])
Ship(id = 3, points = [6.0])
)");
}

// In a loop, in branches, handed on to another function, and in a function calling itself.
TEST(aKeepingInterfaceInLoopsAndBranches) {
    CHECK_EQUAL(outputAtEveryLimit("keepInterfaceLoops", R"(Holder := interface
    add(mut self, keep xs: List[i64])
Shelf := struct
    rows: List[List[i64]]
    add(mut self, keep xs: List[i64]) := self.rows.append(xs)
Tally := struct
    n: i64
    add(mut self, xs: List[i64]) := self.n += xs.len()
fill(mut h: Holder, n: i64) :=
    for i in 0 ..< n do
        row := [i]
        if i == 1 then
            print(row)
        else
            h.add(row)
relay(mut h: Holder, keep xs: List[i64]) := h.add(xs)
again(mut h: Holder, keep xs: List[i64], n: i64) -> i64 :=
    if n == 0 then
        relay(h, xs)
        return 0
    h.add([n])
    return again(h, xs, n - 1)

shelf := Shelf([])
fill(shelf, 3)
print(again(shelf, [7, 8], 2))
print(shelf)
tally := Tally(0)
fill(tally, 3)
print(again(tally, [7, 8], 2))
print(tally)
)"),
                R"([1]
0
Shelf(rows = [[0], [2], [2], [1], [7, 8]])
[1]
0
Tally(n = 6)
)");
}

// `keep` on a `ThisType`: a struct holding a list is handed over, a small one copied. In a `[T: Joins]` too.
TEST(aKeptThisTypeInAnInterface) {
    CHECK_EQUAL(outputAtEveryLimit("keepInterfaceThisType", R"(Joins := interface
    joined(self, keep other: ThisType) -> ThisType
Row := struct
    implements Joins
    items: List[i64]
    joined(self, keep other: Row) -> Row :=
        other.items.append(self.items.len())
        return other
Count := struct
    implements Joins
    n: i64
    joined(self, other: Count) -> Count := Count(self.n + other.n)
join[T: Joins](a: T, keep b: T) -> T := a.joined(b)
print(join(Row([1, 2]), Row([5])))
print(join(Count(1), Count(2)))
)"),
                R"(Row(items = [5, 2])
Count(n = 3)
)");
}
