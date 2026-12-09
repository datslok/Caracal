#include "test.h"

#include "build_helpers.h"

// Operators on a struct with a blank, `[T: Adds](a: Pair[T]) + (b: Pair[T]) := ...` (docs/design/structs.md);
// `blankOperator` in every name.

namespace {

const std::string pair = R"(Adds := interface
    (a: ThisType) + (b: ThisType) -> ThisType
Times := interface
    (a: ThisType) * (b: ThisType) -> ThisType
Negates := interface
    -(a: ThisType) -> ThisType

Pair[T] := struct
    first: T
    second: T

)";

} // namespace

// One definition, each kind of pair its own copy; used above it, its return type left out.
TEST(blankOperatorWorksForEveryKind) {
    const ProgramRun run = buildAndRun("blankOperatorKinds", pair + R"(p := Pair(1, 2)
q := Pair(0.5, 2.5)
print(p + Pair(3, 4), q + q, Pair(1.5, 2) + Pair(3, 4), Pair[f32](1, 2) + Pair(0.5, 0.5))
print(p * 3, q * 2, -p, -q)
p += Pair(10, 20)
q *= 4
print(p, q)

[T: Adds](a: Pair[T]) + (b: Pair[T]) := Pair(a.first + b.first, a.second + b.second)
[T](p: Pair[T]) * (k: T) where T: Times := Pair(p.first * k, p.second * k)
[T: Negates] -(p: Pair[T]) -> Pair[T] := Pair(-p.first, -p.second)
)");
    CHECK_EQUAL(
        run.output,
        R"(Pair(first = 4, second = 6) Pair(first = 1.0, second = 5.0) Pair(first = 4.5, second = 6.0) Pair(first = 1.5, second = 2.5)
Pair(first = 3, second = 6) Pair(first = 1.0, second = 5.0) Pair(first = -1, second = -2) Pair(first = -0.5, second = -2.5)
Pair(first = 11, second = 22) Pair(first = 2.0, second = 10.0)
)");
    CHECK_EQUAL(run.exitCode, 0);
}

// A generic function uses it on its own `Pair[T]`, asking for what the operator asks; a pair of pairs adds too.
TEST(blankOperatorInsideGenericFunctions) {
    const ProgramRun run =
        buildAndRun("blankOperatorGeneric",
                    pair + R"([T: Adds](a: Pair[T]) + (b: Pair[T]) := Pair(a.first + b.first, a.second + b.second)
twice[T: Adds](p: Pair[T]) := p + p

print(twice(Pair(1, 2)), twice(Pair(0.25, 0.5)))
nested := Pair(Pair(1, 2), Pair(3, 4))
print(nested + nested)
)");
    CHECK_EQUAL(run.output, R"(Pair(first = 2, second = 4) Pair(first = 0.5, second = 1.0)
Pair(first = Pair(first = 2, second = 4), second = Pair(first = 6, second = 8))
)");
}

// `==` and `<` by hand on a struct with a blank: `!=`, `>` and `<=` follow, as for any struct.
TEST(blankOperatorComparisons) {
    const ProgramRun run = buildAndRun("blankOperatorCompare", pair + R"(Equals := interface
    (a: ThisType) == (b: ThisType) -> bool

[T: Equals](a: Pair[T]) == (b: Pair[T]) := a.first == b.first
[T: Ordered](a: Pair[T]) < (b: Pair[T]) := a.first < b.first

print(Pair(1, 2) == Pair(1, 5), Pair(1, 2) != Pair(2, 2), Pair(0.5, 1) < Pair(1.5, 0))
print(Pair(3, 0) > Pair(1, 9), Pair(1, 2) <= Pair(1, 0))
)");
    CHECK_EQUAL(run.output, "true true true\ntrue true\n");
}
