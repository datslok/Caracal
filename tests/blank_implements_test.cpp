#include "test.h"

#include "build_helpers.h"

// `implements` in a struct with a blank: a promise for every kind, or with a `where`, for the kinds meeting it
// (docs/design/structs.md); `blankImplements` in every name.

namespace {

const std::string pair = R"(Adds := interface
    (a: ThisType) + (b: ThisType) -> ThisType

Swaps := interface
    swapped(self) -> ThisType

Pair[T] := struct
    implements Swaps
    implements Adds where T: Adds
    first: T
    second: T

    swapped(self) := Pair(self.second, self.first)

[T: Adds](a: Pair[T]) + (b: Pair[T]) := Pair(a.first + b.first, a.second + b.second)

twice[T: Adds](x: T) := x + x
flip(s: Swaps) := s.swapped()

)";

} // namespace

// The promises hold: pairs of numbers add, pairs of anything swap, a pair of pairs adds too.
TEST(blankImplementsPromisesHold) {
    const ProgramRun run = buildAndRun("blankImplementsHold", pair + R"(print(twice(Pair(1, 2)), twice(Pair(0.5, 1.5)))
print(flip(Pair(true, false)), twice(Pair(Pair(1, 2), Pair(3, 4))).second)
)");
    CHECK_EQUAL(run.output, R"(Pair(first = 2, second = 4) Pair(first = 1.0, second = 3.0)
Pair(first = false, second = true) Pair(first = 6, second = 8)
)");
    CHECK_EQUAL(run.exitCode, 0);
}

// A struct whose blank has a condition of its own promises with it, no `where` needed.
TEST(blankImplementsWithStructCondition) {
    const ProgramRun run = buildAndRun("blankImplementsStructCondition", R"(Adds := interface
    (a: ThisType) + (b: ThisType) -> ThisType

Sum[T: Adds] := struct
    implements Adds
    x: T

[T: Adds](a: Sum[T]) + (b: Sum[T]) := Sum(a.x + b.x)

print(Sum(1) + Sum(2))
)");
    CHECK_EQUAL(run.output, "Sum(x = 3)\n");
    CHECK_EQUAL(run.exitCode, 0);
}
