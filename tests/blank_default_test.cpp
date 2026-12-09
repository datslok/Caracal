#include "test.h"

#include "build_helpers.h"

// A default of a blank's type, `value: T = 0` (docs/design/functions.md): it works for every `T`, and gives `T` when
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
