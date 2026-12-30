#include "test.h"

#include "build_helpers.h"

// Intervals as values (docs/design/intervals.md): kept, passed, returned and looped over, built and run.

TEST(anIntervalIsAValue) {
    const ProgramRun run = buildAndRun("intervalValues", R"(r := 1 .. 3
for i in r do
    print(i)
r = 7 .. 7
for i in r do
    print(i)
first(box: Interval[i64]) -> i64 :=
    for i in box do
        return i
    return -1
print(first(5 ..< 9))
print(first(5 ..< 5))
upTo(n: i64) -> Interval[i64] := 0 ..< n
for i in upTo(2) do
    print(i)
)",
                                       {"empty-interval: this interval is empty"});
    CHECK_EQUAL(run.output, "1\n2\n3\n7\n5\n-1\n0\n1\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// All four of maths' intervals, written in place and kept in a variable.
TEST(aLoopTakesTheWholeNumbersInsideEachForm) {
    const ProgramRun run =
        buildAndRun("intervalForms", R"(for i in 0 .. 2 do
    print(i)
for i in 0 ..< 2 do
    print(i)
for i in 0 <.. 2 do
    print(i)
for i in 0 <..< 2 do
    print(i)
open := 0 <..< 3
for i in open do
    print(i)
for i in 3 <..< 4 do
    print(i)
)",
                    {"empty-interval: no whole number lies between this interval's ends, so the loop never runs"});
    CHECK_EQUAL(run.output, "0\n1\n2\n0\n1\n1\n2\n1\n1\n2\n");
}

// An interval's whole numbers in its own type, up to the type's largest and down to its smallest, never stepping past.
TEST(aLoopRunsInTheIntervalsTypeToItsEnds) {
    const ProgramRun run = buildAndRun("intervalTypes", R"(small: u8 = 254
for i in small .. 255 do
    print(i)
low: i8 = -127
for i in -128 .. low do
    print(i)
top: u64 = 18446744073709551615
for i in top <.. top do
    print(i)
for i in top - 1 <.. top do
    print(i)
bottom: i64 = -9223372036854775807 - 1
for i in bottom ..< bottom do
    print(i)
for i in bottom <..< bottom + 2 do
    print(i)
width: u16 = 3
for i in 0 ..< width do
    print(i)
middle: i32 = 0
for i in middle - 1 .. middle do
    print(i)
)");
    CHECK_EQUAL(run.output, "254\n255\n-128\n-127\n18446744073709551615\n-9223372036854775807\n0\n1\n2\n-1\n0\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// `in` against an interval is two comparisons by true value, a `<` beside an end making it strict
// (docs/design/intervals.md): a number of any type against ends of any type; `nan` is never inside.
TEST(inTestsANumberAgainstAnInterval) {
    const ProgramRun run = buildAndRun("intervalIn", R"(r := 0 <.. 10
if 0 in r then
    print(1)
if 10 in r then
    print(2)
if 0.5 in r then
    print(3)
if 10.5 in r then
    print(4)
small: u8 = 200
if small in 0 ..< 300 then
    print(5)
x := -1
if x in 0 .. 255 then
    print(6)
big: u64 = 18446744073709551615
if big in -1 .. 1 then
    print(7)
if -1 in 0 ..< big then
    print(8)
if nan in 0.0 .. 1.0 then
    print(9)
inside(box: Interval[f64]) -> i64 :=
    total := 0
    for i in 0 .. 10 do
        if i in box then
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
for i in top do
    print(i)
const top8 := 127
signed: Interval[i8] = 126 <.. top8
for i in signed do
    print(i)
holds(box: Interval[f32]) -> bool := 1.5 in box
print(holds(1.0 .. 2.0))
print(holds(1 .. 2))
print(holds(0 <..< 1.5))
edge() -> Interval[u16] := 65535 .. 65535
for i in edge() do
    print(i)
pick(n: u8, wide: bool) :=
    if wide then
        return 254 .. 255
    return n .. n
for i in pick(7, false) do
    print(i)
for i in pick(7, true) do
    print(i)
pair: (box: Interval[u8], n: i64) = (box := 1 .. 2, n := 9)
for i in pair.box do
    print(i)
for i in 0 .. 4 by 2 do
    print(i)
)");
    CHECK_EQUAL(run.output, "254\n255\n127\ntrue\ntrue\nfalse\n65535\n7\n254\n255\n1\n2\n0\n2\n4\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// `x.start` and `x.end` are the ends as written, a left-out one too (the user's choice, docs/design/intervals.md).
TEST(anIntervalsEndsAreRead) {
    const ProgramRun run = buildAndRun("intervalEnds", R"(x := -1.5 .. 1.5
print(x.start)
print(x.end)
print(x.end - x.start)
print((0 ..< 5).end)
print((0 <.. 5).start)
n := 7
open := n <..< n + 1
print(open.start)
print(open.end)
print((n .. 2).start)
print((-2 .. 3.5).start)
)");
    CHECK_EQUAL(run.output, "-1.5\n1.5\n3.0\n5\n0\n7\n8\n7\n-2.0\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// Each end in its interval's own type, to the type's edges.
TEST(anIntervalsEndsKeepTheirType) {
    const ProgramRun run = buildAndRun("intervalEndTypes", R"(bytes: Interval[u8] = 3 .. 255
low: u8 = bytes.start
print(low)
print(bytes.end)
signed: Interval[i8] = -128 .. 127
print(signed.start)
wide: Interval[u64] = 1 .. 18446744073709551615
print(wide.end)
halves: Interval[f32] = 0.1 .. 2
print(halves.start)
print(halves.end)
)");
    CHECK_EQUAL(run.output, "3\n255\n-128\n18446744073709551615\n0.1\n2.0\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// Wherever an interval may be: an input with its type or without, a field, a tuple's part, an element's field, given
// back, picked by an `if`; and worked out for a const.
TEST(anIntervalsEndsAreReadWhereverItIs) {
    const ProgramRun run = buildAndRun("intervalEndPlaces", R"(View := struct
    x: Interval[f64]
    y: Interval[f64] = -1 .. 1
    height(self) := self.y.end - self.y.start
width(x) := x.end - x.start
typed(x: Interval[i64]) -> i64 := x.end - x.start
upTo(n: i64) := 0 ..< n
print(width(0.5 .. 2.0))
print(width(3 .. 10))
print(typed(3 .. 10))
print(upTo(6).end)
view := View(x = -3 .. 5)
print(view.x.end - view.x.start)
print(view.height())
print(View(2 .. 3).x.start)
views := [view, View(x = 7 .. 9)]
print(views[1].x.start)
pair := (box := 1 .. 2, n := 9)
print(pair.box.end)
c := view.x.end > 0
print((if c then (1 .. 2) else (3 .. 4)).start)
picked := if c then view.x else view.y
print(picked.start)
const span := (0.5 .. 2.0).end - 0.5
print(span)
for i in typed(0 .. 2) .. upTo(4).end do
    print(i)
)");
    CHECK_EQUAL(run.output, "1.5\n7\n7\n6\n8.0\n2.0\n2.0\n7.0\n2\n1\n-3.0\n1.5\n2\n3\n4\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// An end read before a call on its line changes the interval is the old one, and an interval may be made from itself.
TEST(anIntervalsEndIsReadWhereTheLineSaysIt) {
    const ProgramRun run = buildAndRun("intervalEndChanged", R"(widen(mut x: Interval[i64]) -> i64 :=
    x = x.start - 1 .. x.end + 1
    return x.end
x := 0 .. 10
print(x.end * 100 + widen(x))
print(x.start)
old := x.end
x = x.start .. 50
print(old)
print(x.end)
)");
    CHECK_EQUAL(run.output, "1011\n-1\n11\n50\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// Cases a reader of the rule alone thought of (docs/research/BLIND_READER.md): each end worked out once, a struct with
// a `start` and an `end` of its own in the same function, an `if` over two forms, and a method moving its interval.
TEST(anIntervalsEndsMeetTheOtherRules) {
    const ProgramRun run = buildAndRun("intervalEndMeetings", R"(Trip := struct
    start: i64
    end: i64
View := struct
    x: Interval[f64]
    shift(mut self, d: f64) :=
        self.x = self.x.start + d .. self.x.end + d
noisy(n: i64) -> i64 :=
    print(n)
    return n * 10
width(x) := x.end - x.start
print((noisy(1) .. noisy(2)).end)
print(width(Trip(10, 25)), width(10 .. 12))
c := false
picked := if c then (0 .. 5) else (2 <..< 8)
print(picked.start, picked.end, 8 in picked)
view := View(0 .. 2)
view.shift(1.5)
print(view.x.start, view.x.end)
capped(x: Interval[i64], top: i64 = x.end) := top - x.start
print(capped(2 .. 10), capped(2 .. 10, 5))
)");
    CHECK_EQUAL(run.output, "1\n2\n20\n15 2\n2 8 false\n1.5 3.5\n8 3\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}
