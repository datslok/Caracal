#include "test.h"

#include "build_helpers.h"

// A default of a blank's type, `value: T = 0` (docs/design/arguments.md): it works for every `T`, and gives `T` when
// nothing else does; `blankDefault` in every name.

namespace {

const std::string whole = R"(Whole := interface
    writtenWhole -> ThisType
    (a: ThisType) + (b: ThisType) -> ThisType

)";

} // namespace

// Left out, the default is as if the caller had written it: of the `T` the others give, else its own type.
TEST(aBlankDefaultTakesTheTypeOfTheOthersOrItsOwn) {
    const ProgramRun run =
        buildAndRun("blankDefaultCall", whole + R"(fill[T: Whole](n: i64, value: T = 0) := value + value
add[T: Whole](a: T, b: T = 1) := a + b
both[T: Whole](a: T = 1, b: T = 2) := a + b
print(fill(3), fill(3, 2.5), fill(3, 7 -> u8))
print(add(2.5), add(7 -> u8), add(-1 -> i8))
print(both(), both(b = 3 -> f32), both(a = 0.5))
)");
    CHECK_EQUAL(run.output, R"(0 5.0 14
3.5 8 0
3 4.0 2.5
)");
}

// A `u8` default stays one: `add(255 -> u8)` adds 255 and 1 as u8s, which overflows.
TEST(aBlankDefaultIsOfTheTypeItMeets) {
    const ProgramRun run = buildAndRun("blankDefaultOverflow", whole + R"(add[T: Whole](a: T, b: T = 1) := a + b
print(add(255 -> u8))
)");
    CHECK(run.errors.contains("255 + 1 doesn't fit in u8"));
}

// `Lone()` is `Lone(x = 1)`: an i64 alone, the kind it meets otherwise; a given field decides the rest.
// A default may name its blank once the call, or a default before it, has said what it is (the user's choice, Dec 10).
TEST(aBlankDefaultMayNameItsBlankOnceKnown) {
    const ProgramRun run =
        buildAndRun("blankDefaultNamesBlank", whole + R"(both[T: Whole](a: T = 1, b: T = (2 -> T)) := a + b
print(both(), both(0.5), both(a = (1 -> u8)))
)");
    CHECK_EQUAL(run.output, "3 2.5 3\n");
}

TEST(aStructsBlankDefaultTakesTheKindItMeets) {
    const ProgramRun run = buildAndRun("blankDefaultStruct", whole + R"(Lone[T: Whole] := struct
    x: T = 1
Two[T: Whole] := struct
    a: T = 1
    b: T = a
q: Lone[f32] = Lone()
r: Two[u8] = Two()
print(Lone(), q, Lone() == Lone(x = 1))
print(Two(), Two(b = 2.5), r)
)");
    CHECK_EQUAL(run.output, R"(Lone(x = 1) Lone(x = 1.0) true
Two(a = 1, b = 1) Two(a = 1.0, b = 2.5) Two(a = 1, b = 1)
)");
}

// Left out, a default that is an unnamed function works beside a function given, by name or not, whose body isn't
// checked yet: the shape of `animate(state, step, until = ...)` (docs/design/animations.md).
TEST(aBlankDefaultMayBeAFunction) {
    const ProgramRun run = buildAndRun("blankDefaultFunction", R"(twice(mut x: f64) := x *= 2
count[T](mut state: T, step: mut T -> nothing, until: T -> bool = s => true, time: T -> f64 = s => nan) :=
    steps := 0
    while steps < 5 do
        step(state)
        steps += 1
        if until(state) then return steps
    return steps
x := 1.0
byName := count(x, twice)
print(byName, x)
unnamed := count(x, y => twice(y))
print(unnamed, x)
oneLeftOut := count(x, twice, time = y => y)
print(oneLeftOut, x)
otherLeftOut := count(x, twice, y => y > 20)
print(otherLeftOut, x)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "1 2.0\n1 4.0\n1 8.0\n2 32.0\n");
}

// Unnamed functions inside one another, their inputs alike, and a `T` named inside: `2a + 1.5`, then a 3 of `T`'s type.
TEST(aBlankDefaultMayHoldFunctionsInsideOneAnother) {
    const ProgramRun run = buildAndRun("blankDefaultFunctionsInside", whole + R"(at(f: f64 -> f64, x: f64) := f(x)
twiceOf[T](x: T, f: T -> f64 = a => at(b => 2 * b, a -> f64) + at(a => a + 1, 0.5)) := f(x)
sameKind[T: Whole](x: T, f: T -> T = a => (3 -> T)) := f(x)
print(twiceOf(5 -> u8), twiceOf(1.5))
print(sameKind(5 -> u8), sameKind(1.5))
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "11.5 4.5\n3 3.0\n");
}

// The `b` after an unnamed function with an input `b` is the script's own again: 2 * 5 + 100.
TEST(anInputsNameIsTheVariablesAgainAfterItsFunction) {
    const ProgramRun run = buildAndRun("inputNameAfterFunction", R"(at(f: f64 -> f64, x: f64) := f(x)
b := 100.0
print(at(a => at(b => 2 * b, a) + b, 5.0))
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "110.0\n");
}
