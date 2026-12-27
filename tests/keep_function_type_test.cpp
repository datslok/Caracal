#include "test.h"

#include "build_helpers.h"

// `keep` in a function's type, `f: keep List[f64] -> Curve`: what `f` is given is handed over to it
// (docs/design/parameters.md). Every program runs on a checked heap, which finds a list never freed, freed twice, or
// read after it was freed. Messages: tests/messages/check/fail_keep_function_types.car.

// Named, unnamed, and one that only looks: the list is freed once whoever takes it.
TEST(aFunctionTypeHandsItsInputOver) {
    CHECK_EQUAL(outputAtEveryLimit("keepTypeHands", R"(Curve := struct
    points: List[f64]
makeCurve(keep xs: List[f64]) -> Curve := Curve(xs)
longer(keep xs: List[f64]) -> Curve :=
    xs.append(9.5)
    return Curve(xs)
rebuilt(xs: List[f64]) -> Curve := Curve([xs[0]])
count(xs: List[f64]) -> i64 := xs.len()
build(f: keep List[f64] -> Curve) -> Curve :=
    xs := [1.5, 2.5]
    return f(xs)
measure(f: keep List[f64] -> i64) -> i64 :=
    row := [1.5, 2.5, 3.5]
    return f(row) + f([4.5])

print(build(makeCurve))
print(build(longer))
print(build(rebuilt))
print(build(xs => Curve(xs)))
print(measure(count))
print(measure(xs => xs.len()))
k := 2.5
print(build(xs => Curve([xs[1] * k])))
)"),
                R"(Curve(points = [1.5, 2.5])
Curve(points = [1.5, 2.5, 9.5])
Curve(points = [1.5])
Curve(points = [1.5, 2.5])
4
4
Curve(points = [6.25])
)");
}

// Beside an input only looked at, a struct holding a list, a part of one, and `keep` on the function's own parameter.
TEST(aFunctionTypeKeepsOneOfItsInputs) {
    CHECK_EQUAL(outputAtEveryLimit("keepTypeOneInput", R"(Ship := struct
    id: i64
    points: List[f64]
joined(keep xs: List[f64], ys: List[f64]) -> List[f64] :=
    for y in ys do xs.append(y)
    return xs
second(xs: List[f64], keep ys: List[f64]) -> List[f64] := ys
renamed(keep ship: Ship, id: i64) -> Ship := Ship(id, ship.points)
both(f: (keep List[f64], List[f64]) -> List[f64], keep xs: List[f64]) -> f64 :=
    ys := [7.5]
    zs := f(xs, ys)
    return zs[last] + ys[0]
other(f: (List[f64], keep List[f64]) -> List[f64]) -> List[f64] :=
    xs := [1.5]
    ys := [2.5]
    zs := f(xs, ys)
    zs.append(xs[0])
    return zs
rename(f: (keep Ship, i64) -> Ship, keep ship: Ship) -> Ship := f(ship, 8)
onPart(f: keep List[f64] -> i64) -> i64 :=
    ship := Ship(3, [1.5, 2.5])
    n := f(ship.points)
    ship.points = [0.5]
    return n + ship.points.len()

print(both(joined, [1.5]))
print(other(second))
print(rename(renamed, Ship(1, [4.5])))
print(rename((ship, id) => Ship(id + 1, ship.points), Ship(1, [4.5])))
print(onPart(xs => xs.len()))
)"),
                R"(15.0
[2.5, 1.5]
Ship(id = 8, points = [4.5])
Ship(id = 9, points = [4.5])
3
)");
}

// In a loop, in branches, given twice, given on to another function, and in a function calling itself.
TEST(aKeepingFunctionTypeInLoopsAndBranches) {
    CHECK_EQUAL(
        outputAtEveryLimit("keepTypeLoops", R"(add(mut rows: List[List[i64]], f: keep List[i64] -> List[i64], n: i64) :=
    for i in 0 ..< n do
        row := [i]
        if i == 1 then
            print(row)
        else
            rows.append(f(row))
twice(f: keep List[i64] -> List[i64], keep xs: List[i64]) -> List[i64] := f(f(xs))
relay(f: keep List[i64] -> List[i64]) -> List[i64] := twice(f, [5])
lent(f: List[i64] -> i64) -> i64 := handed(f)
handed(f: keep List[i64] -> i64) -> i64 := f([1, 2])
again(f: keep List[i64] -> List[i64], keep xs: List[i64], n: i64) -> List[i64] :=
    if n == 0 then return xs
    return again(f, f(xs), n - 1)
grown(keep xs: List[i64]) -> List[i64] :=
    xs.append(xs.len())
    return xs
same(keep xs: List[i64]) -> List[i64] := xs

rows: List[List[i64]] = []
add(rows, grown, 3)
add(rows, xs => [xs.len(), 8], 1)
print(rows)
print(twice(same, [4]))
print(relay(grown))
print(lent(xs => xs.len()))
print(again(grown, [6], 3))
)"),
        R"([1]
[[0, 1], [2, 1], [1, 8]]
[4]
[5, 1, 2]
2
[6, 1, 2, 3]
)");
}

// A blank, `keep T`: a list is handed over, a number copied.
TEST(aKeptBlankInAFunctionType) {
    CHECK_EQUAL(outputAtEveryLimit("keepTypeBlank", R"(Box[T] := struct
    inside: T
apply[T, U](f: keep T -> U, keep x: T) -> U := f(x)
boxed(keep xs: List[f64]) -> Box[List[f64]] := Box(xs)
print(apply(boxed, [1.5]))
print(apply(xs => Box(xs), [2.5]))
print(apply(x => x * 2, 4))
print(apply(xs => xs.len(), [1, 2, 3]))
)"),
                R"(Box(inside = [1.5])
Box(inside = [2.5])
8
3
)");
}

// One unnamed function given both where its input is lent and where it is handed over.
TEST(anUnnamedFunctionIsKeptOnlyWhereItsTypeSays) {
    CHECK_EQUAL(outputAtEveryLimit("keepTypeBothWays", R"(lent(f: List[i64] -> i64) -> i64 :=
    xs := [1, 2]
    return f(xs) + xs.len()
handed(f: keep List[i64] -> i64) -> i64 :=
    xs := [1, 2, 3]
    return f(xs)
k := 10
size := xs => xs.len() * k
print(lent(size))
print(handed(size))
print(handed(size) + lent(size))
)"),
                "22\n30\n52\n");
}
