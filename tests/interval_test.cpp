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
)",
                                       {"empty-interval: this interval is empty"});
    CHECK_EQUAL(run.output, "1\n2\n3\n7\n5\n-1\n0\n1\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// All four of maths' intervals, written in place and kept in a variable.
TEST(aLoopTakesTheWholeNumbersInsideEachForm) {
    const ProgramRun run =
        buildAndRun("intervalForms", R"(for i in 0 .. 2:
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
)",
                    {"empty-interval: no whole number lies between this interval's ends, so the loop never runs"});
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

// `in` against an interval is two comparisons by true value, a `<` beside an end making it strict
// (docs/design/intervals.md): a number of any type against ends of any type; `nan` is never inside.
TEST(inTestsANumberAgainstAnInterval) {
    const ProgramRun run = buildAndRun("intervalIn", R"(r := 0 <.. 10
if 0 in r:
    print(1)
if 10 in r:
    print(2)
if 0.5 in r:
    print(3)
if 10.5 in r:
    print(4)
small: u8 = 200
if small in 0 ..< 300:
    print(5)
x := -1
if x in 0 .. 255:
    print(6)
big: u64 = 18446744073709551615
if big in -1 .. 1:
    print(7)
if -1 in 0 ..< big:
    print(8)
if nan in 0.0 .. 1.0:
    print(9)
inside(box: Interval[f64]) -> i64 :=
    total := 0
    for i in 0 .. 10:
        if i in box:
            total += 1
    return total
print(inside(2.5 <.. 5.0))
print(inside(2.0 <.. 5.0))
print(inside(2.0 .. 5.0))
print(inside(2.0 ..< 2.0))
)",
                                       {"empty-interval: this interval is empty"});
    CHECK_EQUAL(run.output, "2\n3\n5\n3\n3\n4\n0\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// An interval of two written ends takes the type it meets, as a written number does (docs/design/intervals.md): in a
// variable, an argument, a return, a tuple's part; a whole end may meet a decimal type, and a range is made from it.
TEST(anIntervalOfWrittenEndsTakesTheTypeItMeets) {
    const ProgramRun run = buildAndRun("writtenIntervalTypes", R"(top: Interval[u8] = 254 .. 255
for i in top:
    print(i)
const last := 127
signed: Interval[i8] = 126 <.. last
for i in signed:
    print(i)
holds(box: Interval[f32]) -> bool := 1.5 in box
print(holds(1.0 .. 2.0))
print(holds(1 .. 2))
print(holds(0 <..< 1.5))
edge() -> Interval[u16] := 65535 .. 65535
for i in edge():
    print(i)
pick(n: u8, wide: bool) :=
    if wide:
        return 254 .. 255
    return n .. n
for i in pick(7, false):
    print(i)
for i in pick(7, true):
    print(i)
pair: (box: Interval[u8], n: i64) = (box := 1 .. 2, n := 9)
for i in pair.box:
    print(i)
for i in 0 .. 4 by 2:
    print(i)
)");
    CHECK_EQUAL(run.output, "254\n255\n127\ntrue\ntrue\nfalse\n65535\n7\n254\n255\n1\n2\n0\n2\n4\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}
