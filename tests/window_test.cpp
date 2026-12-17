#include "test.h"

#include "build_helpers.h"

#include <format>
#include <string>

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
print(len(part), part[0], part[last])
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

// The window lies in its list, so a changed element shows through it; a window of a list with no name keeps that list
// until the window's last use.
TEST(aWindowShowsItsListsChangedElements) {
    CHECK_EQUAL(outputAtEveryLimit("windowLooks", R"(made() := [1.5, 2.5, 3.5]
u := [10, 20, 30, 40, 50]
part := u[1 .. 3]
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
print(u[0 .. n - 1], u[k .. k - 1], u[k ..], u[3 .. n + 2], u[4 .. n + 1], len(u[k ..]))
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
    const ProgramRun huge = buildAndRun("windowOutsideHuge", R"(u := [10, 20, 30, 40, 50]
top: u64 = 18446744073709551615
print(u[0 .. top])
)");
    CHECK_EQUAL(huge.exitCode, runtimeErrorExitCode);
    CHECK(huge.errors.starts_with(
        runtimeError("slice 0 .. 18446744073709551615 is out of range for a list of length 5", 3, 8)));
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
// handed on, given to the function itself, through a default's filler, empty, a row's window.
TEST(aWindowGoesToAFunctionThatChangesIt) {
    CHECK_EQUAL(outputAtEveryLimit("windowGiven", R"(double(mut xs: List[i64]) :=
    for x in mut xs do x *= 2
twice(mut xs: List[i64]) :=
    double(xs)
    double(xs[1 ..])
down(mut xs: List[i64], n: i64) :=
    if n > 0 then
        xs[0] -= 1
        down(xs[1 ..], n - 1)
scale(mut xs: List[i64], times: i64 = 3) :=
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
grid := [[1, 2], [3, 4, 5]]
double(grid[1][1 ..])
print(grid)
)"),
                R"([2, 4, 6, 4, 5]
[2, 8, 24, 16, 20]
[1, 7, 23, 16, 20]
[1, 7, 23, 48, 60]
[[1, 2], [3, 8, 10]]
)");
}

// Two windows of one list may go to a call that changes one if they share no position (the user's rule, Dec 17 2026):
// told while compiling where the ends are written, else compared while running; an empty window holds no position.
TEST(twoWindowsOfAListApartGoToOneCall) {
    CHECK_EQUAL(outputAtEveryLimit("windowsApart", R"(addTo(mut xs: List[i64], ys: List[i64]) :=
    for i in 0 ..< len(xs) do xs[i] += ys[i]
swapParts(mut xs: List[i64], mut ys: List[i64]) :=
    for i in 0 ..< len(xs) do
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
    const std::string functions = R"(addTo(mut xs: List[i64], ys: List[i64]) :=
    for i in 0 ..< len(xs) do xs[i] += ys[i]
swapParts(mut xs: List[i64], mut ys: List[i64]) :=
    for i in 0 ..< len(xs) do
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

const std::string elementAndWindow = R"(both(mut xs: List[i64], mut x: i64) :=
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
