#include "test.h"

#include "build_helpers.h"

#include <string>

// `xs[i], xs[j] = xs[j], xs[i]`: one `=` changes several places, elements, fields and tuple parts, every one of them
// and every value found with what held before the line (docs/design/tuples.md). Messages:
// tests/messages/check/fail_change_places.car.

TEST(placesOfAListSwap) {
    const ProgramRun run = buildAndRun("changePlacesSwap", R"(xs := [10, 20, 30]
i, j := 0, 2
xs[i], xs[j] = xs[j], xs[i]
print(xs)
j = 0
xs[i], xs[j] = xs[j], xs[i]
print(xs)
xs[0], xs[1], xs[2] = xs[1], xs[2], xs[0]
print(xs)
n := 5
n, xs[last] = xs[last], n
print(n, xs)
grid := [[1.5, 2.5], [3.5, 4.5]]
grid[0][1], grid[1][0] = grid[1][0], grid[0][1]
print(grid)
waiting := [1, 2]
waiting[0], waiting[1] = 4, 2.5
print(waiting)
settled := [1, 2]
settled[0], settled[1] = 2.5, 4
print(settled)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, R"([30, 20, 10]
[30, 20, 10]
[20, 10, 30]
30 [20, 10, 5]
[[1.5, 3.5], [2.5, 4.5]]
[4.0, 2.5]
[2.5, 4.0]
)");
}

// The whole line uses the values from before it, a position too (the user's rule, Dec 14 2026); Python would take the
// new `i`.
TEST(placesUseTheOldPosition) {
    const ProgramRun run = buildAndRun("changePlacesOld", R"(xs := [10, 20, 30]
i := 0
i, xs[i] = 1, 99
print(i, xs)
xs[i], i = i, 2
print(i, xs)
at := (first := 0, second := 1)
at.first, xs[at.first] = 2, 7
print(at.first, xs)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "1 [99, 20, 30]\n2 [99, 1, 30]\n2 [7, 1, 30]\n");
}

TEST(placesInStructsAndTuplesChangeTogether) {
    const ProgramRun run = buildAndRun("changePlacesParts", R"(Ball := struct
    x: f64
    v: f64
    back(self: mut) :=
        self.x, self.v = self.v, self.x
r := (low := 9.5, high := 2.0)
r.low, r.high = r.high, r.low
print(r)
r[0], r[1] = r
print(r)
ball := Ball(1, 2)
ball.x, ball.v = ball.x + ball.v, ball.v - ball.x
print(ball)
ball.back()
print(ball)
balls := [Ball(1, 2), Ball(3, 4)]
balls[0].x, balls[1].v = balls[1].v, balls[0].x
print(balls)
balls[0], ball = ball, balls[0]
print(balls, ball)
for b in mut balls do
    b.x, b.v = b.v, b.x
print(balls)
first := mut balls[0]
first.x, balls[1].x = 7, 8
print(balls)
pair := (1, (2.5, 3.5))
(ball.x, _), ball.v = pair[1], 6
print(ball)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, R"((low := 2.0, high := 9.5)
(low := 2.0, high := 9.5)
Ball(x = 3.0, v = 1.0)
Ball(x = 1.0, v = 3.0)
[Ball(x = 4.0, v = 2.0), Ball(x = 3.0, v = 1.0)]
[Ball(x = 1.0, v = 3.0), Ball(x = 3.0, v = 1.0)] Ball(x = 4.0, v = 2.0)
[Ball(x = 3.0, v = 1.0), Ball(x = 1.0, v = 3.0)]
[Ball(x = 7.0, v = 1.0), Ball(x = 8.0, v = 3.0)]
Ball(x = 2.5, v = 6.0)
)");
}

// A large struct is read where it lies, so a swap must copy it before its place is written over.
TEST(placesHoldingLargeStructsSwap) {
    const std::string output = outputAtEveryLimit("changePlacesLarge", R"(Row := struct
    a: f64
    b: f64
    c: f64
    d: f64
    e: f64
    f: f64
row(n: f64) := Row(n, n, n, n, n, n)
rows := [row(1), row(2), row(3)]
rows[0], rows[2] = rows[2], rows[0]
print(rows[0].a, rows[1].f, rows[2].f)
other := row(4)
rows[1], other = other, rows[1]
print(rows[1].f, other.f)
)");
    CHECK_EQUAL(output, "3.0 2.0 1.0\n4.0 2.0\n");
}

// Two positions that turn out to be one element: the last value stays, as of two lines.
TEST(placesThatMeetKeepTheLastValue) {
    const ProgramRun run = buildAndRun("changePlacesMeet", R"(xs := [1, 2]
i, j := 1, 1
xs[i], xs[j] = 5, 6
print(xs)
)");
    CHECK_EQUAL(run.output, "[1, 6]\n");
}

// No place is written before every position is known to be in range.
TEST(aPlaceOutOfRangeStopsTheProgram) {
    const ProgramRun run = buildAndRun("changePlacesRange", R"(xs := [1, 2]
i := 2
xs[0], xs[i] = 5, 6
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK(run.errors.starts_with(runtimeError("index 2 is out of range for a list of length 2", 3, 10)));
}

// A struct's check runs once the line is done, so a swap may pass through what it forbids.
TEST(changedPlacesAreCheckedAfterTheLine) {
    const std::string start = R"(Span := struct
    low: f64
    high: f64
    check low <= high
spans := [Span(1, 2)]
s := Span(3, 4)
)";
    const ProgramRun fine = buildAndRun("changePlacesChecked", start + R"(spans[0].low, spans[0].high = 5, 6
s.low, s.high = 7, 8
print(spans, s)
)");
    CHECK_EQUAL(fine.errors, "");
    CHECK_EQUAL(fine.output, "[Span(low = 5.0, high = 6.0)] Span(low = 7.0, high = 8.0)\n");
    const ProgramRun broken = buildAndRun("changePlacesBroken", start + "spans[0].low, s.low = 9, 1\n");
    CHECK_EQUAL(broken.exitCode, runtimeErrorExitCode);
}
