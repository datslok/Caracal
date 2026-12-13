#include "test.h"

#include "build_helpers.h"

// A blank in a function's type, `f: T -> T` and `f: () -> T` (docs/design/function-values.md).

// The function given first, its `T` settled by what comes after (the user's choice P, Dec 11 2026).
TEST(blankInFunctionTypeTakesTheFunctionFirst) {
    const ProgramRun run = buildAndRun("functionTypeBlankFirst", R"(apply[T](f: T -> T, x: T) := f(x)
square(x) := x * x
print(apply(x => x * 2, 3), apply(x => x * 2, 2.5), apply(square, 4), apply(floor, 2.5))
)");
    CHECK_EQUAL(run.output, R"(6 5.0 16 2.0
)");
}

// A `T` only the function says, from what it gives; a second blank from what a function makes of the first.
TEST(blankInFunctionTypeFromWhatItGives) {
    const ProgramRun run = buildAndRun("functionTypeBlankGives", R"(made[T](f: () -> T) -> T := f()
passed[T, U](x: T, f: T -> U) -> U := f(x)
pipe[A, B, C](f: A -> B, g: B -> C, x: A) := g(f(x))
both[T, U](f: (T, f64) -> U, x: T) := f(x, 0.5)
print(made(() => 4), made(() => 2.5), passed(3, x => x / 2), passed(2.5, floor))
print(pipe(x => x / 4, y => y > 0.5, 3), pipe(x => x * 2, y => y + 1, 20), both((n, h) => n * h, 6))
)");
    CHECK_EQUAL(run.output, R"(4 2.5 1.5 2
true 41 3.0
)");
}

// A function value already typed is taken as it is; one in a generic function's body is passed on.
TEST(blankInFunctionTypePassedOn) {
    const ProgramRun run = buildAndRun("functionTypeBlankPassedOn", R"(apply[T](f: T -> T, x: T) := f(x)
typed(g: f64 -> f64) := apply(g, 2)
twice[S](g: S -> S, x: S) := apply(g, apply(g, x))
untyped(g, x) := apply(g, x)
print(typed(x => x + 1), twice(x => x * 3, 2), twice(x => x / 2, 1.0), untyped(x => x - 1, 5))
)");
    CHECK_EQUAL(run.output, R"(3.0 18 0.25 4
)");
}

// A `T` that is nothing (the user's choice M, Dec 11 2026): held, passed and given back.
TEST(blankInFunctionTypeMayBeNothing) {
    const ProgramRun run = buildAndRun("functionTypeBlankNothing", R"(timeIt[T](f: () -> T) -> T :=
    result := f()
    print(0)
    return result
greet() := print(42)
passOn[U](g: () -> U) := timeIt(g)
print(timeIt(() => 7))
timeIt(greet)
x := timeIt(greet)
passOn(greet)
)");
    CHECK_EQUAL(run.output, R"(0
7
42
0
42
0
42
0
)");
}

// What the interface asks for works on the `T` a function gives.
TEST(blankInFunctionTypeWithAnInterface) {
    const ProgramRun run = buildAndRun("functionTypeBlankInterface", R"(Adds := interface
    (a: ThisType) + (b: ThisType) -> ThisType

doubled[T: Adds](f: () -> T) -> T := f() + f()
largest[T: Ordered](f: T -> T, a: T, b: T) := if f(a) > f(b) then f(a) else f(b)
print(doubled(() => 4), doubled(() => 1.5), largest(x => -x, 3, 5))
)");
    CHECK_EQUAL(run.output, R"(8 3.0 -3
)");
}
