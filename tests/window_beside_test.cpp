#include "test.h"

#include "build_helpers.h"

#include <string>
#include <utility>
#include <vector>

// `u[1 ..], n = [7, 8], 5`: a window written beside other changes on one line, every value the one from before the line
// (docs/design/tuples.md, intervals.md). Messages: tests/messages/check/fail_window_beside.car.

TEST(aWindowIsWrittenBesideOtherChanges) {
    CHECK_EQUAL(outputAtEveryLimit("windowBeside", R"(u := [1, 2, 3, 4, 5, 6]
n := 0
u[1 ..], n = [7, 8, 9, 10, 11], 5
print(u, n)
u[0 .. 1], n, u[4 ..] = 0, n + 1, [n, u[0]]
print(u, n)
whole := mut u[..]
v := [1, 2, 3, 4, 5, 6]
whole, n = v, 7
print(u, n)
pair() := ([8, 9], 3)
u[.. 1], n = pair()
print(u, n)
picked := if n > 2 then mut u[0 .. 1] else mut u[2 .. 3]
n, picked = 4, [n, n]
print(u, n)
i := 0
i, u[i .. i + 1] = 3, 9
print(u, i)
)"),
                R"([1, 7, 8, 9, 10, 11] 5
[0, 0, 8, 9, 5, 1] 6
[1, 2, 3, 4, 5, 6] 7
[8, 9, 3, 4, 5, 6] 3
[3, 3, 3, 4, 5, 6] 4
[9, 9, 3, 4, 5, 6] 3
)");
}

// A window read on the line is read where it lies, so before anything on the line overwrites it; a copy of it always
// holds the old values. Two that only the run knows to meet keep the last value, as two elements do.
TEST(aWindowReadBesideOtherChangesHasItsOldValues) {
    CHECK_EQUAL(outputAtEveryLimit("windowBesideReads", R"(u := [9, 9, 3, 4, 5, 6]
w := [0, 0]
w[0 .. 1], u[0] = u[2 .. 3], 1
print(w, u)
u[0 .. 1], u[2 .. 3] = u[2 .. 3], 0
print(u)
u[0 .. 1], u[2 .. 3] = [7, 8], u[0 .. 1].copy()
print(u)
a, b := 1, 2
u[a .. b], u[b] = 0, 5
print(u)
u[b], u[a .. b] = 6, 2
print(u)
)"),
                R"([3, 4] [1, 9, 3, 4, 5, 6]
[3, 4, 0, 0, 5, 6]
[7, 8, 3, 4, 5, 6]
[7, 0, 5, 4, 5, 6]
[7, 2, 2, 4, 5, 6]
)");
}

// What the window read lies in may be replaced, moved or traded later on the line, or have no name of its own.
TEST(aWindowIsReadBeforeItsListGoes) {
    CHECK_EQUAL(outputAtEveryLimit("windowBesideGoes", R"(v := [0, 0]
xs := [1, 2, 3]
v[0 .. 1], xs = xs[0 .. 1], [4]
print(v, xs)
ys := [5, 6, 7]
v[0 .. 1], xs, ys = ys[1 .. 2], ys, xs
print(v, xs, ys)
v[0 .. 1], ys = xs[0 .. 1], xs
print(v, ys)
grid := [[1, 2], [3, 4], [5, 6]]
v[0 .. 1], grid[0], grid[1] = grid[0][0 .. 1], grid[1], grid[0]
print(v, grid)
grid[0], grid[1], grid[2 .. 2] = grid[1], grid[0], [[0]]
print(grid)
made() := [7, 8, 9]
v[0 .. 0], v[1 .. 1] = made()[0 .. 0], made()[2 .. 2]
print(v)
)"),
                R"([1, 2] [4]
[6, 7] [5, 6, 7] [4]
[5, 6] [5, 6, 7]
[1, 2] [[3, 4], [1, 2], [5, 6]]
[[1, 2], [3, 4], [0]]
[7, 9]
)");
}

// Lists move in, those they overwrite freed; every program runs on a checked heap.
TEST(aWindowOfRowsIsWrittenBesideOtherChanges) {
    CHECK_EQUAL(outputAtEveryLimit("windowBesideRows", R"(grid := [[1, 2], [3], [5, 6]]
row := [9]
n := 0
grid[0 .. 1], n, grid[2] = [row, [8]], 1, [7]
print(grid, n)
row = [4]
grid[1 ..], row = [[1], row], grid[0].copy()
print(grid, row)
i, j := 0, 1
grid[i .. j], grid[j] = [[3], [4]], [5]
print(grid)
grid[2], grid[0][0 .. 0] = [6], 1
print(grid)
u := [0, 0]
v := [2, 3]
u[0 .. 1], v = v, [1]
print(u, v)
turn(mut xs: List[List[i64]], n: i64) :=
    if n > 0 then
        xs[0 .. 0], xs[1][0 .. 0] = [[n]], n
        turn(xs, n - 1)
for k in 1 .. 2 do
    turn(grid, k)
print(grid)
)"),
                R"([[9], [8], [7]] 1
[[9], [1], [4]] [9]
[[3], [5], [4]]
[[1], [5], [6]]
[2, 3] [1]
[[1], [1], [6]]
)");
}

// A large struct is read where it lies, so it must be copied before a window holding it is written over: on one line,
// and as an argument beside a call changing the window.
TEST(aLargeStructReadBesideAWindowKeepsItsNumbers) {
    CHECK_EQUAL(outputAtEveryLimit("windowBesideLarge", R"(Row := struct
    a: f64
    b: f64
    c: f64
    d: f64
    e: f64
    f: f64
row(n: f64) := Row(n, n, n, n, n, n)
ps := [row(1), row(2), row(3)]
p := row(0)
ps[0 .. 1], p = [row(7), row(8)], ps[0]
print(p.a, ps[0].f, ps[1].a)
ps[..], p = p, ps[1]
print(p.f, ps[0].a, ps[2].a)
part := mut ps[1 .. 2]
part, p = row(5), ps[1]
print(p.a, ps[1].a)
add(q: Row, n: f64) := q.f + n
change(mut rows: slice List[Row]) :=
    rows[0] = row(9)
    return 100.0
print(add(ps[1], change(part)), ps[1].a)
print(add(ps[0], change(ps[0 .. 1])), ps[0].a)
)"),
                R"(1.0 7.0 8.0
8.0 1.0 1.0
1.0 5.0
105.0 9.0
101.0 9.0
)");
}

// A length only the running program knows stops it at the `=`; a struct holding the list is checked once the whole
// line is done.
TEST(aWindowBesideOtherChangesIsChecked) {
    const std::vector<std::pair<std::string, std::string>> cases = {
        {"n, u[0 .. k] = 1, [7, 8]", "the slice holds 3 elements, but the list written in has 2"},
        {"u[0 .. 1], n = v, 1", "the slice holds 2 elements, but the list written in has 3"},
    };
    int number = 0;
    for (const auto& [line, message] : cases) {
        const ProgramRun run =
            buildAndRun("windowBesideLength" + std::to_string(number++),
                        "u := [10, 20, 30, 40, 50]\nk := 2\nv := [1, 2, 3]\nn := 0\n" + line + "\nprint(u, n)\n");
        CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
        CHECK(run.errors.starts_with(runtimeError(message, 5, static_cast<int>(line.find('=')) + 1)));
    }
    const std::string ship = R"(Ship := struct
    speeds: List[i64]
    top: i64
    check speeds[0] <= top

ship := Ship([1, 2], 3)
)";
    const ProgramRun fine =
        buildAndRun("windowBesideChecked", ship + "ship.speeds[0 .. 1], ship.top = 8, 9\nprint(ship)\n");
    CHECK_EQUAL(fine.errors, "");
    CHECK_EQUAL(fine.output, "Ship(speeds = [8, 8], top = 9)\n");
    const ProgramRun broken = buildAndRun("windowBesideBroken", ship + "n := 0\nship.speeds[0 .. 1], n = 8, 9\n");
    CHECK_EQUAL(broken.exitCode, runtimeErrorExitCode);
    CHECK(broken.errors.starts_with("error at run time: check failed: speeds[0] <= top"));
}
