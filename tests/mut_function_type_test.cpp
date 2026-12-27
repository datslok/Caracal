#include "test.h"

#include "build_helpers.h"

// `mut` in a function's type, `step: mut List[f64] -> nothing`: the function given may change what it is given, and
// one that only looks fits too (docs/design/function-values.md). Every program runs on a checked heap, which finds a
// list never freed, freed twice, or read after it was freed. Messages:
// tests/messages/check/fail_mut_function_types.car.

// Lists changed in place and grown, a struct's field and a number changed; one that only looks, named and unnamed.
TEST(aFunctionTypeLetsItsInputChange) {
    CHECK_EQUAL(outputAtEveryLimit("mutTypeChanges", R"(Ship := struct
    fuel: f64
push(mut ps: List[f64]) -> nothing :=
    for p in mut ps do p += 1.0
grow(mut ps: List[f64]) -> nothing := ps.append(9.5)
burn(mut ship: Ship) -> nothing := ship.fuel -= 2.5
bump(mut n: i64) -> nothing := n += 1
count(xs: List[f64]) -> i64 := xs.len()
run(step: mut List[f64] -> nothing, mut ps: List[f64]) -> nothing :=
    step(ps)
    step(ps)
fly(f: mut Ship -> nothing, mut ship: Ship) -> nothing := f(ship)
twice(f: mut i64 -> nothing) -> i64 :=
    n := 1
    f(n)
    f(n)
    return n

ps := [0.5, 5.5]
run(push, ps)
print(ps)
run(grow, ps)
print(ps)
run(count, ps)
run(xs => xs.len(), ps)
print(ps)
run(xs => grow(xs), ps)
print(ps)
ship := Ship(10.0)
fly(burn, ship)
print(ship)
print(twice(bump))
)"),
                R"([2.5, 7.5]
[2.5, 7.5, 9.5, 9.5]
[2.5, 7.5, 9.5, 9.5]
[2.5, 7.5, 9.5, 9.5, 9.5, 9.5]
Ship(fuel = 7.5)
3
)");
}

// Beside a kept input; handed on to another function; a row and a field changed; a blank.
TEST(aChangingFunctionTypeBesideOthers) {
    CHECK_EQUAL(outputAtEveryLimit("mutTypeBeside", R"(Ship := struct
    fuel: f64
    cargo: List[f64]
load(mut xs: List[f64], keep ys: List[f64]) -> nothing :=
    for y in ys do xs.append(y)
grow(mut ps: List[f64]) -> nothing := ps.append(9.5)
both(f: (mut List[f64], keep List[f64]) -> nothing, mut xs: List[f64]) -> nothing := f(xs, [7.5])
passOn(f: mut List[f64] -> nothing, mut xs: List[f64]) -> nothing := again(f, xs)
again(f: mut List[f64] -> nothing, mut xs: List[f64]) -> nothing := f(xs)
call[T](f: mut T -> nothing, mut x: T) -> nothing := f(x)

xs := [1.5]
both(load, xs)
print(xs)
passOn(grow, xs)
print(xs)
grid := [[1.5], [2.5]]
again(grow, grid[1])
print(grid)
ship := Ship(3.5, [])
again(grow, ship.cargo)
print(ship)
call(grow, xs)
print(xs)
)"),
                R"([1.5, 7.5]
[1.5, 7.5, 9.5]
[[1.5], [2.5, 9.5]]
Ship(fuel = 3.5, cargo = [9.5])
[1.5, 7.5, 9.5, 9.5]
)");
}
