#include "test.h"

#include "build_helpers.h"

// Intervals as values (docs/design/intervals.md): kept, passed, returned and looped over, built and run.

TEST(anIntervalIsAValue) {
    const ProgramRun run = buildAndRun("intervalValues", R"(r := 1 .. 3
for i in r:
    print(i)
r = 7 .. 7
for i in r:
    print(i)
first(box: Interval[i64]) -> i64 :=
    for i in box:
        return i
    return -1
print(first(5 ..< 9))
print(first(5 ..< 5))
upTo(n: i64) -> Interval[i64] := 0 ..< n
for i in upTo(2):
    print(i)
)");
    CHECK_EQUAL(run.output, "1\n2\n3\n7\n5\n-1\n0\n1\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// All four of maths' intervals, written in place and kept in a variable.
TEST(aLoopTakesTheWholeNumbersInsideEachForm) {
    const ProgramRun run = buildAndRun("intervalForms", R"(for i in 0 .. 2:
    print(i)
for i in 0 ..< 2:
    print(i)
for i in 0 <.. 2:
    print(i)
for i in 0 <..< 2:
    print(i)
open := 0 <..< 3
for i in open:
    print(i)
for i in 3 <..< 4:
    print(i)
)");
    CHECK_EQUAL(run.output, "0\n1\n2\n0\n1\n1\n2\n1\n1\n2\n");
}

// An interval's whole numbers in its own type, up to the type's largest and down to its smallest, never stepping past.
TEST(aLoopRunsInTheIntervalsTypeToItsEnds) {
    const ProgramRun run = buildAndRun("intervalTypes", R"(small: u8 = 254
for i in small .. 255:
    print(i)
low: i8 = -127
for i in -128 .. low:
    print(i)
top: u64 = 18446744073709551615
for i in top <.. top:
    print(i)
for i in top - 1 <.. top:
    print(i)
bottom: i64 = -9223372036854775807 - 1
for i in bottom ..< bottom:
    print(i)
for i in bottom <..< bottom + 2:
    print(i)
width: u16 = 3
for i in 0 ..< width:
    print(i)
middle: i32 = 0
for i in middle - 1 .. middle:
    print(i)
)");
    CHECK_EQUAL(run.output, "254\n255\n-128\n-127\n18446744073709551615\n-9223372036854775807\n0\n1\n2\n-1\n0\n");
    CHECK_EQUAL(run.exitCode, 0);
}
