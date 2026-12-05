#include "test.h"

#include "build_helpers.h"

// Tuples as values (docs/design/functions.md): made, kept, printed, and read by a part's name or written number.

TEST(aTuplePrintsItsPartsInBrackets) {
    const ProgramRun run = buildAndRun("tuplePrints", R"(print((1, 2.5))
pair := (-3, 4)
print(pair)
print((1, (2.5, 3)))
)");
    CHECK_EQUAL(run.output, "(1, 2.5)\n(-3, 4)\n(1, (2.5, 3))\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// Names are written and printed with `:=`, so what is printed can be pasted back.
TEST(aNamedTuplePrintsItsNames) {
    const ProgramRun run = buildAndRun("tupleNames", R"(r := (low := 2.0, high := 9.5)
print(r)
print((x := 1, y := (a := 2, b := 3)))
)");
    CHECK_EQUAL(run.output, "(low := 2.0, high := 9.5)\n(x := 1, y := (a := 2, b := 3))\n");
}

TEST(aTuplesPartIsReadByItsNameOrItsWrittenNumber) {
    const ProgramRun run = buildAndRun("tupleParts", R"(r := (low := 2.0, high := 9.5)
print(r.high - r.low)
print(r[0])
pair := (7, (8, 9.5))
print(pair[1][1])
print(pair[0] + pair[1][0])
const second := 1
print(pair[second][0])
)");
    CHECK_EQUAL(run.output, "7.5\n2.0\n9.5\n15\n8\n");
}

// Every part keeps its own type: an f32's digits, a u8's range, true or false from a comparison.
TEST(aTuplesPartsKeepTheirTypes) {
    const ProgramRun run = buildAndRun("tupleTypes", R"(small: u8 = 255
third: f32 = 1 / 3
t := (small, third, 1 < 2, 0 .. 3)
print(t[0])
print(t[1])
if t[2]:
    print(1)
for i in t[3]:
    print(i)
)");
    CHECK_EQUAL(run.output, "255\n0.33333334\n1\n0\n1\n2\n3\n");
}

// A variable holding a tuple takes another of the same shape; each part's value is its own.
TEST(aTupleVariableChangesWhole) {
    const ProgramRun run = buildAndRun("tupleChanges", R"(r := (1, 2.5)
r = (3, 4.5)
print(r)
s := r
r = (5, 6.5)
print(s)
total := 0
for i in 0 ..< 3:
    p := (i, i * 2)
    total += p[0] + p[1]
print(total)
)");
    CHECK_EQUAL(run.output, "(3, 4.5)\n(3, 4.5)\n9\n");
}
