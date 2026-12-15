#include "test.h"

#include "build_helpers.h"

// `sum[T: Adds](a: T, b: T)`: two parameters of one type (docs/design/functions.md), `generic` in every name.

namespace {

const std::string adds = R"(Adds := interface
    (a: ThisType) + (b: ThisType) -> ThisType

HasArea := interface
    area(self) -> f64

Vec2 := struct
    x: f64
    y: f64

(a: Vec2) + (b: Vec2) := Vec2(a.x + b.x, a.y + b.y)

)";

} // namespace

// One definition for numbers and structs; the condition in the brackets, after `where`, in both, or none.
TEST(genericFunctionsTakeOneTypeForT) {
    const ProgramRun run = buildAndRun("genericOneType", adds + R"(sum[T: Adds](a: T, b: T) := a + b
alsoSum[T](a: T, b: T) -> T where T: Adds := a + b
thrice[T: Adds](a: T) where T: Adds :=
    return a + a + a
pair[T, U](a: T, b: U, c: T) := (a, b, c)
print(sum(1, 2), sum(1.5, 2.5), sum(Vec2(1, 2), Vec2(10, 20)))
print(alsoSum(b = 1, a = 2), thrice(1.5))
print(pair(1, true, 2))
)");
    CHECK_EQUAL(run.output, R"(3 4.0 Vec2(x = 11.0, y = 22.0)
3 4.5
(1, true, 2)
)");
}

// As in a sum: a written number takes the other's type, and a whole number meeting a decimal becomes it.
TEST(genericNumbersMeetAsInASum) {
    const ProgramRun run = buildAndRun("genericNumbersMeet", R"(both[T](a: T, b: T) := (a, b)
n := 3
small: u8 = 7
single: f32 = 0.1
print(both(1, 2.5), both(2.5, 1), both(n, 2.5), both(2.5, n))
print(both(n, single), both(single, 0.1), both(small, 2) == (small, small))
print(both((1, 2.5), (n, n)), both((n, n), (0.5, 1)))
)");
    CHECK_EQUAL(run.output, R"((1.0, 2.5) (2.5, 1.0) (3.0, 2.5) (2.5, 3.0)
(3.0, 0.1) (0.1, 0.1) false
((1, 2.5), (3, 3.0)) ((3.0, 3), (0.5, 1))
)");
}

// `T` is a type inside the function too, and in what it gives.
TEST(genericTypeIsATypeInTheBody) {
    const ProgramRun run = buildAndRun("genericInBody", R"(Sums := interface
    (a: ThisType) + (b: ThisType) -> ThisType
    writtenWhole -> ThisType
swapped[T, U](a: T, b: U) -> (U, T) := (b, a)
total[T: Sums](a: T, count: i64) -> T :=
    sum: T = 0
    for _ in 0 ..< count do sum += a
    return sum
asT[T: Sums](a: T) := 7 -> T
zero[T: Sums](a: T) -> T := 0
print(swapped(1, 2.5), total(3, 4), total(0.5, 3))
print(asT(2.5), asT(1), zero(1.5), zero(9))
)");
    CHECK_EQUAL(run.output, R"((2.5, 1) 12 1.5
7.0 7 0.0 0
)");
}

// With `mut`, defaults on other parameters, methods, and a call of itself.
TEST(genericFunctionsWorkWithTheRest) {
    const ProgramRun run = buildAndRun("genericWithTheRest", adds + R"(swap[T](mut a: T, mut b: T) := a, b = b, a
scaled[T: Adds](a: T, times: i64 = 2) -> T :=
    if times <= 1 then return a
    return a + scaled(a, times - 1)
Scales := interface
    (k: f64) * (x: ThisType) -> f64
Box := struct
    size: f64
    grown[T: Scales](self, first: T, second: T) := self.size * first * second
    area(self) := self.size^2
area[S: HasArea](shape: S, other: S) := shape.area() + other.area()
x := 1
y := 2
swap(x, y)
print(x, y, scaled(5), scaled(Vec2(1, 2), 3))
print(Box(2).grown(3, 0.5), area(Box(1), Box(2)))
)");
    CHECK_EQUAL(run.output, R"(2 1 10 Vec2(x = 3.0, y = 6.0)
3.0 5.0
)");
}

// A struct's method with a `T` of its own fits an interface by the types asked for.
TEST(genericMethodsFitInterfaces) {
    const ProgramRun run = buildAndRun("genericMethodsFit", R"(Joins := interface
    join(self, a: i64, b: f64) -> f64

Glue := struct
    implements Joins
    strength: f64
    join[T](self, a: T, b: T) := a

use2(j: Joins) := j.join(1, 2.5)
print(use2(Glue(1)))
)");
    CHECK_EQUAL(run.output, "1.0\n");
}
