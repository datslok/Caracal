#include "test.h"

#include "build_helpers.h"

#include <format>

// Functions as values (docs/design/function-values.md), `functionValue` in every name.

namespace {

std::string changedSince(const std::string& function, const std::string& variable, int line) {
    return std::format("changed-since-made: `{0}` keeps the `{1}` it was made with, but `{1}` changed on line {2}",
                       function, variable, line);
}

} // namespace

// Your own functions, and built-in ones, passed by name; one definition of `twice` for all.
TEST(functionValuePassedByName) {
    const ProgramRun run = buildAndRun("functionValueByName", R"(square(x) := x^2
half(x: f64) := x / 2
twice(f, x) := f(f(x))
print(twice(square, 3), twice(square, 1.5), twice(half, 10))
print(twice(sqrt, 16.0), twice(floor, 2.5))
)");
    CHECK_EQUAL(run.output, R"(81 5.0625 2.5
2.0 2
)");
}

TEST(functionValueUnnamed) {
    const ProgramRun run = buildAndRun("functionValueUnnamed", R"(apply(f, x) := f(x)
join(f, a, b) := f(a, b)
made(f) := f()
print(apply(x => x^2 + 1, 3), apply(x => x / 2, 5.0))
print(join((x, y) => x - y, 10, 4), made(() => 4))
print(apply(x => if x > 0 then x else -x, -7))
cube := x => x^3
print(cube(2), cube(0.5), apply(cube, 3))
print((x => x + 1)(5))
p := 100
q := 7
print(apply(x => p - q * x, 2), apply(x => apply(p => p * 2, x) + p, 1))
)");
    CHECK_EQUAL(run.output, R"(10 2.5
6 4
7
8 0.125 27
6
86 102
)");
}

// The value of then: changing `k` later changes nothing, and each round of a loop makes its own.
TEST(functionValueKeepsTheValueOfThen) {
    const ProgramRun run = buildAndRun("functionValueOfThen", R"(k := 2.0
scale := x => k * x
k = 10.0
print(scale(1.0), k)
same(f) := f
first := same(() => 0)
total := 0
for i in 1 .. 3 do
    add := x => x + i
    total = add(total) * 10
print(total, first())
)",
                                       {changedSince("scale", "k", 3)});
    CHECK_EQUAL(run.output, R"(2.0 10.0
1230 0
)");
}

// A function may give one back, its parameters inside; one inside another sees the outer one's input.
TEST(functionValueGivenBack) {
    const ProgramRun run = buildAndRun("functionValueGivenBack", R"(scaler(k) := x => k * x
double := scaler(2)
tenth := scaler(0.5)
print(double(21), tenth(3.0))
add := x => (y => x + y)
addFive := add(5)
print(addFive(1), add(1)(2))
compose(f, g) := x => f(g(x))
print(compose(x => x + 1, x => x * 10)(4), compose(sqrt, abs2)(-3.0))
abs2(x) := x * x
)");
    CHECK_EQUAL(run.output, R"(42 1.5
6 3
41 3.0
)");
}

// A struct, a const of the function's own, a `T`, and more numbers than fit in registers.
TEST(functionValueHoldsAnyValue) {
    const ProgramRun run = buildAndRun("functionValueHolds", R"(Whole := interface
    writtenWhole -> ThisType

Wide := struct
    a: f64
    b: f64
    c: f64
    d: f64
    e: f64
    f: f64
    g: f64
    h: f64
    i: f64

apply(f, x) := f(x)
run(x: f32) :=
    const g := 0.1
    return apply(y => g * y, x)
asT[T: Whole](x: T) := apply(y => (3 -> T), x)
wide := Wide(1, 2, 3, 4, 5, 6, 7, 8, 9)
tail := x => wide.i + x
wide.i = 100.0
print(run(1.0), asT(2.5), tail(1), apply(tail, 2))
pair := (x => x + 1, 5)
print(pair[0](pair[1]))
)",
                                       {changedSince("tail", "wide", 22)});
    CHECK_EQUAL(run.output, R"(0.1 3.0 10.0 11.0
6
)");
}

// `f: f64 -> f64`: what goes in becomes an f64, and what comes out.
TEST(functionValueWithAWrittenType) {
    const ProgramRun run = buildAndRun("functionValueTyped", R"(integrate(f: f64 -> f64, a: f64, b: f64, steps: i64) :=
    dx := (b - a) / steps
    total := 0.0
    for i in 0 ..< steps do
        total += f(a + (i + 0.5) * dx) * dx
    return total
square(x) := x^2
at(f: f64 -> f64, x: i64) := f(x)
pass(f: f64 -> f64) := at(f, 3)
both(f: (f64, i64) -> f64) := f(1, 2)
none(f: () -> i64) := f()
wholeOf(f: f64 -> i64) := f(2.5)
swap(f: ((i64, i64)) -> i64) := f((1, 2))
k := 2.0
print(integrate(x => k * x, 0, 1, 4), integrate(x => 3, 0, 2, 4), integrate(square, 0, 2, 2))
print(at(square, 3), at(x => x / 2, 3), at(x => 7, 1), pass(square), at(floor, 2))
print(both((x, n) => x / n), none(() => 5), swap(p => p[0] - p[1]), wholeOf(floor))
)");
    CHECK_EQUAL(run.output, R"(1.0 6.0 2.5
9.0 1.5 7.0 9.0 2.0
0.5 5 -1 2
)");
}

// Its name in a run-time error's call stack is the function as written.
TEST(functionValueInTheCallStack) {
    const ProgramRun run = buildAndRun("functionValueStack", R"(apply(f, x) := f(x)
print(apply(n => 10 // n, 0))
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK(run.errors.contains("n => 10 // n"));
}

// Methods, defaults, interfaces, `mut` and a `T`, each with functions as values.
TEST(functionValueMeetsTheRestOfTheLanguage) {
    const ProgramRun run = buildAndRun("functionValueMeets", R"(HasMass := interface
    mass: f64

Ball := struct
    mass: f64
    weigh(self, f: f64 -> f64) := f(self.mass)
    heavier(self) := x => x * self.mass

apply(f, x) := f(x)
withDefault(x: f64, f: f64 -> f64 = y => x * y, g = sqrt) := f(g(x))
massOf(b: HasMass) := apply(x => x * b.mass, 2.0)
addTo(total: mut f64, f) := total += f(total)
bump(x: mut i64) := x += 1
change(f, x: mut i64) := f(x)
scaler[T](k: T) := () => k
useScaler[T](k: T) := scaler(k)()
nested(f: f64 -> f64) := apply(x => f(x) + apply(y => f(y) * x, 1.0), 2.0)
sign(x) := apply(v => if v > 0 and v != 5 then 1 else if v == 0 or v == 5 then 0 else -1, x)
ball := Ball(3)
print(ball.weigh(x => x + 0.5), ball.heavier()(2), massOf(ball))
print(withDefault(4), withDefault(4, x => x + 1), withDefault(4, g = floor))
total := 2.0
addTo(total, x => x * 10)
n := 1
change(bump, n)
print(total, n, useScaler(7), nested(x => x + 1))
print(sign(3), sign(5), sign(-2))
x := 100
print(apply(x => x + 1, 1), x)
)");
    CHECK_EQUAL(run.output, R"(3.5 6.0 6.0
8.0 3.0 16.0
22.0 2 7 7.0
1 0 -1
2 100
)");
}

// A function value given back by a generic function, its `T` another function's `T` or a written type: each is checked
// where it is written (docs/architecture/interface-check.md), then run.
TEST(functionValueFromAGenericFunctionInAnother) {
    const ProgramRun run = buildAndRun("functionValueFromGeneric", R"(Times := interface
    (a: ThisType) * (b: ThisType) -> ThisType
    writtenWhole -> ThisType

scaled[T: Times](k: T) := x => k * x
passedOn[A: Times](k: A) := scaled(k)
twice[S: Times](k: S, x: S) -> S :=
    f := scaled(k)
    return f(f(x))
either[S: Times](k: S, first: bool) -> S :=
    f := if first then scaled(k) else passedOn(k)
    return f(k)
typed[S: Times](k: S) -> f64 := scaled(2.5)(4.0)
keeper[T](k: T) := () => k
inTuple[U](k: U) := (keeper(k), 1)
fromTuple[S](k: S) -> S := inTuple(k)[0]()
three[T: Times](k: T) :=
    const c: T = 3
    return () => c * (2 -> T)
useThree[S: Times](k: S) -> S := k * three(k)()
nested[T: Times](k: T) := x => (y => k * x * y)
useNested[S: Times](k: S) -> S := nested(k)(k)(k)
before(f: f64 -> f64) := x => f(x)
useBefore(g: f64 -> f64) -> f64 := before(g)(2.0)
print(twice(3, 2), twice(1.5, 2.0), either(3, true), either(0.5, false), typed(1))
print(fromTuple(7), fromTuple(2.5), useThree(2), useThree(0.5), useNested(2), useNested(0.5))
print(passedOn(4)(5), useBefore(x => x + 1))
)");
    CHECK_EQUAL(run.output, R"(18 4.5 9 0.25 10.0
7 2.5 12 3.0 8 0.125
20 3.0
)");
}
