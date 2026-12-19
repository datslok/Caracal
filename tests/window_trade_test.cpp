#include "test.h"

#include "build_helpers.h"

#include <string>
#include <utility>
#include <vector>

// `u[0 .. 1], u[2 .. 3] = u[2 .. 3], u[0 .. 1]`: windows trade what they hold, two or more, nothing copied to a list of
// its own (the user's rules, docs/design/tuples.md). Messages: tests/messages/check/fail_window_trade.car.

TEST(windowsTrade) {
    CHECK_EQUAL(outputAtEveryLimit("windowTrade", R"(u := [1, 2, 3, 4, 5, 6]
u[0 .. 1], u[2 .. 3] = u[2 .. 3], u[0 .. 1]
print(u)
u[0 .. 1], u[2 .. 3], u[4 ..] = u[2 ..< 4], u[4 ..], u[0 .. 1]
print(u)
v := [7, 8, 9]
part := mut u[1 .. 2]
part, v[0 .. 1] = v[0 .. 1], part
print(u, v)
part, v[0 .. 1] = v[0 .. 1], u[1 .. 2]
part, v[0 .. 1] = v[0 .. 1], u[1 .. 2]
none := 0
u[0 ..< none], v[3 ..< none + 3] = v[3 ..< none + 3], u[0 ..< none]
u[0 .. 0], v[last .. last] = v[last .. last], u[0 .. 0]
print(u, v)
)"),
                R"([3, 4, 1, 2, 5, 6]
[1, 2, 5, 6, 3, 4]
[1, 7, 8, 6, 3, 4] [2, 5, 9]
[9, 7, 8, 6, 3, 4] [2, 5, 1]
)");
}

// Where the ends are known only as the program runs, two windows that turn out to be one pass where numbers would end
// the same. Two trades on one line may differ in length.
TEST(windowsWithVariableEndsTrade) {
    CHECK_EQUAL(outputAtEveryLimit("windowTradeEnds", R"(u := [1, 2, 3, 4, 5, 6]
i, j, k := 0, 3, 0
u[i .. i + 1], u[j .. j + 1] = u[j .. j + 1], u[i .. i + 1]
print(u)
u[i .. i + 1], u[k .. k + 1], u[j .. j + 1] = u[k .. k + 1], u[j .. j + 1], u[i .. i + 1]
print(u)
u[i .. i + 1], u[k .. k + 1] = u[k .. k + 1], u[i .. i + 1]
print(u)
u[0 .. 1], u[2 .. 3], u[4 .. 4], u[5 .. 5] = u[2 .. 3], u[0 .. 1], u[5 .. 5], u[4 .. 4]
print(u)
a, b, c, d := 0, 2, 0, 2
u[a .. a + 1], u[b .. b + 1], u[c .. c + 1], u[d .. d + 1] = u[b .. b + 1], u[a .. a + 1], u[d .. d + 1], u[c .. c + 1]
print(u)
)"),
                R"([4, 5, 3, 1, 2, 6]
[1, 2, 3, 4, 5, 6]
[1, 2, 3, 4, 5, 6]
[3, 4, 1, 2, 6, 5]
[1, 2, 3, 4, 6, 5]
)");
}

// Long enough for LLVM to trade several elements at a time, and in functions and loops.
TEST(longWindowsTrade) {
    CHECK_EQUAL(outputAtEveryLimit("windowTradeLong", R"(w: List[i64] = []
for x in 0 ..< 1000 do
    w.append(x)
w[0 ..< 333], w[333 ..< 666], w[667 ..] = w[333 ..< 666], w[667 ..], w[0 ..< 333]
print(w[0], w[332], w[333], w[665], w[666], w[667], w[999])
turnBlocks(mut xs: List[i64], size: i64) :=
    at := 0
    while at + 2 * size <= len(xs) do
        xs[at ..< at + size], xs[at + size ..< at + 2 * size] = xs[at + size ..< at + 2 * size], xs[at ..< at + size]
        at += size
x := [3, 1, 2, 9, 8, 7, 5, 5, 5]
turnBlocks(x, 3)
print(x)
)"),
                R"(333 665 667 999 666 0 332
[9, 8, 7, 5, 5, 5, 3, 1, 2]
)");
}

// Every value on the line is the one from before it; what is written after the trade stays.
TEST(windowsTradeBesideOtherChanges) {
    CHECK_EQUAL(outputAtEveryLimit("windowTradeBeside", R"(u := [1, 2, 3, 4, 5, 6]
v := [0, 0]
n, i := 0, 0
u[0 .. 1], n, u[2 .. 3] = u[2 .. 3], u[2], u[0 .. 1]
print(u, n)
v[0 .. 1], u[0 .. 1], u[2 .. 3] = u[0 .. 1], u[2 .. 3], u[0 .. 1]
print(u, v)
u[0 .. 1], u[2 .. 3], u[i] = u[2 .. 3], u[0 .. 1], 50
print(u)
i = 5
u[i], u[0 .. 1], u[2 .. 3] = 60, u[2 .. 3], u[0 .. 1]
print(u)
)"),
                R"([3, 4, 1, 2, 5, 6] 3
[1, 2, 3, 4, 5, 6] [3, 4]
[50, 4, 1, 2, 5, 6]
[1, 2, 50, 4, 5, 60]
)");
}

// No row is copied, freed or left twice.
TEST(windowsOfRowsTrade) {
    CHECK_EQUAL(outputAtEveryLimit("windowTradeRows", R"(Ship := struct
    id: i64
    points: List[i64]
grid := [[1], [2, 2], [], [4]]
grid[0 .. 1], grid[2 .. 3] = grid[2 .. 3], grid[0 .. 1]
grid[0].append(9)
print(grid)
grid[3][0 .. 0], grid[0][0 .. 0] = grid[0][0 .. 0], grid[3][0 .. 0]
print(grid)
ships := [Ship(1, [1]), Ship(2, []), Ship(3, [3, 3])]
ships[0 .. 0], ships[1 .. 1], ships[2 .. 2] = ships[2 .. 2], ships[0 .. 0], ships[1 .. 1]
for ship in ships do
    print(ship)
ships[0].points[0 .. 0], ships[1].points[..] = ships[1].points[..], ships[0].points[0 .. 0]
print(ships[0], ships[1])
)"),
                R"([[9], [4], [1], [2, 2]]
[[2], [4], [1], [9, 2]]
Ship(id = 3, points = [3, 3])
Ship(id = 1, points = [1])
Ship(id = 2, points = [])
Ship(id = 3, points = [1, 3]) Ship(id = 1, points = [3])
)");
}

// A large struct read on the line lies in a window the line then trades.
TEST(aLargeStructReadBesideATradeKeepsItsNumbers) {
    CHECK_EQUAL(outputAtEveryLimit("windowTradeLarge", R"(Cell := struct
    a: i64
    b: i64
    c: i64
    d: i64
cells := [Cell(1, 1, 1, 1), Cell(2, 2, 2, 2), Cell(3, 3, 3, 3)]
kept := Cell(0, 0, 0, 0)
cells[0 .. 0], cells[1 .. 1], cells[2 .. 2], kept = cells[1 .. 1], cells[2 .. 2], cells[0 .. 0], cells[0]
print(cells[0].d, cells[1].d, cells[2].d, kept.d)
)"),
                "2 3 1 1\n");
}

TEST(windowsThatTradeAreChecked) {
    const std::string start = R"(u := [1, 2, 3, 4, 5, 6]
i, j, k := 0, 1, 0
)";
    const std::vector<std::pair<std::string, std::string>> stops = {
        {"u[i .. i + 1], u[j .. j + 1] = u[j .. j + 1], u[i .. i + 1]", "`u[i .. i + 1]` and `u[j .. j + 1]` overlap"},
        {"u[0 .. 1], u[j .. 3] = u[j .. 3], u[0 .. 1]", "the window holds 2 elements, but the list written in has 3"},
        {"u[i .. 1], u[2 .. 3], u[k .. 1] = u[2 .. 3], u[k .. 1], u[i .. 1]",
         "`u[i .. 1]` and `u[k .. 1]` are the same window"},
        // Two trades on one line.
        {"u[i .. 1], u[2 .. 3], u[k .. 1], u[4 .. 5] = u[2 .. 3], u[i .. 1], u[4 .. 5], u[k .. 1]",
         "`u[i .. 1]` and `u[k .. 1]` are the same window"},
        // Written before the trade lands there, so numbers would lose it.
        {"u[i], u[0 .. 1], u[2 .. 3] = 50, u[2 .. 3], u[0 .. 1]", "`u[i]` is part of `u[0 .. 1]`"},
        {"u[j .. 2], u[0 .. 1], u[4 .. 5] = 0, u[4 .. 5], u[0 .. 1]", "`u[j .. 2]` and `u[0 .. 1]` overlap"},
    };
    for (const auto& [line, message] : stops) {
        const ProgramRun run = buildAndRun("windowTradeStops", start + line + "\nprint(u)\n");
        CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
        CHECK_EQUAL(run.output, "");
        CHECK(run.errors.starts_with("error at run time: " + message + "\n"));
    }
}

TEST(aTradeOfWindowsChecksTheStructsAround) {
    const std::string start = R"(Scale := struct
    marks: List[i64]
    check marks[0] < marks[last]
scale := Scale([1, 2, 3, 4])
)";
    const ProgramRun fine = buildAndRun("windowTradeHolder", start + R"(v := [0]
scale.marks[0 .. 0], v[0 .. 0] = v[0 .. 0], scale.marks[0 .. 0]
print(scale, v)
)");
    CHECK_EQUAL(fine.errors, "");
    CHECK_EQUAL(fine.output, "Scale(marks = [0, 2, 3, 4]) [1]\n");
    const ProgramRun broken =
        buildAndRun("windowTradeHolderFails",
                    start + "scale.marks[0 .. 0], scale.marks[3 .. 3] = scale.marks[3 .. 3], scale.marks[0 .. 0]\n");
    CHECK_EQUAL(broken.exitCode, runtimeErrorExitCode);
    CHECK(broken.errors.contains("check"));
}
