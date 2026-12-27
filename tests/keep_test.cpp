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

    add(mut self, keep mesh: Mesh) := self.meshes.append(mesh)
addMesh(mut world: World, keep mesh: Mesh) :=
    world.meshes.append(mesh)
addRow(mut world: World, keep row: List[f64] = []) := world.rows.append(row)
makeRow(n: i64) -> List[f64] :=
    row: List[f64] = []
    for i in 0 .. n - 1 do row.append(i)
    return row
relay(mut world: World, keep row: List[f64]) := addRow(world, row)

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
store(mut rows: List[List[i64]], keep xs: List[i64]) :=
    xs.append(0)
    rows.append(xs)
maybe(mut rows: List[List[i64]], keep xs: List[i64], wanted: bool) :=
    if wanted then rows.append(xs)
counted(keep xs: List[i64]) :=
    mine := xs
    mine.append(9)
    print(mine)
unused(keep xs: List[i64]) := print(0)
refilled(mut rows: List[List[i64]], keep xs: List[i64]) :=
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
push[T](mut s: Stack[T], keep x: T) := s.items.append(x)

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
withZero(keep xs: List[f64]) -> List[f64] :=
    xs.append(0.0)
    return xs
same(keep xs) := xs
grow(keep xs: List[f64], n: i64) -> List[f64] := if n == 0 then xs else grow(withZero(xs), n - 1)
pointsOf(keep ship: Ship) := ship.points
pick(keep a: List[f64], b: List[f64]) := if a.len() > b.len() then a else b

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

// A small value kept is copied: the caller still has it, and the function may change its own (the user's choice).
TEST(aSmallValueIsKeptAsACopy) {
    CHECK_EQUAL(outputAtEveryLimit("keepSmall", R"(Point := struct
    x: f64
    y: f64
halvings(keep x: f64) -> i64 :=
    n := 0
    while x > 1 do
        x /= 2
        n += 1
    return n
moved(keep p: Point, keep step: f64 = 2.0) -> Point :=
    p.x += step
    return p
untyped(keep x) :=
    x += 1
    return x
both(mut a: f64, keep b: f64) :=
    b += 1
    a += b
kept(mut ps: List[Point], keep p: Point) :=
    ps.append(p)
    p.x = 0.0
    ps[0].y = 9.0
    print(p)

speed := 10.0
print(halvings(speed), speed)
p := Point(1.5, 2.5)
print(moved(p), moved(p, 3.0), moved(step = 4.0, p = p), p)
n := 3
print(untyped(n), n)
both(speed, speed)
print(speed)
ps := [p]
kept(ps, ps[0])
print(ps)
)"),
                R"(4 10.0
Point(x = 3.5, y = 2.5) Point(x = 4.5, y = 2.5) Point(x = 5.5, y = 2.5) Point(x = 1.5, y = 2.5)
4 3
21.0
Point(x = 0.0, y = 2.5)
[Point(x = 1.5, y = 9.0), Point(x = 1.5, y = 2.5)]
)");
}

// The reason it is allowed: whether a struct is big may not be known in advance, so the same function takes both.
TEST(aStructGainingAListIsKeptByTheSameFunction) {
    const std::string functions = R"(add(mut ps: List[Particle], keep p: Particle) := ps.append(p)

ps: List[Particle] = []
)";
    CHECK_EQUAL(
        outputAtEveryLimit("keepBeforeList", "Particle := struct\n    x: f64\n" + functions + R"(p := Particle(1.5)
add(ps, p)
print(ps, p)
)"),
        "[Particle(x = 1.5)] Particle(x = 1.5)\n");
    CHECK_EQUAL(outputAtEveryLimit("keepAfterList", "Particle := struct\n    x: f64\n    trail: List[f64]\n" +
                                                        functions +
                                                        R"(p := Particle(1.5, [0.5])
add(ps, p)
print(ps)
)"),
                "[Particle(x = 1.5, trail = [0.5])]\n");
}

// Nothing is taken from the caller, so a function keeping a small value fits where it is only lent, and the other way
// round: in a function's type, given on, with a blank, and in an interface.
TEST(aSmallValueKeptFitsWhereItIsLent) {
    CHECK_EQUAL(outputAtEveryLimit("keepSmallFits", R"(Holds := interface
    put(mut self, keep x: f64)
    set(mut self, x: f64)
Cell := struct
    implements Holds
    x: f64
    put(mut self, x: f64) := self.x = x
    set(mut self, keep x: f64) :=
        x += 1
        self.x = x
fill(mut h: Holds, x: f64) :=
    h.put(x)
    print(x)
    h.set(x)
half(keep x: f64) -> f64 :=
    x /= 2
    return x
third(x: f64) -> f64 := x / 3
same[T](keep x: T) -> T := x
lent(f: f64 -> f64, x: f64) -> f64 := f(x) + x
kept(f: keep f64 -> f64, x: f64) -> f64 := f(x) + x
onward(f: keep f64 -> f64, x: f64) -> f64 := lent(f, x)
back(f: f64 -> f64, x: f64) -> f64 := kept(f, x)
blank[T](f: keep T -> T, x: T) -> T := f(x)

cell := Cell(0.0)
fill(cell, 6.0)
print(cell)
print(lent(half, 6.0), kept(half, 6.0), onward(half, 6.0), back(half, 6.0), blank(half, 6.0))
print(lent(third, 6.0), kept(third, 6.0), onward(third, 6.0), back(third, 6.0), blank(third, 6.0))
print(lent(same, 6.0), kept(same, 6.0), kept(x => x * 2, 6.0))
)"),
                R"(6.0
Cell(x = 7.0)
9.0 9.0 9.0 9.0 3.0
8.0 8.0 8.0 8.0 2.0
12.0 12.0 18.0
)");
}
