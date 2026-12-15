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
each(xs: List[f64], f: f64 -> nothing) :=
    for x in xs do f(x)
onClick(f: () -> nothing) := f()
both(f: (f64, i64) -> nothing) := f(1, 2)

each([1.5, 2.5], show)
each([1.5], double)
each([3.5], counted)
k := 10.0
each([1.5, 2.5], x => print(k * x))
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
run([1.5, 2.5], xs => print(len(xs)))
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
    print(len(world.meshes), len(all[0].points))
count(world: World, mesh: Mesh) := print(len(world.meshes) + len(mesh.points))
fill(world: World, f: (World, keep Mesh) -> nothing) :=
    for i in 0 ..< 2 do
        mesh := Mesh([1.5, 2.5])
        f(world, mesh)
world := World([Mesh([0.5])])
fill(world, addMesh)
fill(world, count)
fill(world, (w, mesh) => print(len(mesh.points)))
)"),
                R"(1 3
1 3
3
3
2
2
)");
}
