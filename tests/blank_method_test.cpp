#include "test.h"

#include "build_helpers.h"

// Methods in a struct with a blank, `swapped(self) := ...` inside `Pair[T]`, and a method's own condition,
// `total(self) where T: Adds` (docs/design/structs.md); `blankMethod` in every name.

namespace {

const std::string pair = R"(Adds := interface
    (a: ThisType) + (b: ThisType) -> ThisType

Pair[T] := struct
    first: T
    second: T

    swapped(self) := Pair(self.second, self.first)
    total(self) where T: Adds := self.first + self.second
    doubled(self) where T: Adds := Pair(self.total(), self.total())
    firstOr(self, other: T, useOther = false) := if useOther then other else self.first
    setBoth(self: mut, value: T) :=
        self.first = value
        self.second = value
    withOther[U](self, x: U) := (self.first, x)

)";

} // namespace

// One method, each kind of pair its own copy; `T` is what the pair holds.
TEST(blankMethodWorksForEveryKind) {
    const ProgramRun run = buildAndRun("blankMethodKinds", pair + R"(p := Pair(1, 2)
q := Pair(0.5, 2.5)
print(p.swapped(), q.swapped(), Pair(true, false).swapped())
print(p.total(), q.total(), Pair(p, p).swapped().first, Pair[f32](1, 2).total() / 3)
print(p.firstOr(7), p.firstOr(7, useOther = true), q.firstOr(1), Pair(true, false).firstOr(true))
print(p.withOther(true), q.withOther(Pair(1, 2)))
)");
    CHECK_EQUAL(run.output,
                R"(Pair(first = 2, second = 1) Pair(first = 2.5, second = 0.5) Pair(first = false, second = true)
3 3.0 Pair(first = 1, second = 2) 1.0
1 7 0.5 true
(1, true) (0.5, Pair(first = 1, second = 2))
)");
    CHECK_EQUAL(run.exitCode, 0);
}

// A method calls another, changes its pair, and a function taking `p: Pair` calls one; whole numbers stay whole.
TEST(blankMethodCallsAndChanges) {
    const ProgramRun run = buildAndRun("blankMethodChanges", pair + R"(p := Pair(1, 2)
p.setBoth(5)
print(p, p.doubled(), Pair(0.5, 1).doubled().total())
q := Pair(1.5, 2.5)
q.setBoth(3)
print(q, flipped(q), sums(Pair(Pair(1, 2), Pair(3, 4))))

flipped(p: Pair) := p.swapped().first
sums[T: Adds](p: Pair[Pair[T]]) := p.first.total() + p.second.total()
)");
    CHECK_EQUAL(run.output, R"(Pair(first = 5, second = 5) Pair(first = 10, second = 10) 3.0
Pair(first = 3.0, second = 3.0) 3.0 10
)");
}

// A method may use what the struct's own condition asks for, with no `where`.
TEST(blankMethodHasItsStructsCondition) {
    const ProgramRun run = buildAndRun("blankMethodStructCondition", R"(Adds := interface
    (a: ThisType) + (b: ThisType) -> ThisType

Sum[T: Adds] := struct
    left: T
    right: T

    total(self) := self.left + self.right

print(Sum(1, 2).total(), Sum(0.5, 1).total())
)");
    CHECK_EQUAL(run.output, "3 1.5\n");
}
