#include "test.h"

#include "build_helpers.h"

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
