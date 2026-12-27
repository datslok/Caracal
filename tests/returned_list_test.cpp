#include "test.h"

#include "build_helpers.h"

// New lists given back by functions (docs/design/returned-lists.md): handed to the caller, never copied. Every program
// runs on a checked heap, which finds a list never freed, freed twice, or read after it was freed. Messages:
// tests/messages/check/fail_returned_lists.car.

// Named and changed, its type written or not, and with no name, freed after its line.
TEST(aFunctionGivesBackANewList) {
    CHECK_EQUAL(outputAtEveryLimit("returnedList", R"(makeRow(n) :=
    row := []
    for i in 0 ..< n do row.append(0.5 * i)
    return row
squares(n: i64) -> List[i64] :=
    other := [7, 7]
    found := [other[0]]
    for i in 1 .. n do found.append(i * i)
    return found
total(xs: List[f64]) :=
    sum := 0.0
    for x in xs do sum += x
    return sum

heights := makeRow(4)
heights.append(9.0)
print(heights)
print(squares(3), squares(5).len(), squares(2)[last], total(makeRow(5)))
for x in squares(2) do print(x)
makeRow(3)
twice := squares(1).copy()
twice.append(0)
print(twice)
)"),
                R"([0.0, 0.5, 1.0, 1.5, 9.0]
[7, 1, 4, 9] 6 4 5.0
7
1
4
[7, 1, 0]
)");
}

// Put straight into a variable, another list, a struct or a place, in a loop and in branches.
TEST(aReturnedListIsKeptAnywhere) {
    CHECK_EQUAL(outputAtEveryLimit("returnedListKept", R"(Ship := struct
    id: i64
    points: List[i64]

upTo(n: i64) :=
    xs: List[i64] = []
    for i in 1 .. n do xs.append(i)
    return xs

xs := upTo(2)
for n in 1 .. 3 do
    xs = upTo(n)
    xs.append(0)
print(xs)
grid := [upTo(1), upTo(2)]
grid.append(upTo(3))
grid[0] = upTo(4)
print(grid)
ship := Ship(1, upTo(2))
ship.points = upTo(3)
print(ship)
row := if xs.len() > 9 then upTo(1) else upTo(2)
a, b := upTo(1), upTo(2)
a, b = b, a
print(row, a, b, if xs.len() > 2 then upTo(3) else xs)
)"),
                R"([1, 2, 3, 0]
[[1, 2, 3, 4], [1, 2], [1, 2, 3]]
Ship(id = 1, points = [1, 2, 3])
[1, 2] [1, 2] [1] [1, 2, 3]
)");
}

// Left early, from a loop over the very list and from branches, whatever else the function made is freed.
TEST(aFunctionGivesBackAListFromAnywhere) {
    CHECK_EQUAL(outputAtEveryLimit("returnedListEarly", R"(Ship := struct
    id: i64
    points: List[i64]

pick(n: i64) -> List[i64] :=
    xs := [1, 2, 3]
    ys := [10, 20]
    for x in xs do
        if x == n then return xs
        for y in ys do
            if y == n then return ys
            if y == n + 1 then return [x, y]
    if n == 50 then
        zs := xs
        zs.append(50)
        return zs
    ship := Ship(1, [4, 5])
    if n == 60 then return ship.points
    if n == 70 then return if xs.len() > 2 then ys else xs
    if n == 80 then return ([6, 7], 8)[0]
    return xs.copy()

for n in [2, 20, 19, 50, 60, 70, 80, 90] do print(pick(n))
)"),
                R"([1, 2, 3]
[10, 20]
[1, 20]
[1, 2, 3, 50]
[4, 5]
[10, 20]
[6, 7]
[1, 2, 3]
)");
}

// `[]` and written whole numbers take the type another `return` gives, before it or after.
TEST(aReturnedListTakesItsTypeFromTheOtherReturns) {
    CHECK_EQUAL(outputAtEveryLimit("returnedListWaits", R"(Stack[T] := struct
    items: List[T] = []

halves(n) :=
    if n == 0 then return []
    if n == 1 then return [1]
    if n == 2 then
        row := []
        return row
    if n == 3 then
        row := [3, 3]
        return row
    if n == 4 then return [0.5 * n]
    if n == 5 then return []
    return [5, 6]
whole(n) :=
    if n == 0 then return []
    return [n, 2]
written(n: i64) -> List[f32] :=
    if n == 0 then return []
    row := [1, 2]
    return row
counts() := [0, 0]
grid(n) :=
    if n == 0 then return []
    if n == 1 then return [[]]
    return [[1], [0.5]]
nested(n) :=
    if n == 0 then return []
    return [[1]]
fromStack(n) :=
    s := Stack()
    if n == 0 then return s.items
    s.items.append(1.5)
    return s.items
later(n) :=
    row := []
    if n == 0 then return row
    row.append(0.5)
    return row

for n in 0 .. 6 do print(halves(n))
print(whole(0), whole(1), written(0), written(1), counts())
print(grid(0), grid(1), grid(2), later(0), later(1))
print(nested(0), nested(1), fromStack(0), fromStack(1))
xs := halves(0)
xs.append(1)
print(xs)
)"),
                R"([]
[1.0]
[]
[3.0, 3.0]
[2.0]
[]
[5.0, 6.0]
[] [1, 2] [] [1.0, 2.0] [0, 0]
[] [[]] [[1.0], [0.5]] [] [0.5]
[] [[1]] [] [1.5]
[1.0]
)");
}

// Where a type is written: an interface's method, a function given as a value, defaults; and a list of structs.
TEST(aReturnedListGoesWhereItsTypeIsWritten) {
    CHECK_EQUAL(outputAtEveryLimit("returnedListTypes", R"(HasRow := interface
    row(self) -> List[i64]
Ship := struct
    id: i64
    points: List[i64] = []
    row(self) -> List[i64] := [self.id, self.id]
made(n: i64) -> List[i64] := [n]
Box := struct
    xs: List[i64] = made(4)
show(x: HasRow) := print(x.row(), x.row()[0])
twice(rule: i64 -> List[i64], n: i64) := rule(n).len() + rule(n)[0]
size(xs: List[i64] = made(3)) := xs.len()
fleet(n: i64) -> List[Ship] :=
    ships := []
    for i in 1 .. n do ships.append(Ship(i, [i]))
    return ships

show(Ship(3))
print(twice(made, 2), twice(n => [n, 1], 5), size(), Box(), Box([1]))
ships := fleet(2)
ships[0].points.append(7)
print(ships, fleet(3).len())
)"),
                R"([3, 3] 3
3 7 1 Box(xs = [4]) Box(xs = [1])
[Ship(id = 1, points = [1, 7]), Ship(id = 2, points = [2])] 3
)");
}

// Calling itself, as a method, as an operator, with a blank, and from a function given as a value.
TEST(methodsOperatorsAndBlanksGiveBackLists) {
    CHECK_EQUAL(outputAtEveryLimit("returnedListKinds", R"(Ship := struct
    id: i64
    points: List[i64]

    doubled(self) :=
        found := []
        for p in self.points do found.append(2 * p)
        return found
    taken(mut self) -> List[i64] :=
        old := [0]
        old, self.points = self.points, old
        return old

Vec := struct
    x: i64

(a: Vec) + (b: Vec) := [a.x, b.x]

down(n: i64) -> List[i64] :=
    if n == 0 then return []
    rest := down(n - 1)
    rest.append(n)
    return rest
again(n: i64) :=
    if n == 0 then return [0]
    rest := again(n - 1)
    rest.append(n)
    return rest
repeated[T](x: T, n: i64) -> List[T] :=
    xs := []
    for i in 1 .. n do xs.append(x)
    return xs
apply(f, x) := f(x)

ship := Ship(1, [3, 4])
print(ship.doubled(), Vec(1) + Vec(2), down(3), again(2))
print(repeated(0.5, 2), repeated(true, 1), repeated(Vec(1), 2))
print(ship.taken(), ship)
print(apply(down, 2), apply(n => [n, n], 4))
)"),
                R"([6, 8] [1, 2] [1, 2, 3] [0, 1, 2]
[0.5, 0.5] [true] [Vec(x = 1), Vec(x = 1)]
[3, 4] Ship(id = 1, points = [0])
[1, 2] [4, 4]
)");
}
