#include "test.h"

#include "build_helpers.h"

// Ranges, an interval and a step (docs/design/intervals.md): kept, passed, returned, looped over and tested with
// `in`, built and run.

TEST(aRangeIsAValue) {
    const ProgramRun run = buildAndRun("rangeValues", R"(r := 0 .. 10 by 3
for i in r do
    print(i)
evens(n: i64) -> Range[i64] := 0 .. n by 2
for i in evens(5) do
    print(i)
count(box: Range[i64]) -> i64 :=
    total := 0
    for i in box do
        total += 1
    return total
print(count(1 .. 100 by 10))
print(count(1 .. 0 by 1))
)",
                                       {"empty-range: this range is empty"});
    CHECK_EQUAL(run.output, "0\n3\n6\n9\n0\n2\n4\n10\n0\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// A range's points are start + k·step between its ends; a `<` leaves its end out, the points still counted from the
// start: `5 <..< 11 by 2` is 7 and 9, never Groovy's 6, 8, 10.
TEST(aRangesPointsInEachForm) {
    const ProgramRun run = buildAndRun("rangeForms", R"(for i in 0 .. 6 by 3 do
    print(i)
for i in 0 <.. 4 by 2 do
    print(i)
for i in 5 <..< 11 by 2 do
    print(i)
for i in 0 ..< 6 by 2 do
    print(i)
for i in 0 ..< 7 by 3 do
    print(i)
open := 0 <..< 6 by 3
for i in open do
    print(i)
)");
    CHECK_EQUAL(run.output, "0\n3\n6\n2\n4\n7\n9\n0\n2\n4\n0\n3\n6\n3\n");
}

// A negative step counts down, the ends then reading "from" and "to"; a start past the end, either way, is empty.
TEST(aNegativeStepCountsDown) {
    const ProgramRun run = buildAndRun("rangeDown", R"(for i in 10 .. 0 by -4 do
    print(i)
for i in 3 <.. 0 by -1 do
    print(i)
for i in 3 ..< 0 by -1 do
    print(i)
for i in 0 .. 3 by -1 do
    print(100)
for i in 3 .. 0 by 1 do
    print(200)
for i in 5 .. 5 by -1 do
    print(i)
for i in 5 <.. 5 by 1 do
    print(300)
for i in 5 ..< 5 by -1 do
    print(400)
)",
                                       {"empty-range: this range is empty", "empty-range: this range is empty",
                                        "empty-range: this range is empty", "empty-range: this range is empty"});
    CHECK_EQUAL(run.output, "10\n6\n2\n2\n1\n0\n3\n2\n1\n5\n");
}

// The step may be of any whole type, by its true value; the range keeps its ends' type, and its loop never steps past
// the type's largest or smallest, nor overflows working out its last point.
TEST(aStepOfAnyWholeTypeOverEveryType) {
    const ProgramRun run = buildAndRun("rangeTypes", R"(n: u8 = 10
for i in n .. 0 by -5 do
    print(i)
for i in (0 -> u8) .. 255 by 100 do
    print(i)
small: u8 = 250
for i in small .. 255 by 5 do
    print(i)
for i in small .. 255 by 1000 do
    print(i)
s: u8 = 2
for i in 0 .. 5 by s do
    print(i)
top: u64 = 18446744073709551615
for i in top .. top - 4 by -2 do
    print(i)
bottom: i64 = -9223372036854775807 - 1
largest: i64 = 9223372036854775807
for i in bottom .. largest by largest do
    print(i)
big: u64 = 18446744073709551615
for i in bottom .. largest by big do
    print(i)
for i in largest .. bottom by bottom do
    print(i)
low: i8 = -128
for i in low <.. 127 by 127 do
    print(i)
)");
    CHECK_EQUAL(run.output, textLines({"10",
                                       "5",
                                       "0",
                                       "0",
                                       "100",
                                       "200",
                                       "250",
                                       "255",
                                       "250",
                                       "0",
                                       "2",
                                       "4",
                                       "18446744073709551615",
                                       "18446744073709551613",
                                       "18446744073709551611",
                                       "-9223372036854775808",
                                       "-1",
                                       "9223372036854775806",
                                       "-9223372036854775808",
                                       "9223372036854775807",
                                       "9223372036854775807",
                                       "-1",
                                       "-1",
                                       "126"}));
    CHECK_EQUAL(run.exitCode, 0);
}

// `in` a range tests its points, by true value: 4.0 is a point of `0 .. 10 by 2`, 4.5 and 3 aren't.
TEST(inTestsARangesPoints) {
    const ProgramRun run = buildAndRun("rangeIn", R"(r := 0 .. 10 by 2
if 3 in r then
    print(1)
if 4 in r then
    print(2)
if 4.0 in r then
    print(3)
if 4.5 in r then
    print(4)
if 12 in r then
    print(5)
if -2 in r then
    print(6)
d := 10 .. 0 by -5
if 5 in d then
    print(7)
if 4 in d then
    print(8)
if 5 in 5 <.. 20 by 2 then
    print(9)
if 7 in 5 <.. 20 by 2 then
    print(10)
u: u8 = 200
if u in (0 -> u8) .. 255 by 100 then
    print(11)
if -1 in (0 -> u8) .. 255 by 1 then
    print(12)
big: u64 = 18446744073709551615
if big in 0 .. 10 by 1 then
    print(13)
if nan in 0 .. 10 by 1 then
    print(14)
if 0 in 0 <..< 1 by 1 then
    print(15)
bottom: i64 = -9223372036854775807 - 1
if -1 in bottom .. 9223372036854775807 by 9223372036854775807 then
    print(16)
if 5 in 5 .. 5 by 1000 then
    print(17)
)",
                                       {"empty-range: this range is empty"});
    CHECK_EQUAL(run.output, "2\n3\n7\n10\n11\n16\n17\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// A step that is 0 when the range is made stops the program there (the user's rule, docs/design/intervals.md).
TEST(aStepOfZeroStopsTheProgram) {
    const ProgramRun run = buildAndRun("rangeZeroStep", R"(s := 0
r := 0 .. 10 by s
)");
    CHECK_EQUAL(run.errors, runtimeError("a range's step can't be 0", 2, 14));
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
}
