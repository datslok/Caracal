#include "test.h"

#include "build_helpers.h"

// A function's type giving nothing, `f: f64 -> nothing` (docs/design/function-values.md). Every program runs on a
// checked heap. Messages: tests/messages/check/fail_nothing_function_types.car.

// Named, untyped, unnamed and with a block for a body; with one input, several and none; a whole number converted.
TEST(aFunctionTypeGivesNothing) {
    CHECK_EQUAL(outputAtEveryLimit("nothingTypeRuns", R"(show(x: f64) := print(x)
double(x) := print(2 * x)
counted(x: f64) :=
    for i in 0 ..< 2 do print(i, x)
greet() := print(42)
sum(x: f64, n: i64) := print(x + n)
call(xs: List[f64], f: f64 -> nothing) :=
    for x in xs do f(x)
onClick(f: () -> nothing) := f()
both(f: (f64, i64) -> nothing) := f(1, 2)

call([1.5, 2.5], show)
call([1.5], double)
call([3.5], counted)
k := 10.0
call([1.5, 2.5], x => print(k * x))
onClick(greet)
onClick(() => print(k))
both(sum)
both((x, n) => print(n, x))
)"),
                R"(1.5
2.5
3.0
0 3.5
1 3.5
15.0
25.0
42
10.0
3.0
2 1.0
)");
}

// Given on to another function, and called in a choice, beside a call that gives nothing too.
TEST(aFunctionGivingNothingIsGivenOnAndChosen) {
    CHECK_EQUAL(outputAtEveryLimit("nothingTypeGivenOn", R"(show(x: f64) := print(x)
once(f: f64 -> nothing, x: f64) := f(x)
twice(f: f64 -> nothing, x: f64) :=
    once(f, x)
    once(y => f(y + 1), x)
choose(loud: bool, f: f64 -> nothing) := if loud then f(1.5) else print(0)
either(loud: bool, f: f64 -> nothing) :=
    if loud then print(1) else f(2.5)
twice(show, 5.5)
choose(true, show)
choose(false, show)
either(true, show)
either(false, show)
)"),
                R"(5.5
6.5
1.5
0
1
2.5
)");
}

// Beside a `T`: one its input names, and one that is nothing itself, held while the other gives no value.
TEST(aFunctionGivingNothingBesideABlank) {
    CHECK_EQUAL(outputAtEveryLimit("nothingTypeBlank", R"(greet() := print(42)
run[T](x: T, f: T -> nothing) := f(x)
timeIt[T](f: () -> T) -> T :=
    result := f()
    print(0)
    return result
passOn(g: () -> nothing) := timeIt(g)
around[T](f: () -> T, after: () -> nothing, again: bool) -> T :=
    result := f()
    if again then after() else print(7)
    return result
run(3, n => print(n + 1))
run([1.5, 2.5], xs => print(xs.len()))
passOn(greet)
around(greet, greet, true)
around(greet, () => print(1), false)
print(around(() => 2.5, greet, true))
)"),
                R"(4
2
42
0
42
42
42
7
42
2.5
)");
}

// The case it was asked for: a mesh handed over to a function that gives nothing, freed once whoever takes it.
TEST(aFunctionGivingNothingKeepsItsInput) {
    CHECK_EQUAL(outputAtEveryLimit("nothingTypeKeeps", R"(Mesh := struct
    points: List[f64]
World := struct
    meshes: List[Mesh]
addMesh(world: World, keep mesh: Mesh) :=
    mesh.points.append(9.5)
    all := [mesh]
    print(world.meshes.len(), all[0].points.len())
count(world: World, mesh: Mesh) := print(world.meshes.len() + mesh.points.len())
fill(world: World, f: (World, keep Mesh) -> nothing) :=
    for i in 0 ..< 2 do
        mesh := Mesh([1.5, 2.5])
        f(world, mesh)
world := World([Mesh([0.5])])
fill(world, addMesh)
fill(world, count)
fill(world, (w, mesh) => print(mesh.points.len()))
)"),
                R"(1 3
1 3
3
3
2
2
)");
}

// One that gives an answer, given where nothing is asked: dropped as on a line of its own (the user's choice, Dec 15
// 2026). Named, built in, unnamed calling one, in a variable, and given on with its own type.
TEST(anAnswerNotAskedForIsDropped) {
    CHECK_EQUAL(outputAtEveryLimit("nothingTypeDrops", R"(launch(fuel: f64) -> f64 :=
    print(fuel)
    return fuel - 1
untyped(x) :=
    print(x)
    return (x, 2 * x)
call(xs: List[f64], f: f64 -> nothing) :=
    for x in xs do f(x)
typed(f: f64 -> f64) :=
    call([f(5.5)], f)
run[T](x: T, f: T -> nothing) := f(x)
either(loud: bool, f: f64 -> nothing) := if loud then f(7.5) else print(0)
call([1.5, 2.5], launch)
call([3.5], untyped)
call([4.5], sin)
call([4.5], x => launch(x + 1))
double := x => x * 2
call([4.5], double)
typed(launch)
k := 10.0
typed(x => launch(k * x))
run(8, untyped)
either(true, launch)
)"),
                R"(1.5
2.5
3.5
5.5
5.5
4.5
55.0
540.0
8
7.5
)");
}

// A dropped list is freed once: a new one, one looked at, one in a struct, and one kept and given back.
TEST(aListNotAskedForIsFreed) {
    CHECK_EQUAL(outputAtEveryLimit("nothingTypeDropsLists", R"(Curve := struct
    points: List[f64]
copied(xs: List[f64]) := xs.copy()
same(xs: List[f64]) := xs
curve(xs: List[f64]) := Curve([xs[0], 0.5])
grown(keep xs: List[f64]) -> List[f64] :=
    xs.append(9.5)
    print(xs.len())
    return xs
view(f: List[f64] -> nothing) :=
    xs := [1.5, 2.5]
    for i in 0 ..< 2 do f(xs)
    print(xs)
hand(f: keep List[f64] -> nothing) :=
    for i in 0 ..< 2 do
        xs := [1.5, 2.5]
        f(xs)
lent(f: List[f64] -> look List[f64]) := view(f)
view(copied)
view(same)
view(curve)
view(xs => copied(xs))
hand(grown)
hand(same)
hand(copied)
hand(xs => grown(xs))
lent(same)
)"),
                R"([1.5, 2.5]
[1.5, 2.5]
[1.5, 2.5]
[1.5, 2.5]
3
3
3
3
[1.5, 2.5]
)");
}

// `-> nothing` on a function's own first line, or left out: the same (the user's choice, Dec 16 2026).
TEST(aFirstLineSaysNothing) {
    CHECK_EQUAL(outputAtEveryLimit("nothingFirstLine", R"(greet() -> nothing :=
    print(42)
show(x: f64) -> nothing := print(x)
early(n: i64) -> nothing :=
    if n > 5 then return
    print(n)
both[T](a: T, b: T) -> nothing :=
    print(a)
    print(b)
untyped(x) -> nothing := print(2 * x)
pick(loud: bool) -> nothing := if loud then greet() else show(1.5)
add(mut xs: List[f64], x: f64) -> nothing := xs.append(x)
call(xs: List[f64], f: f64 -> nothing) -> nothing :=
    for x in xs do f(x)
Drawable := interface
    draw(self) -> nothing
Circle := struct
    radius: f64
    draw(self) := print(self.radius)
Square := struct
    side: f64
    draw(self) -> nothing := print(self.side)
drawn(thing: Drawable) -> nothing := thing.draw()
greet()
early(3)
early(7)
both(1, 2)
untyped(4)
pick(true)
pick(false)
xs := [0.5]
add(xs, 2.5)
call(xs, show)
drawn(Circle(3.5))
drawn(Square(4.5))
)"),
                R"(42
3
1
2
8
42
1.5
0.5
2.5
3.5
4.5
)");
}

// A block with no `return` of a value gives nothing, so it calls itself with no type written; one line writes it.
TEST(aFunctionGivingNothingCallsItself) {
    CHECK_EQUAL(outputAtEveryLimit("nothingRecursion", R"(countdown(n: i64) :=
    print(n)
    if n > 1 then countdown(n - 1)
untyped(n) :=
    if n > 1 then
        untyped(n - 1)
    print(n)
below(n: i64) :=
    if n > 0 then below(n - 1)
    if n == 0 then return
    print(10 * n)
even(n: i64) :=
    print(n)
    if n > 0 then odd(n - 1)
odd(n: i64) :=
    print(-n)
    if n > 0 then even(n - 1)
stepped(n: i64, step: i64 = 2) :=
    print(n)
    if n > 0 then stepped(n - step)
down(n: i64) -> nothing := if n > 0 then down(n - 1) else print(n)
Ship := struct
    fuel: f64
    burn(mut self) :=
        self.fuel -= 1
        if self.fuel > 0 then self.burn()
countdown(2)
untyped(2.5)
below(2)
even(2)
stepped(2)
down(5)
ship := Ship(2.5)
ship.burn()
print(ship.fuel)
)"),
                R"(2
1
0.5
1.5
2.5
10
20
2
-1
0
2
0
0
-0.5
)");
}

// One line whose call gives an answer, under `-> nothing`: dropped as on a line of its own (the user's choice, Dec 16
// 2026). Named, built in, a method's, given by a `T`, building a struct, in itself, and where an interface asks it.
TEST(aFirstLineSayingNothingDropsItsCallsAnswer) {
    CHECK_EQUAL(outputAtEveryLimit("nothingOneLineDrops", R"(launch(fuel: f64) -> f64 :=
    print(fuel)
    return fuel - 1
start(fuel: f64) -> nothing := launch(fuel)
below(fuel: f64) -> nothing :=
    launch(fuel)
untyped(x) -> nothing := launch(2 * x)
quiet(x: f64) -> nothing := sin(x)
made[T](f: () -> T) -> nothing := f()
greet() := print(42)
counted(n: i64) -> i64 :=
    print(n)
    if n > 0 then again(n - 1)
    return n
again(n: i64) -> nothing := counted(n)
Loud[T] := struct
    part: T
    size: f64 = launch(7.5)
build() -> nothing := Loud(1)
Drawable := interface
    draw(self) -> nothing
Deck := struct
    cards: List[i64]
    take(self) -> i64 :=
        print(self.cards[last])
        return self.cards[last]
    draw(self) -> nothing := self.take()
drawn(thing: Drawable) -> nothing := thing.draw()
call(xs: List[f64], f: f64 -> nothing) :=
    for x in xs do f(x)
start(10.0)
below(20.0)
untyped(1.5)
quiet(1.5)
made(() => launch(4.5))
made(greet)
again(1)
build()
drawn(Deck([7, 12]))
call([0.5], start)
)"),
                R"(10.0
20.0
3.0
4.5
42
1
0
7.5
12
0.5
)");
}

// The same with lists: a new one freed once, one looked at left alone, one kept and given back, one in a struct.
TEST(aListDroppedOnAFirstLineIsFreed) {
    CHECK_EQUAL(outputAtEveryLimit("nothingOneLineLists", R"(Curve := struct
    points: List[f64]
copied(xs: List[f64]) := xs.copy()
same(xs: List[f64]) := xs
row(grid: List[List[f64]]) := grid[0]
curve(xs: List[f64]) := Curve([xs[0], 0.5])
grown(keep xs: List[f64]) -> List[f64] :=
    xs.append(9.5)
    print(xs.len())
    return xs
dropCopy(xs: List[f64]) -> nothing := copied(xs)
dropLook(xs: List[f64]) -> nothing := same(xs)
dropRow(grid: List[List[f64]]) -> nothing := row(grid)
dropCurve(xs: List[f64]) -> nothing := curve(xs)
dropBuilt(keep xs: List[f64]) -> nothing := Curve(xs)
dropGrown(keep xs: List[f64]) -> nothing := grown(xs)
dropAny[T](x: T, f: T -> T) -> nothing := f(x)
xs := [1.5, 2.5]
grid := [[3.5], [4.5]]
for i in 0 ..< 2 do
    dropCopy(xs)
    dropLook(xs)
    dropRow(grid)
    dropCurve(xs)
    dropBuilt(xs.copy())
    dropGrown(xs.copy())
    dropAny(xs, ys => ys.copy())
print(xs, grid)
)"),
                R"(3
3
[1.5, 2.5] [[3.5], [4.5]]
)");
}

// An unnamed function whose call gives back a part of a value of its own: where nothing is asked it is dropped, so it
// needs no place to go, though where an answer is asked it can't be given back.
TEST(anUnnamedFunctionsOwnPartIsDropped) {
    CHECK_EQUAL(outputAtEveryLimit("nothingTypeOwnPart", R"(Ship := struct
    id: i64
    points: List[i64]
    rows: List[List[i64]] = []
pointsOf(ship: Ship) -> look List[i64] := ship.points
partOf(ship: Ship) :=
    print(ship)
    return pointsOf(ship)
hand(keep ship: Ship, act: keep Ship -> nothing) := act(ship)
visit[T](x: T, act: T -> nothing) := act(x)
often(act: () -> nothing) :=
    for _ in 0 ..< 2 do act()
onto(act: keep Ship -> nothing) := hand(Ship(5, [5]), act)
twice[T](x: T, act: T -> nothing) := visit(x, y => act(y))
ask(ship: Ship, act: Ship -> i64) := print(act(ship))
s := Ship(3, [7], [[8]])
n := 4
hand(s.copy(), ship => partOf(ship))
visit(s, ship => partOf(ship.copy()))
often(() => partOf(Ship(n, [n])))
onto(ship => partOf(ship))
twice(s, ship => partOf(ship.copy()))
unused(act: () -> nothing) := print(1)
fleet() := Ship(6, [6], [[6]])
often(() => partOf(fleet()))
unused(() => partOf(fleet()))
size := ship => partOf(ship).len()
ask(s, size)
visit(s, size)
print(s)
)"),
                R"(Ship(id = 3, points = [7], rows = [[8]])
Ship(id = 3, points = [7], rows = [[8]])
Ship(id = 4, points = [4], rows = [])
Ship(id = 4, points = [4], rows = [])
Ship(id = 5, points = [5], rows = [])
Ship(id = 3, points = [7], rows = [[8]])
Ship(id = 6, points = [6], rows = [[6]])
Ship(id = 6, points = [6], rows = [[6]])
1
Ship(id = 3, points = [7], rows = [[8]])
1
Ship(id = 3, points = [7], rows = [[8]])
Ship(id = 3, points = [7], rows = [[8]])
)");
}
