#include "test.h"

#include "build_helpers.h"

// A call's arguments: names go by name, positions by position, and conflicts are errors (docs/design/arguments.md).
// Messages: tests/messages/check/fail_named_arguments.car, fail_structs.car, fail_embedding.car.

TEST(argumentsGoByNameOrByPosition) {
    const ProgramRun run = buildAndRun("byNameOrPosition", R"(f(a: i64, b: i64, c: i64) := 100 * a + 10 * b + c
print(f(1, 2, 3))
print(f(1, b = 2, 3))
print(f(a = 1, 2, 3))
print(f(b = 2, a = 1, 3))
print(f(c = 3, 2, a = 1))
print(f(c = 3, 2, a = f(b = 0, a = 0, 1)))
)");
    CHECK_EQUAL(run.output, "123\n123\n123\n123\n123\n123\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// Leaving a default out is as writing it: `10` stands second, so it is `y`, whether `x` is given or not.
TEST(aPositionCountsPastALeftOutDefault) {
    const ProgramRun run =
        buildAndRun("pastADefault", R"(draw(x: i64 = 0, y: i64 = 0, size: i64 = 1) := print(x, y, size)
draw(size = 5, 10)
draw(size = 5, 10, x = 0)
draw(size = 5, 10, x = 7)
draw(10, size = 5)
)");
    CHECK_EQUAL(run.output, "0 10 5\n0 10 5\n7 10 5\n10 0 5\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// Worked out left to right as written, wherever each one goes.
TEST(argumentsOutOfPlaceAreWorkedOutAsWritten) {
    const ProgramRun run = buildAndRun("outOfPlaceOrder", R"(tell(x: i64) -> i64 :=
    print(x)
    return x
f(a: i64, b: i64, c: i64) := 100 * a + 10 * b + c
print(f(c = tell(3), tell(2), a = tell(1)))
)");
    CHECK_EQUAL(run.output, "3\n2\n1\n123\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// A function with types left out gets its copy by its parameters, not by where the arguments stand.
TEST(argumentsOutOfPlacePickTheirCopy) {
    const ProgramRun run = buildAndRun("outOfPlaceCopy", R"(whole(x: i64) := x
mix(a, b, c) := (whole(a), b, c)
print(mix(b = 2.5, a = 7, true))
print(mix(c = true, 2.5, a = 7))
)");
    CHECK_EQUAL(run.output, "(7, 2.5, true)\n(7, 2.5, true)\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// A list changed or kept through an argument that stands after a name.
TEST(aListIsGivenAfterANamedArgument) {
    const ProgramRun run =
        buildAndRun("listAfterName", R"(put(value: i64, mut xs: List[i64], at: i64 = 0) := xs[at] = value
join(first: List[i64], keep second: List[i64]) :=
    second.append(first[0])
    return second
xs := [1, 2, 3]
put(value = 9, xs)
put(at = 2, xs, value = 8)
print(xs)
print(join(first = xs, [5]))
)");
    CHECK_EQUAL(run.output, "[9, 2, 8]\n[5, 9]\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// The struct a method is called on isn't written in the brackets, so the first one there is the method's first.
TEST(aMethodsPositionsStartInItsBrackets) {
    const ProgramRun run = buildAndRun("methodPositions", R"(Base := struct
    n: i64
    f(self, a: i64, b: i64, c: i64 = 9) := 1000 * self.n + 100 * a + 10 * b + c

base := Base(4)
print(base.f(b = 2, a = 1, 3))
print(base.f(b = 2, a = 1))
print(base.f(c = 3, 2, a = 1))
)");
    CHECK_EQUAL(run.output, "4123\n4129\n4123\n");
    CHECK_EQUAL(run.exitCode, 0);
}

TEST(aStructIsBuiltByNameAndPosition) {
    const ProgramRun run = buildAndRun("structPositions", R"(Particle := struct
    mass: f64
    charge: f64
    age: f64 = 0

Pair[T] := struct
    low: T
    high: T

print(Particle(mass = 2, 0.5))
print(Particle(age = 3, 0.5, mass = 2))
print(Pair(low = 1, 2.5))
)");
    CHECK_EQUAL(run.output, R"(Particle(mass = 2.0, charge = 0.5, age = 0.0)
Particle(mass = 2.0, charge = 0.5, age = 3.0)
Pair(low = 1.0, high = 2.5)
)");
    CHECK_EQUAL(run.exitCode, 0);
}

// Two fields lent by one part are two positions, as written, though the struct is given the one part.
TEST(aLentFieldCountsAsAPosition) {
    const ProgramRun run = buildAndRun("lentPositions", R"(Body := struct
    x: f64
    mass: f64 = 1

Ball := struct
    use motion: Body
    radius: f64
    age: f64 = 0

print(Ball(x = 1, 3))
print(Ball(x = 1, mass = 2, 3, radius = 4))
print(Ball(x = 1, 3, mass = 2))
)");
    CHECK_EQUAL(run.output, R"(Ball(motion = Body(x = 1.0, mass = 1.0), radius = 3.0, age = 0.0)
Ball(motion = Body(x = 1.0, mass = 2.0), radius = 4.0, age = 3.0)
Ball(motion = Body(x = 1.0, mass = 2.0), radius = 3.0, age = 0.0)
)");
    CHECK_EQUAL(run.exitCode, 0);
}

// Every place of `print` is a value to print; an option is reached only by its name.
TEST(printsOptionsMayStandAnywhere) {
    const ProgramRun run = buildAndRun("printOptions", R"(print(decimals = 2, 1.5)
print(1.5, decimals = 2, 2.5)
print(1.5, 2)
)");
    CHECK_EQUAL(run.output, "1.50\n1.50 2.50\n1.5 2\n");
    CHECK_EQUAL(run.exitCode, 0);
}
