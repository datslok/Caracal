#include "test.h"

#include "build_helpers.h"

#include <algorithm>
#include <string>
#include <tuple>
#include <vector>

// A read, then a change later on the line, to a place of the same list only their positions keep apart
// (docs/design/parameters.md): compared as the program runs, as two arguments of one call are. Messages while
// compiling: tests/messages/check/fail_list_parameters.car.

namespace {

const std::string functions = R"(grow(mut row: List[f64]) -> i64 :=
    row.append(1.0)
    return row.len()
outer(row: List[f64], n: i64) := print(row, n)
bump(mut x: f64) -> f64 :=
    x += 1.0
    return x
sum(part: List[f64], x: f64) := print(part, x)
grid := [[1.0], [2.0]]
other := [1.0, 2.0, 3.0]
)";

} // namespace

// A row read, then another row changed: a look, a number looked up, an assignment's target, in a loop and an `if`; a
// window read, then an element outside it changed.
TEST(aReadThenAChangeElsewhereInItsListRuns) {
    CHECK_EQUAL(outputAtEveryLimit("readThenChangeApart", functions + R"(i := 1
outer(grid[0], grow(grid[i]))
grid[0][0] = 1.0 * grow(grid[i])
k := 0
grid[0][0], k = 5.0, grow(grid[i])
for m in 1 ..< grid.len() do outer(grid[0], grow(grid[m]))
if i > 0 then outer(grid[0], grow(grid[i]))
print(grid, k)
part := other[0 .. 1]
j := 2
sum(part, bump(other[j]))
print(other)
)"),
                R"([1.0] 2
[5.0] 5
[5.0] 6
[[5.0], [2.0, 1.0, 1.0, 1.0, 1.0, 1.0]] 4
[1.0, 2.0] 4.0
[1.0, 2.0, 4.0]
)");
}

// A window changed can't change size, as a function growing one is refused (intervals.md): a look at a row, a row
// changed, or a number changed beside it, all named first, still run (found by the every-use table), and so does its
// list indexed after the call.
TEST(aWindowChangedBesideALookARowOrANumberRuns) {
    CHECK_EQUAL(
        outputAtEveryLimit("windowChangedBeside", functions + R"(writeRows(mut rows: slice List[List[f64]]) -> i64 :=
    rows[0][0] += 1.0
    return rows.len()
writeFirst(mut xs: slice List[f64]) -> i64 :=
    xs[0] += 1.0
    return xs.len()
add(mut row: List[f64], n: i64) := row.append(n * 1.0)
addTo(mut x: f64, n: i64) := x += n * 1.0
row := mut grid[0]
print(writeRows(grid[0 .. 1]) * 10 + row.len(), row)
add(grid[1], writeRows(grid[0 .. 1]))
addTo(other[1], writeFirst(other[0 .. 1]))
print(other[writeFirst(other[0 .. 1])], grid[writeRows(grid[0 .. 1]) - 1])
print(grid, other)
)"),
        R"(21 [2.0]
3.0 [2.0, 2.0]
[[4.0], [2.0, 2.0]] [3.0, 4.0, 3.0]
)");
}

// The targets of an earlier `a, b = ...` line are kept until the next such line, but are nothing a later call
// compares (random program 1730236 made broken LLVM code).
TEST(aReadThenAChangeSkipsAnEarlierLinesTargets) {
    CHECK_EQUAL(outputAtEveryLimit("readThenChangeEarlierTargets", R"(take(mut xs: List[i64], mut n: i64) :=
    n = 0
f(n: i64) :=
    g := [[n, 2], [3]]
    h := [[4], [5]]
    if h.len() > 1 then
        g[1], h[0] = h[0], g[1]
    if h.len() > 1 then
        at := 1
        row := mut h[at]
        take(row, h[0][0])
    return h
print(f(1))
)"),
                "[[0], [5]]\n");
}

// Through a function value, as in a direct call: a number and a copy are read before the change, a list changed first
// is read after it, and rows only their positions keep apart are compared as the program runs. Refused ones:
// tests/messages/check/fail_changed_before_function_value.car.
TEST(aReadThenAChangeThroughAFunctionValue) {
    const std::string through = functions + R"(first(row: List[f64], n: i64) -> f64 := row[0] + n
size(n: i64, row: List[f64]) -> i64 := n * 10 + row.len()
twice(x: f64, n: i64) -> f64 := x * 2 + n
put(mut row: List[f64], n: i64) -> f64 :=
    row[0] = 7.0 + n
    return row[0]
number(f: (f64, i64) -> f64, mut xs: List[f64]) -> f64 := f(xs[0], grow(xs))
copied(f: (List[f64], i64) -> f64, mut xs: List[f64]) -> f64 := f(xs.copy(), grow(xs))
after(f: (i64, List[f64]) -> i64, mut xs: List[f64]) -> i64 := f(grow(xs), xs)
changed(f: (mut List[f64], i64) -> f64, mut xs: List[f64]) -> f64 := f(xs, grow(xs))
rows(f: (List[f64], i64) -> f64, mut g: List[List[f64]], i: i64) -> f64 := f(g[0], grow(g[i]))
)";
    CHECK_EQUAL(outputAtEveryLimit("readThenChangeValue", through + R"(print(number(twice, other))
print(copied(first, other))
print(after(size, other))
print(changed(put, other))
print(rows(first, grid, 1))
print(other, grid)
)"),
                R"(6.0
6.0
66
14.0
3.0
[14.0, 2.0, 3.0, 1.0, 1.0, 1.0, 1.0] [[1.0], [2.0, 1.0]]
)");
    const ProgramRun met = buildAndRun("readThenChangeValueMeet", through + "print(rows(first, grid, 0))\n");
    CHECK_EQUAL(met.output, "");
    CHECK_EQUAL(met.exitCode, runtimeErrorExitCode);
    CHECK(met.errors.find("this changes `g[i]` after `g[0]` was read") != std::string::npos);
}

// The same place read, then changed: the program stops before the change, saying where they met.
TEST(aReadThenAChangeOfTheSamePlaceStops) {
    const std::string read = "after `grid[0]` was read, earlier on the same line";
    const std::string lookedUp = "after `grid[0][0]` was looked up, earlier on this line";
    const std::string window = "after `part` was read, earlier on the same line";
    const std::vector<std::tuple<std::string, std::string, int>> cases = {
        {"outer(grid[0], grow(grid[i]))", "this changes `grid[i]` " + read + "; here both are `grid[0]`", 21},
        {"grid[0][0] = 1.0 * grow(grid[i])",
         "this may change the size of `grid[i]` " + lookedUp + "; here `grid[0][0]` is part of `grid[i]`", 25},
        {"part := other[0 .. 1]\nj := 1\nsum(part, bump(other[j]))",
         "this changes `other[j]` " + window + "; here `other[j]` is part of `part`", 16},
    };
    int number = 0;
    for (const auto& [lines, message, column] : cases) {
        const ProgramRun run =
            buildAndRun("readThenChangeMeet" + std::to_string(number++), functions + "i := 0\n" + lines + "\n");
        CHECK_EQUAL(run.output, "");
        CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
        const int line = 12 + static_cast<int>(std::ranges::count(lines, '\n'));
        CHECK(run.errors.starts_with(runtimeError(message, line, column)));
    }
}
