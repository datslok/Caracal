#include "test.h"

#include "build_helpers.h"

#include <string>

// Structs holding lists (docs/design/memory.md): moved, copied only by `.copy()`, freed after their last use, and a
// list taken out of a field. Every program runs on a checked heap, which finds a list never freed, freed twice, or
// written after it was freed, and with every struct passed by address, only the large ones, or none. Messages:
// tests/messages/check/fail_lists_in_structs.car and fail_taken_fields.car.

namespace {

// 32 bytes, passed as numbers; with two lists it is large.
const std::string mesh = R"(Mesh := struct
    id: i64
    points: List[f64] = []

Two := struct
    low: List[f64]
    high: List[i64]
    name: i64 = 7

)";

} // namespace

TEST(aStructHoldsAList) {
    CHECK_EQUAL(outputAtEveryLimit("structList", mesh + R"(ship := Mesh(1, [0.5, 2])
ship.points.append(3.5)
ship.points[0] = 9
ship.points[1] += 1
ship.id = 4
print(ship)
print(ship.points, len(ship.points), ship.points[last], ship.id)
ship.points.reserve(100)
ship.points.shrinkToFit()
total := 0.0
for point in ship.points:
    total += point
print(total)
for point in mut ship.points:
    point *= 2
print(ship.points)
ship.points = [1, 2]
print(ship)
ship.points.clear()
print(ship)
two := Two(high = [1, 2], low = [0.5])
two.high.append(3)
two.low.append(two.high[0] -> f64)
print(two)
print(Mesh(5, [1.5]), len(Mesh(6, [1, 2]).points))
never := Mesh(7, [1.5])
)"),
                R"(Mesh(id = 4, points = [9.0, 3.0, 3.5])
[9.0, 3.0, 3.5] 3 3.5 4
15.5
[18.0, 6.0, 7.0]
Mesh(id = 4, points = [1.0, 2.0])
Mesh(id = 4, points = [])
Two(low = [0.5, 1.0], high = [1, 2, 3], name = 7)
Mesh(id = 5, points = [1.5]) 2
)");
}

// A default is worked out at each build, so no two structs share a list, as Python's would.
TEST(aDefaultListIsEachStructsOwn) {
    CHECK_EQUAL(outputAtEveryLimit("structListDefault", mesh + R"(Pile := struct
    sizes: List[i64] = [1, 2]
    again: List[i64] = sizes.copy()
    count: i64 = len(sizes)

a := Mesh(1)
b := Mesh(2)
a.points.append(1.5)
print(a, b)
p := Pile()
q := Pile([5])
p.sizes.append(3)
print(p, q)
)"),
                R"(Mesh(id = 1, points = [1.5]) Mesh(id = 2, points = [])
Pile(sizes = [1, 2, 3], again = [1, 2], count = 2) Pile(sizes = [5], again = [5], count = 1)
)");
}

// A list variable given to a field is moved in, a waiting one taking the field's type.
TEST(aListIsMovedIntoAStruct) {
    CHECK_EQUAL(outputAtEveryLimit("structListMovedIn", mesh + R"(points := [1.5, 2.5]
ship := Mesh(1, points)
ship.points.append(3.5)
print(ship)
waits := []
waits.append(2)
other := Mesh(points = waits, id = 3)
print(other)
more := [4.5]
other.points = more
more = [7.5]
print(other, more)
)"),
                R"(Mesh(id = 1, points = [1.5, 2.5, 3.5])
Mesh(id = 3, points = [2.0])
Mesh(id = 3, points = [4.5]) [7.5]
)");
}

TEST(aStructWithAListIsMovedWhole) {
    CHECK_EQUAL(outputAtEveryLimit("structListMove", mesh + R"(a := Mesh(1, [1.5])
b := a
b.points.append(2.5)
print(b)
c := Mesh(2, [9])
c = b
print(c)
b = Mesh(3)
b.points.append(4)
b, c = c, b
print(b, c)
f(n: i64) :=
    ship := Mesh(n, [n -> f64])
    if n > 1:
        kept := ship
        print(kept)
        if n > 2:
            return
    print(n)
for n in 1 .. 3:
    f(n)
before := Two([1.5], [1])
for n in 1 .. 3:
    after := Two([n -> f64], before.high.copy())
    after.high.append(n)
    before = after
print(before)
)"),
                R"(Mesh(id = 1, points = [1.5, 2.5])
Mesh(id = 1, points = [1.5, 2.5])
Mesh(id = 1, points = [1.5, 2.5]) Mesh(id = 3, points = [4.0])
1
Mesh(id = 2, points = [2.0])
2
Mesh(id = 3, points = [3.0])
Two(low = [3.0], high = [1, 1, 2, 3], name = 7)
)");
}

TEST(aCopiedStructHasListsOfItsOwn) {
    CHECK_EQUAL(outputAtEveryLimit("structListCopy", mesh + R"(Grid := struct
    rows: List[List[i64]]
    mesh: Mesh

a := Mesh(1, [1.5])
b := a.copy()
b.points.append(2.5)
b.id = 2
print(a, b)
grid := Grid([[1], [2, 3]], a)
same := grid.copy()
same.rows[1].append(4)
same.mesh.points[0] = 8
print(grid)
print(same)
alone := grid.mesh.copy()
alone.points.clear()
print(alone, grid.mesh, Mesh(5, [5]).copy())
)"),
                R"(Mesh(id = 1, points = [1.5]) Mesh(id = 2, points = [1.5, 2.5])
Grid(rows = [[1], [2, 3]], mesh = Mesh(id = 1, points = [1.5]))
Grid(rows = [[1], [2, 3, 4]], mesh = Mesh(id = 1, points = [8.0]))
Mesh(id = 1, points = []) Mesh(id = 1, points = [1.5]) Mesh(id = 5, points = [5.0])
)");
}

// The other fields still work, and the struct is whole again once the field has a new list.
TEST(aListIsTakenOutOfAField) {
    CHECK_EQUAL(outputAtEveryLimit("structListTaken", mesh + R"(Holder := struct
    mesh: Mesh
    tag: i64

ship := Mesh(1, [1.5])
shapes := [[0.5]]
shapes.append(ship.points)
print(shapes, ship.id)
ship.points = [2.5]
print(ship)
two := Two([1], [2])
both := Two(two.low, two.high)
print(both, two.name)
holder := Holder(Mesh(3, [3]), 4)
inner := Mesh(0)
inner = holder.mesh
print(inner, holder.tag)
holder.mesh = Mesh(5)
print(holder)
g(n: i64) :=
    ship := Mesh(n, [n -> f64])
    kept := [[0.5]]
    if n > 1:
        kept.append(ship.points)
    else:
        ship.points.append(7)
        print(ship)
    print(kept, ship.id)
g(1)
g(2)
for n in 1 .. 2:
    both.low = [n -> f64]
    shapes.append(both.low)
print(shapes)
)"),
                R"([[0.5], [1.5]] 1
Mesh(id = 1, points = [2.5])
Two(low = [1.0], high = [2], name = 7) 7
Mesh(id = 3, points = [3.0]) 4
Holder(mesh = Mesh(id = 5, points = []), tag = 4)
Mesh(id = 1, points = [1.0, 7.0])
[[0.5]] 1
[[0.5], [2.0]] 2
[[0.5], [1.5], [1.0], [2.0]]
)");
}

// Naming a field is a look at it, as naming an element is; `mut` lets it change.
TEST(aFieldsListIsLookedAt) {
    CHECK_EQUAL(outputAtEveryLimit("structListLook", mesh + R"(Holder := struct
    mesh: Mesh
    tag: i64

ship := Mesh(1, [1.5, 2.5])
points := ship.points
ship.points[0] = 4
print(points, points[last])
for point in points:
    print(point)
changing := mut ship.points
changing.append(5)
changing[1] = 0
print(ship)
changing = [6]
print(ship)
holder := Holder(ship, 2)
inside := holder.mesh
print(inside.points, inside.id)
mesh := mut holder.mesh
mesh.points.append(7)
mesh.id = 9
print(holder)
)"),
                R"([4.0, 2.5] 2.5
4.0
2.5
Mesh(id = 1, points = [4.0, 0.0, 5.0])
Mesh(id = 1, points = [6.0])
[6.0] 1
Holder(mesh = Mesh(id = 9, points = [6.0, 7.0]), tag = 2)
)");
}

// A list inside is cut to its ends as a grid's row is; the struct stays on one line.
TEST(aLongListInAStructPrintsItsEnds) {
    std::string whole = "Mesh(id = 1, points = [0.0";
    for (int point = 1; point < 60; ++point) {
        whole += ", " + std::to_string(point) + ".0";
    }
    CHECK_EQUAL(outputAtEveryLimit("structListLong", mesh + R"(ship := Mesh(1)
for n in 0 ..< 60:
    ship.points.append(n)
print(ship)
print(ship, all = true)
print(ship, 5, decimals = 2)
)"),
                "Mesh(id = 1, points = [0.0, 1.0, 2.0, ..., 57.0, 58.0, 59.0] (60 elements))\n" + whole + "])\n" +
                    "Mesh(id = 1, points = [0.00, 1.00, 2.00, ..., 57.00, 58.00, 59.00] (60 elements)) 5\n");
}
