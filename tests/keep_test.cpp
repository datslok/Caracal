#include "test.h"

#include "build_helpers.h"

// `keep` on a parameter: the function stores what it is given, which the caller then no longer has
// (docs/design/parameters.md). Every program runs on a checked heap, which finds a list never freed, freed twice, or
// read after it was freed. Messages: tests/messages/check/fail_keep_stored.car.

// A variable moved in, a new value handed over, a copy given: each stored where it outlives the call.
TEST(aFunctionKeepsWhatItIsGiven) {
    CHECK_EQUAL(outputAtEveryLimit("keepStored", R"(Mesh := struct
    id: i64
    points: List[f64]
World := struct
    meshes: List[Mesh] = []
    rows: List[List[f64]] = []

    add(self: mut, mesh: keep Mesh) := self.meshes.append(mesh)
addMesh(world: mut World, mesh: keep Mesh) :=
    world.meshes.append(mesh)
addRow(world: mut World, row: keep List[f64] = []) := world.rows.append(row)
makeRow(n: i64) -> List[f64] :=
    row: List[f64] = []
    for i in 0 .. n - 1 do row.append(i)
    return row
relay(world: mut World, row: keep List[f64]) := addRow(world, row)

world := World()
ship := Mesh(1, [1.5, 2.5])
addMesh(world, ship)
addMesh(world, Mesh(2, []))
other := Mesh(3, [3.5])
addMesh(world, other.copy())
world.add(other)
addRow(world, makeRow(3))
addRow(world)
row := [7.5]
relay(world, row)
for i in 0 .. 1 do addRow(world, makeRow(i + 1))
for mesh in world.meshes do print(mesh)
print(world.rows)
)"),
                R"(Mesh(id = 1, points = [1.5, 2.5])
Mesh(id = 2, points = [])
Mesh(id = 3, points = [3.5])
Mesh(id = 3, points = [3.5])
[[0.0, 1.0, 2.0], [], [7.5], [0.0], [0.0, 1.0]]
)");
}

// What it keeps is its own, so it may change it with no `mut`, store it on one path only, or only use it: what it
// doesn't store is freed when the function is done with it.
TEST(aKeptParameterIsTheFunctionsOwn) {
    CHECK_EQUAL(outputAtEveryLimit("keepOwn", R"(Ship := struct
    fuel: i64
    points: List[i64]
store(rows: mut List[List[i64]], xs: keep List[i64]) :=
    xs.append(0)
    rows.append(xs)
maybe(rows: mut List[List[i64]], xs: keep List[i64], wanted: bool) :=
    if wanted then rows.append(xs)
counted(xs: keep List[i64]) :=
    mine := xs
    mine.append(9)
    print(mine)
unused(xs: keep List[i64]) := print(0)
refilled(rows: mut List[List[i64]], xs: keep List[i64]) :=
    rows.append(xs)
    xs = [5]
    print(xs)

rows: List[List[i64]] = []
store(rows, [1, 2])
maybe(rows, [3], true)
maybe(rows, [4], false)
a := [6]
maybe(rows, a, false)
counted([8])
unused([1, 2, 3])
refilled(rows, [7])
ship := Ship(1, [2, 3])
store(rows, ship.points)
ship.points = [4]
print(rows, ship)
)"),
                R"([8, 9]
0
[5]
[[1, 2, 0], [3], [7], [2, 3, 0]] Ship(fuel = 1, points = [4])
)");
}

// A blank's type kept: a list is moved in, a number copied as any small value is.
TEST(aBlankIsKept) {
    CHECK_EQUAL(outputAtEveryLimit("keepBlank", R"(Stack[T] := struct
    items: List[T] = []
push[T](s: mut Stack[T], x: keep T) := s.items.append(x)

numbers := Stack()
n := 1.5
push(numbers, n)
push(numbers, 2.5)
print(numbers, n)
rows := Stack()
row := [1, 2]
push(rows, row)
push(rows, [3])
print(rows)
)"),
                R"(Stack(items = [1.5, 2.5]) 1.5
Stack(items = [[1, 2], [3]])
)");
}

// A kept parameter given back is the caller's own, typed or worked out: changed, handed on, given back by a call to
// itself, or a part of it. Beside an input it is a look at that input, the kept one freed when not picked.
TEST(aKeptParameterIsGivenBack) {
    CHECK_EQUAL(outputAtEveryLimit("keepGivenBack", R"(Ship := struct
    fuel: i64
    points: List[i64]
    trail: List[i64]
withZero(xs: keep List[f64]) -> List[f64] :=
    xs.append(0.0)
    return xs
same(xs: keep) := xs
grow(xs: keep List[f64], n: i64) -> List[f64] := if n == 0 then xs else grow(withZero(xs), n - 1)
pointsOf(ship: keep Ship) := ship.points
pick(a: keep List[f64], b: List[f64]) := if len(a) > len(b) then a else b

a := [1.0]
for i in 0 .. 1 do
    a = withZero(a)
b := withZero([3.0])
b.append(4.0)
c := same(b)
c.append(5.0)
print(a, c)
print(grow([7.0], 3))
p := pointsOf(Ship(1, [2, 3], [4]))
p.append(6)
print(p)
y := [2.0, 3.0]
print(pick([1.0, 5.0, 6.0], y), pick([1.0], y))
z := pick(grow([], 2), y)
print(z, y)
)"),
                R"([1.0, 0.0, 0.0] [3.0, 0.0, 4.0, 5.0]
[7.0, 0.0, 0.0, 0.0]
[2, 3, 6]
[1.0, 5.0, 6.0] [2.0, 3.0]
[2.0, 3.0] [2.0, 3.0]
)");
}
