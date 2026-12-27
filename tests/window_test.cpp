#include "test.h"

#include "build_helpers.h"

#include <algorithm>
#include <format>
#include <string>
#include <tuple>
#include <vector>

// Windows into a list, `u[1 .. 3]` (docs/design/intervals.md, memory.md): no number copied, read where they lie. Every
// program runs on a checked heap, which finds a list freed twice or read after it was freed. Messages:
// tests/messages/check/fail_windows.car and tests/messages/parse/fail_windows.car.

// Each of maths' four intervals, an end left out, `last` inside; printed, measured, indexed and looped over.
TEST(aWindowReadsPartOfAList) {
    CHECK_EQUAL(outputAtEveryLimit("windowReads", R"(u := [10, 20, 30, 40, 50]
print(u[1 .. 3], u[1 .. last], u[1 .. last - 1])
print(u[2 ..], u[.. 1], u[..])
print(u[0 ..< 2], u[0 <.. 2], u[0 <..< 3], u[..< 2], u[3 <..])
part := u[1 .. 3]
print(part.len(), part[0], part[last])
for x in part do print(x)
print(part[1 ..], u[1 .. 3][0])
)"),
                R"([20, 30, 40] [20, 30, 40, 50] [20, 30, 40]
[30, 40, 50] [10, 20] [10, 20, 30, 40, 50]
[10, 20] [20, 30] [20, 30] [10, 20] [50]
3 20 40
20
30
40
[30, 40] 20
)");
}

// A live window lies in its list, so a changed element shows through it; one of a list with no name keeps that list
// until the window's last use.
TEST(aWindowShowsItsListsChangedElements) {
    CHECK_EQUAL(outputAtEveryLimit("windowLooks", R"(made() := [1.5, 2.5, 3.5]
u := [10, 20, 30, 40, 50]
part := mut u[1 .. 3]
u[2] = 99
print(part)
fresh := made()[1 ..]
print(fresh, [7, 8, 9][.. 1])
grid := [[1, 2, 3], [4, 5, 6]]
row := grid[1][1 ..]
print(row)
sum(xs: List[i64]) :=
    total := 0
    for x in xs do total += x
    return total
print(sum(u[3 ..]), sum(grid[0][.. 1]))
)"),
                R"([20, 99, 40]
[2.5, 3.5] [7, 8]
[5, 6]
90 3
)");
}

// Ends of any whole type; an empty window anywhere from the start to one past the end (the user's rule, Dec 17 2026).
TEST(anEmptyWindowMayStartOnePastTheEnd) {
    CHECK_EQUAL(outputAtEveryLimit("windowEmpty", R"(u := [10, 20, 30, 40, 50]
n := 0
k := 5
print(u[0 .. n - 1], u[k .. k - 1], u[k ..], u[3 .. n + 2], u[4 .. n + 1], u[k ..].len())
low: u8 = 1
print(u[low .. low + 1])
for x in u[0 ..< n] do print(x)
)"),
                R"([] [] [] [] [] 0
[20, 30]
)");
}

// A window's ends are checked even when it is empty (the user's rule, Dec 17 2026): it starts at most one past the
// end, and ends at -1 at the earliest, one before the first.
TEST(aWindowOutsideItsListStopsTheProgram) {
    const std::vector<std::pair<std::string, std::string>> cases = {
        {"print(u[k + 2 .. k + 1])", "slice 7 .. 6 is out of range for a list of length 5"},
        {"print(u[1 .. k])", "slice 1 .. 5 is out of range for a list of length 5"},
        {"print(u[k - 6 .. 2])", "slice -1 .. 2 is out of range for a list of length 5"},
        {"print(u[0 .. k - 7])", "slice 0 .. -2 is out of range for a list of length 5"},
        {"print(u[k <.. k])", "slice 5 <.. 5 is out of range for a list of length 5"},
        {"print(u[0 ..< k + 1])", "slice 0 ..< 6 is out of range for a list of length 5"},
    };
    int number = 0;
    for (const auto& [line, message] : cases) {
        const ProgramRun run = buildAndRun("windowOutside" + std::to_string(number++),
                                           "u := [10, 20, 30, 40, 50]\nk := 5\n" + line + "\n");
        CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
        CHECK(run.errors.starts_with(runtimeError(message, 3, 8)));
    }
    // At the edges of the whole numbers, where one past an end would wrap.
    const std::vector<std::pair<std::string, std::string>> edges = {
        {"0 .. top", "0 .. 18446744073709551615"},   {"top <.. top", "18446744073709551615 <.. 18446744073709551615"},
        {"0 .. most", "0 .. 9223372036854775807"},   {"most <.. most", "9223372036854775807 <.. 9223372036854775807"},
        {"least .. 2", "-9223372036854775808 .. 2"}, {"0 ..< least", "0 ..< -9223372036854775808"},
    };
    for (const auto& [ends, shown] : edges) {
        const ProgramRun run = buildAndRun("windowOutsideEdges", R"(u := [10, 20, 30, 40, 50]
top: u64 = 18446744073709551615
most: i64 = 9223372036854775807
least := -most - 1
print(u[)" + ends + "])\n");
        CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
        CHECK(run.errors.starts_with(runtimeError("slice " + shown + " is out of range for a list of length 5", 5, 8)));
    }
}

// A window has its list's permissions: unnamed it changes the list, named it does with `mut` (the user's rule, Dec 17
// 2026); a window into a window, a loop over one, a row grown through one, a parameter given `mut`.
TEST(aWindowChangesItsList) {
    CHECK_EQUAL(outputAtEveryLimit("windowChanges", R"(u := [10, 20, 30, 40, 50]
u[1 .. 3][0] = 99
u[1 ..][last] += 5
print(u)
part := mut u[1 .. 3]
part[1] = 7
part[2] *= 2
print(u, part)
for x in mut part do x += 1
print(u)
inner := mut part[1 ..]
inner[0] = 0
print(u)
grid := [[1, 2, 3], [4, 5, 6]]
grid[1][1 ..][0] = 50
rows := mut grid[0 ..< 1]
rows[0][0] = 10
rows[0].append(4)
print(grid)
change(mut xs: List[i64]) :=
    xs[1 .. 2][0] = -1
    w := mut xs[..]
    w[0] = -2
change(u)
print(u)
for x in mut u[3 ..] do x = 0
print(u)
P := struct
    x: i64
ps := [P(1), P(2), P(3)]
ps[1 ..][0].x = 20
w := mut ps[1 ..]
p := mut w[1]
p.x = 30
print(ps[1].x, ps[2].x)
)"),
                R"([10, 99, 30, 40, 55]
[10, 99, 7, 80, 55] [99, 7, 80]
[10, 100, 8, 81, 55]
[10, 100, 0, 81, 55]
[[10, 2, 3, 4], [4, 50, 6]]
[-2, -1, 0, 81, 55]
[-2, -1, 0, 0, 0]
20 30
)");
}

// A window goes to a function that changes its numbers as a list does (the user's rule, Dec 17 2026): named with `mut`,
// handed on, given to the function itself, through a default's filler, empty, used after the call, a row's window.
TEST(aWindowGoesToAFunctionThatChangesIt) {
    CHECK_EQUAL(outputAtEveryLimit("windowGiven", R"(double(mut xs: slice List[i64]) :=
    for x in mut xs do x *= 2
twice(mut xs: slice List[i64]) :=
    double(xs)
    double(xs[1 ..])
down(mut xs: slice List[i64], n: i64) :=
    if n > 0 then
        xs[0] -= 1
        down(xs[1 ..], n - 1)
scale(mut xs: slice List[i64], times: i64 = 3) :=
    for x in mut xs do x *= times
u := [1, 2, 3, 4, 5]
double(u[0 .. 2])
k := 1
double(u[2 .. k])
print(u)
part := mut u[1 ..]
twice(part)
print(u)
down(u, 3)
print(u)
scale(u[3 ..])
print(u)
w := mut u[0 .. 1]
double(w)
w[0] = 0
print(u)
grid := [[1, 2], [3, 4, 5]]
double(grid[1][1 ..])
print(grid)
)"),
                R"([2, 4, 6, 4, 5]
[2, 8, 24, 16, 20]
[1, 7, 23, 16, 20]
[1, 7, 23, 48, 60]
[0, 14, 23, 48, 60]
[[1, 2], [3, 8, 10]]
)");
}

// A window an `if` picked changes the list of the side that ran, `mut` on each side (docs/design/memory.md): on one
// line and in a long `if`, two lists, through a loop, a function, a window of it, beside a whole row.
TEST(aWindowAnIfPickedChangesItsList) {
    CHECK_EQUAL(outputAtEveryLimit("windowPicked", R"(double(mut xs: slice List[i64]) :=
    for x in mut xs do x *= 2
show(c: bool) :=
    u := [10, 20, 30, 40, 50]
    v := [1, 2, 3]
    part := if c then mut u[0 .. 1] else mut v[1 ..]
    part[0] = 99
    part[last] += 1
    for x in mut part do x *= 2
    double(part)
    inner := mut part[1 ..]
    inner[0] = 7
    print(u, v)
    if c then
        side := mut u[3 ..]
    else
        side := mut v[.. 0]
    side[0] = -1
    print(u, v)
    grid := [[1, 2, 3], [4, 5, 6]]
    row := if c then mut grid[0][1 ..] else mut grid[1]
    row[0] = 0
    print(grid)
show(true)
show(false)
)"),
                R"([396, 7, 30, 40, 50] [1, 2, 3]
[396, 7, 30, -1, 50] [1, 2, 3]
[[1, 0, 3], [4, 5, 6]]
[10, 20, 30, 40, 50] [1, 396, 7]
[10, 20, 30, 40, 50] [-1, 396, 7]
[[1, 2, 3], [0, 5, 6]]
)");
}

// A list or one value written into a window an `if` picked overwrites the side that ran (the user's rule, Dec 17
// 2026): two lists, a long `if`, rows moving in on a checked heap; a mix with a whole list written through `[0 ..]`.
TEST(aListWrittenIntoAWindowAnIfPickedOverwritesIt) {
    CHECK_EQUAL(outputAtEveryLimit("windowPickedWrites", R"(show(c: bool) :=
    u := [10, 20, 30, 40, 50]
    v := [1, 2, 3]
    part := if c then mut u[0 .. 1] else mut v[1 ..]
    part = [7, 8]
    print(u, v, part)
    part = 0
    print(u, v)
    if c then
        side := mut u[3 ..]
    else
        side := mut v[.. 1]
    side = [5, 6]
    print(u, v)
    grid := [[1, 2], [3, 4], [5]]
    rows := if c then mut grid[0 .. 1] else mut grid[1 ..]
    rows = [[9], [8, 7]]
    print(grid)
    mixed := if c then mut u[3 ..] else mut grid[2]
    mixed[0 ..] = [4, 4]
    print(u, grid)
show(true)
show(false)
)"),
                R"([7, 8, 30, 40, 50] [1, 2, 3] [7, 8]
[0, 0, 30, 40, 50] [1, 2, 3]
[0, 0, 30, 5, 6] [1, 2, 3]
[[9], [8, 7], [5]]
[0, 0, 30, 4, 4] [[9], [8, 7], [5]]
[10, 20, 30, 40, 50] [1, 7, 8] [7, 8]
[10, 20, 30, 40, 50] [1, 0, 0]
[10, 20, 30, 40, 50] [5, 6, 0]
[[1, 2], [9], [8, 7]]
[10, 20, 30, 40, 50] [[1, 2], [9], [4, 4]]
)");
}

// The side that ran is the window whose length a write is checked against.
TEST(aListOfAnotherLengthWrittenIntoAWindowAnIfPickedStopsTheProgram) {
    const ProgramRun run = buildAndRun("windowPickedWriteLength", R"(u := [10, 20, 30, 40, 50]
n := 1
part := if n > 0 then mut u[0 .. 1] else mut u[2 ..]
part = [7, 8, 9]
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK(run.errors.starts_with(runtimeError("the slice holds 2 elements, but the list written in has 3", 4, 6)));
}

// Two windows of one list may go to a call that changes one if they share no position (the user's rule, Dec 17 2026):
// told while compiling where the ends are written, else compared while running; an empty window holds no position.
TEST(twoWindowsOfAListApartGoToOneCall) {
    CHECK_EQUAL(outputAtEveryLimit("windowsApart", R"(addTo(mut xs: slice List[i64], ys: List[i64]) :=
    for i in 0 ..< xs.len() do xs[i] += ys[i]
swapParts(mut xs: slice List[i64], mut ys: slice List[i64]) :=
    for i in 0 ..< xs.len() do
        kept := xs[i]
        xs[i] = ys[i]
        ys[i] = kept
u := [1, 2, 3, 4, 5, 6]
addTo(u[0 .. 2], u[3 .. 5])
print(u)
swapParts(u[3 ..], u[..< 3])
print(u)
k, j := 1, 2
addTo(u[0 .. k], u[j .. last])
print(u)
swapParts(u[j .. k], u[1 .. 3])
v := [10, 20]
addTo(v[0 .. 1], u[0 .. 1])
part := mut u[1 .. 4]
addTo(part[0 .. 1], u[4 .. 5])
swapParts(u[..< 1], u[4 <.. 5])
print(u, v)
)"),
                R"([5, 7, 9, 4, 5, 6]
[4, 5, 6, 5, 7, 9]
[10, 10, 6, 5, 7, 9]
[9, 17, 15, 5, 7, 10] [20, 30]
)");
}

// Where only the running program knows the ends, two windows sharing a position stop it before the call.
TEST(twoWindowsOfAListOverlappingStopTheProgram) {
    const std::string functions = R"(addTo(mut xs: slice List[i64], ys: List[i64]) :=
    for i in 0 ..< xs.len() do xs[i] += ys[i]
swapParts(mut xs: slice List[i64], mut ys: slice List[i64]) :=
    for i in 0 ..< xs.len() do
        kept := xs[i]
        xs[i] = ys[i]
        ys[i] = kept
u := [1, 2, 3, 4, 5, 6]
k, j := 3, 2
)";
    const ProgramRun looked = buildAndRun("windowsOverlapLooked", functions + "addTo(u[0 .. k], u[j .. last])\n");
    CHECK_EQUAL(looked.exitCode, runtimeErrorExitCode);
    CHECK(looked.errors.starts_with(runtimeError(
        "`addTo` changes `xs` and looks at `ys`, but here `u[0 .. k]` and `u[j .. last]` overlap", 10, 18)));
    const ProgramRun changed = buildAndRun("windowsOverlapChanged", functions + "swapParts(u[j ..], u[1 .. k])\n");
    CHECK_EQUAL(changed.exitCode, runtimeErrorExitCode);
    CHECK(changed.errors.starts_with(
        runtimeError("`swapParts` changes both `xs` and `ys`, but here `u[j ..]` and `u[1 .. k]` overlap", 10, 20)));
}

const std::string elementAndWindow = R"(both(mut xs: slice List[i64], mut x: i64) :=
    for y in mut xs do y += x
    x = 0
count(mut n: i64, xs: List[i64]) :=
    for x in xs do n += x
u := [1, 2, 3, 4, 5, 6]
)";

// An element changed beside a window of its list, as two windows are: fine outside it, told while compiling where the
// position and the ends are written, else checked while running.
TEST(anElementOutsideAWindowGoesBesideIt) {
    CHECK_EQUAL(outputAtEveryLimit("elementBesideWindow", elementAndWindow + R"(both(u[0 .. 2], u[4])
count(u[5], u[0 .. 2])
print(u)
i, k := 3, 1
both(u[0 .. k], u[i])
m := mut u[5]
both(u[k + 1 .. 2], m)
count(u[i], u[.. 1])
print(u)
both(u[4 .. 5], u[0])
print(u)
)"),
                R"([6, 7, 8, 4, 0, 27]
[10, 11, 35, 21, 0, 0]
[0, 11, 35, 21, 10, 10]
)");
}

// Where only the running program knows the position or the ends, an element inside the window stops it.
TEST(anElementInsideAWindowStopsTheProgram) {
    const ProgramRun changed =
        buildAndRun("elementInWindowChanged", elementAndWindow + "i := 1\nboth(u[0 .. 2], u[i])\n");
    CHECK_EQUAL(changed.exitCode, runtimeErrorExitCode);
    CHECK(changed.errors.starts_with(
        runtimeError("`both` changes both `xs` and `x`, but here `u[i]` is part of `u[0 .. 2]`", 8, 17)));
    const ProgramRun looked =
        buildAndRun("elementInWindowLooked", elementAndWindow + "k := 5\ncount(u[4], u[3 .. k])\n");
    CHECK_EQUAL(looked.exitCode, runtimeErrorExitCode);
    CHECK(looked.errors.starts_with(
        runtimeError("`count` changes `n` and looks at `xs`, but here `u[4]` is part of `u[3 .. k]`", 8, 13)));
}

const std::string elementAndPicked = R"(both(mut xs: slice List[i64], mut x: i64) :=
    for y in mut xs do y += x
    x = 0
count(mut n: i64, xs: List[i64]) :=
    for x in xs do n += x
firstOf(mut rows: slice List[List[i64]], row: List[i64]) :=
    rows[0][0] = row[0]
)";

// An element beside a window an `if` picked, changed or only looked at, is compared where it lies while running, as
// beside a lone window; a row looked at beside a window of rows too, picked or not.
TEST(anElementOutsideAWindowAnIfPickedGoesBesideIt) {
    CHECK_EQUAL(outputAtEveryLimit("elementBesidePicked", elementAndPicked + R"(show(c: bool, k: i64) :=
    grid := [[1, 2], [3, 4], [5, 6]]
    other := [[7], [8]]
    firstOf(grid[0 .. 1], grid[k])
    rows := if c then mut grid[0 .. 1] else mut other[..]
    firstOf(rows, grid[k])
    print(grid, other)
    u := [1, 2, 3, 4, 5, 6]
    v := [10, 20]
    part := if c then mut u[0 .. 1] else mut v[..]
    both(part, u[k + 2])
    count(u[k], part)
    print(u, v)
show(true, 2)
show(false, 2)
)"),
                R"([[5, 2], [3, 4], [5, 6]] [[7], [8]]
[6, 7, 16, 4, 0, 6] [10, 20]
[[5, 2], [3, 4], [5, 6]] [[5], [8]]
[1, 2, 43, 4, 0, 6] [15, 25]
)");
}

// Inside the window that ran, it stops the program before the call.
TEST(anElementInsideAWindowAnIfPickedStopsTheProgram) {
    const std::string lists = "grid := [[1, 2], [3, 4], [5, 6]]\nu := [1, 2, 3, 4, 5, 6]\nn, i := 1, 1\n";
    const std::string picked = "part := if n > 0 then mut u[0 .. 1] else mut u[3 ..]\n";
    const std::vector<std::tuple<std::string, std::string, int>> cases = {
        {"firstOf(grid[0 .. 1], grid[i])",
         "`firstOf` changes `rows` and looks at `row`, but here `grid[i]` is part of `grid[0 .. 1]`", 23},
        {picked + "both(part, u[i])", "`both` changes both `xs` and `x`, but here `u[i]` is part of `part`", 12},
        {picked + "count(u[i], part)", "`count` changes `n` and looks at `xs`, but here `u[i]` is part of `part`", 13},
    };
    int number = 0;
    for (const auto& [lines, message, column] : cases) {
        const ProgramRun run =
            buildAndRun("elementInPicked" + std::to_string(number++), elementAndPicked + lists + lines + "\n");
        CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
        const int line = 11 + static_cast<int>(std::ranges::count(lines, '\n'));
        CHECK(run.errors.starts_with(runtimeError(message, line, column)));
    }
}

// A change through a window is a change to its list, so the struct holding the list is checked after it.
TEST(aChangeThroughAWindowRunsItsHoldersCheck) {
    const auto errorsOf = [](const std::string& name, const std::string& change) {
        const ProgramRun run = buildAndRun(name, R"(Ship := struct
    speeds: List[i64]
    check speeds[0] >= 0

ship := Ship([1, 2, 3])
)" + change + "\n");
        CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
        return run.errors;
    };
    const auto failed = [](int line) {
        return std::format(R"(error at run time: check failed: speeds[0] >= 0
 --> program.car:3:11 in Ship.check
called from program.car:{}:1
)",
                           line);
    };
    CHECK_EQUAL(errorsOf("windowCheckUnnamed", "ship.speeds[0 .. 1][0] = -1"), failed(6));
    CHECK_EQUAL(errorsOf("windowCheckNamed", "part := mut ship.speeds[..]\npart[0] = -1"), failed(7));
    CHECK_EQUAL(
        errorsOf("windowCheckPicked",
                 "n := 1\npart := if n > 0 then mut ship.speeds[0 .. 1] else mut ship.speeds[1 ..]\npart[0] = -1"),
        failed(8));
    CHECK_EQUAL(
        errorsOf("windowWriteCheckPicked",
                 "n := 1\npart := if n > 0 then mut ship.speeds[0 .. 1] else mut ship.speeds[1 ..]\npart = [-1, 0]"),
        failed(8));
    CHECK_EQUAL(errorsOf("windowFillCheckPicked",
                         "n := 1\npart := if n > 0 then mut ship.speeds[0 .. 1] else mut ship.speeds[1 ..]\npart = -1"),
                failed(8));
}

// A position is checked against the window, not the list around it.
TEST(aChangeOutsideAWindowStopsTheProgram) {
    const ProgramRun run = buildAndRun("windowChangeOutside", R"(u := [10, 20, 30, 40, 50]
i := 3
u[1 .. 3][i] = 0
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK(run.errors.starts_with(runtimeError("index 3 is out of range for a list of length 3", 3, 10)));
}

// Writing into a window overwrites its elements, the list keeping its size (the user's rules, Dec 17 2026): a list of
// the same length, a list variable moved in, `=` on a named `mut` window, one value filling it, an empty window.
TEST(aListWrittenIntoAWindowOverwritesIt) {
    CHECK_EQUAL(outputAtEveryLimit("windowWrites", R"(u := [1, 2, 3, 4, 5, 6]
u[1 .. 3] = [7, 8, 9]
print(u)
v := [10, 11]
u[4 ..] = v
print(u)
part := mut u[.. 1]
part = [0, 0]
print(u, part)
u[1 .. 3] = 0
print(u, u.len())
f := [1.5, 2.5, 3.5]
f[0 .. 1] = 2
f[2 ..] = [4]
print(f)
u[6 ..] = []
u[6 ..] = 5
print(u)
)"),
                R"([1, 7, 8, 9, 5, 6]
[1, 7, 8, 9, 10, 11]
[0, 0, 8, 9, 10, 11] [0, 0]
[0, 0, 0, 0, 10, 11] 6
[2.0, 2.0, 4.0]
[0, 0, 0, 0, 10, 11]
)");
}

// A window of the same list may overlap the one written, the result as if it were copied first (the user's rule, Dec
// 17 2026), either way round; through a window of a window, in a loop and a branch, in a function given the list or a
// window, and in one calling itself.
TEST(aWindowWrittenIntoAnOverlappingOneShiftsTheList) {
    CHECK_EQUAL(outputAtEveryLimit("windowShifts", R"(u := [1, 2, 3, 4, 5, 6]
u[0 .. 2] = u[1 .. 3]
print(u)
w := [1, 2, 3, 4, 5, 6]
w[1 .. 3] = w[0 .. 2]
print(w)
inner := mut w[2 ..]
inner[0 .. 1] = inner[2 .. 3]
print(w)
for i in 0 .. 1 do
    if i == 0 then
        u[i .. i + 1] = [9, 9]
    else
        u[last - 1 ..] = u[.. 1]
print(u)
shift(mut xs: slice List[i64], n: i64) :=
    if n > 0 then
        xs[.. last - 1] = xs[1 ..]
        shift(xs, n - 1)
t := [1, 2, 3, 4, 5]
shift(t, 2)
shift(t[.. 2], 1)
print(t)
)"),
                R"([2, 3, 4, 4, 5, 6]
[1, 1, 2, 3, 5, 6]
[1, 1, 5, 6, 5, 6]
[9, 9, 4, 4, 9, 9]
[4, 5, 5, 5, 5]
)");
}

// Lists written into a window of rows move in, the rows they overwrite freed; every program runs on a checked heap.
// One small value fills a window of structs; a struct copied out of it before keeps its numbers, at every limit.
TEST(rowsWrittenIntoAWindowMoveIn) {
    CHECK_EQUAL(outputAtEveryLimit("windowRows", R"(grid := [[1, 2], [3, 4], [5, 6]]
grid[0 .. 1] = [[7], [8, 9, 10]]
print(grid)
rows := [[0], []]
grid[1 ..] = rows
print(grid)
P := struct
    x: f64
    y: f64
ps := [P(1, 2), P(3, 4), P(5, 6)]
p := ps[1]
ps[1 ..] = P(0, 0)
print(ps[0].x, ps[1].y, ps[2].x, p.x)
q := ps[0]
ps[.. 0] = [P(9, 9)]
print(ps[0].x, q.x)
)"),
                R"([[7], [8, 9, 10], [5, 6]]
[[7], [0], []]
1.0 0.0 0.0 3.0
9.0 1.0
)");
}

// A length that only the running program knows is checked as it writes, stopping at the `=`.
TEST(aListOfAnotherLengthWrittenIntoAWindowStopsTheProgram) {
    const std::vector<std::pair<std::string, std::string>> cases = {
        {"u[1 .. k] = [7, 8]", "the slice holds 3 elements, but the list written in has 2"},
        {"u[0 .. 1] = v", "the slice holds 2 elements, but the list written in has 3"},
        {"u[..] = v", "the slice holds 5 elements, but the list written in has 3"},
        {"u[3 ..] = u[k - 3 ..]", "the slice holds 2 elements, but the list written in has 5"},
    };
    int number = 0;
    for (const auto& [line, message] : cases) {
        const ProgramRun run = buildAndRun("windowWriteLength" + std::to_string(number++),
                                           "u := [10, 20, 30, 40, 50]\nk := 3\nv := [1, 2, 3]\n" + line + "\n");
        CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
        CHECK(run.errors.starts_with(runtimeError(message, 4, static_cast<int>(line.find('=')) + 1)));
    }
}

// A write into a window is a change to its list, so the struct holding the list is checked after it.
TEST(aWriteIntoAWindowRunsItsHoldersCheck) {
    const ProgramRun run = buildAndRun("windowWriteCheck", R"(Ship := struct
    speeds: List[i64]
    check speeds[0] >= 0

ship := Ship([1, 2, 3])
ship.speeds[1 ..] = -1
ship.speeds[.. 1] = [-1, 0]
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK_EQUAL(run.errors, R"(error at run time: check failed: speeds[0] >= 0
 --> program.car:3:11 in Ship.check
called from program.car:7:1
)");
}

// A window given to a function that changes it: the struct it lies in is checked once the function returns.
TEST(aStructIsCheckedAfterAFunctionChangesAWindowIntoIt) {
    const std::string source = R"(Ship := struct
    points: List[i64]
    least: i64
    check points[0] > least
fill(mut xs: slice List[i64], n: i64) :=
    for x in mut xs do x = 0
    xs[0] = n
ship := Ship([10, 20], 5)
fleet := [Ship([1, 2], 0), Ship([10, 20], 5)]
)";
    const std::vector<std::string> stopped = {
        "fill(ship.points[0 .. 0], 3)",
        "fill(fleet[1].points[0 .. 0], 3)",
        "part := mut fleet[1].points[0 ..]\nfill(part, 3)",
    };
    int number = 0;
    for (const std::string& line : stopped) {
        const ProgramRun run = buildAndRun("windowFilled" + std::to_string(number++), source + line + "\n");
        CHECK_EQUAL(line + " " + std::to_string(run.exitCode), line + " " + std::to_string(runtimeErrorExitCode));
        CHECK(run.errors.contains("check failed: points[0] > least"));
    }
    CHECK_EQUAL(outputAtEveryLimit("windowFilledFine", source + R"(fill(ship.points[0 ..], 6)
fill(fleet[0].points[0 .. 0], 3)
print(ship.points, fleet[0].points)
)"),
                "[6, 0] [3, 2]\n");
}

// Of windows an `if` picked, only the one picked is reached for its struct's check: the other's position may not exist.
TEST(theWindowNotPickedIsNeverReached) {
    const std::string source = R"(Ship := struct
    points: List[i64]
    least: i64
    check points[0] > least
fleet := [Ship([10, 20], 5)]
p := if fleet.len() == 1 then mut fleet[0].points[0 .. 0] else mut fleet[1].points[0 .. 0]
)";
    CHECK_EQUAL(outputAtEveryLimit("windowNotPicked", source + "p[0] = 6\nprint(fleet[0].points)\n"), "[6, 20]\n");
    const ProgramRun run = buildAndRun("windowPickedChecked", source + "p[0] = 3\n");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK(run.errors.contains("check failed: points[0] > least"));
}
