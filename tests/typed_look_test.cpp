#include "test.h"

#include "build_helpers.h"

#include <string>

// A type written beside `mut` (docs/design/plain-names.md): `row: List[i64] = mut grid[0]` is what `row := mut grid[0]`
// is, the element or field itself. Every program runs on a checked heap. Messages:
// tests/messages/check/fail_typed_looks.car.

namespace {

const std::string ships = R"(Ship := struct
    fuel: f64
    crew: List[i64] = []

Point := struct
    x: f64
    y: f64

)";

} // namespace

TEST(aTypedLookChangesItsPlace) {
    CHECK_EQUAL(outputAtEveryLimit("typedLook", ships + R"(grid := [[1, 2], [3, 4]]
row: List[i64] = mut grid[0]
row.append(9)
row[0] = 7
print(grid)
xs := [1, 2]
n: i64 = mut xs[last]
n += 5
copied: i64 = xs[0]
copied += 5
print(xs, copied)
points := [Point(1, 2), Point(3, 4)]
p: Point = mut points[1]
p.x *= 10
x: f64 = mut points[0].x
x = 8
print(points)
ship := Ship(5, [1])
crew: List[i64] = mut ship.crew
crew.append(2)
fleet := [ship.copy()]
first: Ship = mut fleet[0]
first.fuel = 6
first.crew.append(3)
print(ship, fleet)
)"),
                R"([[7, 2, 9], [3, 4]]
[1, 7] 6
[Point(x = 8.0, y = 2.0), Point(x = 30.0, y = 4.0)]
Ship(fuel = 5.0, crew = [1, 2]) [Ship(fuel = 6.0, crew = [1, 2, 3])]
)");
}

// What a call gives back to change, its body or its first line saying so.
TEST(aTypedLookNamesWhatACallGaveBack) {
    CHECK_EQUAL(outputAtEveryLimit("typedLookGiven", ships + R"(row(mut grid: List[List[i64]], i: i64) := grid[i]
written(mut grid: List[List[i64]], i: i64) -> mut List[i64] := grid[i]
pick(mut fleet: List[Ship], i: i64) := fleet[i]
cell(mut u: List[i64], i: i64) := u[i]
change[T](mut xs: List[T], new: T) :=
    one: T = mut xs[0]
    one = new
grid := [[1], [2]]
a: List[i64] = mut row(grid, 0)
a.append(5)
b: List[i64] = mut written(grid, 1)
b.append(6)
fleet := [Ship(1), Ship(2)]
s: Ship = mut pick(fleet, 1)
s.fuel = 9
u := [1, 2]
c: i64 = mut cell(u, 1)
c = 8
change(u, 4)
print(grid, fleet[1].fuel, u)
)"),
                "[[1, 5], [2, 6]] 9.0 [4, 8]\n");
}

// On each side of an `if` on one line, and in each branch of a long one.
TEST(aTypedLookIsPickedByAnIf) {
    CHECK_EQUAL(outputAtEveryLimit("typedLookPicked", R"(cell(mut u: List[i64], i: i64) := u[i]
grid := [[1], [2]]
xs := [1.5, 2.5]
u := [1, 2]
for n in 0 ..< 2 do
    row: List[i64] = if n == 0 then mut grid[0] else mut grid[1]
    row.append(n)
    if n == 0 then
        x: f64 = mut xs[0]
    else
        x: f64 = mut xs[1]
    x *= 2
    c: i64 = if n == 0 then mut cell(u, 0) else mut u[1]
    c += 10
print(grid, xs, u)
)"),
                "[[1, 0], [2, 1]] [3.0, 5.0] [11, 12]\n");
}

// The type written is the first to say what an empty struct holds.
TEST(aTypedLookSettlesAWaitingStruct) {
    CHECK_EQUAL(outputAtEveryLimit("typedLookWaits", R"(Stack[T] := struct
    items: List[T] = []
small: u8 = 200
s := Stack()
items: List[u8] = mut s.items
items.append(small)
items.append(3)
print(s)
)"),
                "Stack(items = [200, 3])\n");
}
