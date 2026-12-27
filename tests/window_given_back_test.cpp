#include "test.h"

#include "build_helpers.h"

#include <string>
#include <utility>
#include <vector>

// A window a function gives back, `middle(u)[0] = 99` (docs/design/returned-lists.md): given `mut u`, it changes `u`.
// Every program runs on a checked heap. Messages: tests/messages/check/fail_windows_given_back.car.

// In place, whole, filled, named with `mut`, looped over and given to a function that changes it.
TEST(aWindowGivenBackChangesItsList) {
    CHECK_EQUAL(outputAtEveryLimit("givenBackWindow", R"(middle(mut u: List[i64]) := u[1 .. 3]
double(mut xs: slice List[i64]) :=
    for x in mut xs do x *= 2
u := [1, 2, 3, 4, 5]
print(middle(u))
middle(u)[0] = 99
middle(u)[last] += 1
print(u)
middle(u) = [7, 8, 9]
print(u)
middle(u) = 0
print(u)
m := mut middle(u)
m[1] = 5
m[2] -= 1
print(m, u)
m = [2, 3, 4]
for x in mut m do x *= 10
print(u)
for x in mut middle(u) do x += 1
print(u)
double(middle(u))
print(u)
middle(u)[1 ..][0] = 6
print(middle(u)[1 ..], u)
own := middle(u).copy()
own[0] = 1000
own.append(1)
print(own, u)
)"),
                R"([2, 3, 4]
[1, 99, 3, 5, 5]
[1, 7, 8, 9, 5]
[1, 0, 0, 0, 5]
[0, 5, -1] [1, 0, 5, -1, 5]
[1, 20, 30, 40, 5]
[1, 21, 31, 41, 5]
[1, 42, 62, 82, 5]
[6, 82] [1, 42, 6, 82, 5]
[1000, 6, 82, 1] [1, 42, 6, 82, 5]
)");
}

// The list stays in use beside the window (the user's choice, Dec 20 2026), each showing the other's changes.
TEST(aListIsUsedBesideAWindowGivenBack) {
    CHECK_EQUAL(outputAtEveryLimit("givenBackBeside", R"(middle(mut u: List[i64]) := u[1 .. 3]
u := [1, 2, 3, 4, 5]
m := mut middle(u)
m[0] = 99
print(u)
u[2] = 50
m[2] = 7
print(m, u)
u.append(6)
print(u)
)"),
                R"([1, 99, 3, 4, 5]
[99, 50, 7] [1, 99, 50, 7, 5]
[1, 99, 50, 7, 5, 6]
)");
}

// However the function reaches its window: named with `mut`, picked, by a loop, from a field, a row, a window given to
// it or another call; with a default left out, as a method, calling itself.
TEST(aWindowGivenBackHoweverItIsReached) {
    CHECK_EQUAL(outputAtEveryLimit("givenBackReached", R"(Ship := struct
    fuel: i64
    points: List[i64]
    ends(mut self) := self.points[1 ..]
middle(mut u: slice List[i64]) := u[1 .. 3]
named(mut u: List[i64]) :=
    part := mut u[0 .. 1]
    part[0] += 1
    return part
half(mut u: List[i64], first: bool) := if first then u[0 .. 1] else u[2 ..]
long(mut u: List[i64], mut v: List[i64], first: bool) :=
    if first then return u[0 .. 0]
    return v[1 .. 1]
inRow(mut grid: List[List[i64]], i: i64) := grid[i][1 ..]
found(mut grid: List[List[i64]]) :=
    for row in mut grid do
        if row[0] > 2 then return row[0 .. 0]
    return grid[0][0 .. 0]
inner(mut u: List[i64]) := middle(u)[1 ..]
after(mut u: List[i64], start: i64 = 2) := u[start ..]
past(mut u: List[i64], n: i64) :=
    if n == 0 then return u[0 .. 1]
    u[4] += 1
    return past(u, n - 1)
u := [1, 2, 3, 4, 5]
v := [10, 20]
named(u)[1] = 0
print(u)
half(u, true)[0] = 7
half(u, false)[0] = 8
print(u)
long(u, v, true)[0] = 70
long(u, v, false)[0] = 80
print(u, v)
grid := [[1, 2], [3, 4]]
inRow(grid, 1)[0] = 40
found(grid)[0] = 30
print(grid)
inner(u)[0] = 9
print(u)
after(u)[0] = -1
after(u, 4)[0] = -2
print(u)
past(u, 3)[1] = 11
print(u)
middle(u[1 ..])[0] = 12
print(u)
ship := Ship(1, [1, 2, 3])
ship.ends()[0] = 50
m := mut ship.ends()
m[1] = 60
print(ship)
pick := if u.len() > 3 then mut middle(u) else mut v[0 .. 1]
pick[0] = 13
pick = 14
print(u, v)
)"),
                R"([2, 0, 3, 4, 5]
[7, 0, 8, 4, 5]
[70, 0, 8, 4, 5] [10, 80]
[[1, 2], [30, 40]]
[70, 0, 9, 4, 5]
[70, 0, -1, 4, -2]
[70, 11, -1, 4, 1]
[70, 11, 12, 4, 1]
Ship(fuel = 1, points = [1, 50, 60])
[70, 14, 14, 14, 1] [10, 80]
)");
}

// Windows of rows: a row replaced is freed once, one grown or changed stays in its grid.
TEST(aWindowOfRowsGivenBack) {
    CHECK_EQUAL(outputAtEveryLimit("givenBackRows", R"(inside(mut grid: List[List[i64]]) := grid[1 .. 2]
grid := [[1], [2, 2], [3, 3, 3], [4]]
inside(grid)[0] = [5, 5]
inside(grid)[1].append(6)
inside(grid)[1][0] = 7
print(grid)
rows := mut inside(grid)
rows[0].append(8)
rows = [[9], [10, 10]]
print(grid)
inside(grid) = [[11], [12]]
for row in mut inside(grid) do row.append(13)
print(grid)
)"),
                R"([[1], [5, 5], [7, 3, 3, 6], [4]]
[[1], [9], [10, 10], [4]]
[[1], [11, 13], [12, 13], [4]]
)");
}

// A struct's check runs after a change through the window, as after one written out; only where the window lies.
TEST(aStructIsCheckedAfterAChangeThroughAWindowGivenBack) {
    const std::string source = R"(Ship := struct
    points: List[i64]
    check points[0] > 0
start(mut ship: Ship) := ship.points[0 .. 0]
head(mut u: List[i64]) := u[0 .. 0]
either(mut a: List[i64], mut b: List[i64], first: bool) := if first then a[0 .. 0] else b[0 .. 0]
s := Ship([1, 2])
free := [1, 2]
)";
    const std::vector<std::pair<std::string, int>> cases = {
        {"start(s)[0] = -1\n", 9},
        {"head(s.points)[0] = -1\n", 9},
        {"m := mut head(s.points)\nm[0] = -1\n", 10},
        {"either(free, s.points, false)[0] = -1\n", 9},
        {"head(s.points) = 0\n", 9},
    };
    int number = 0;
    for (const auto& [line, at] : cases) {
        const ProgramRun run = buildAndRun("givenBackCheck" + std::to_string(number++), source + line + "print(s)\n");
        CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
        CHECK(run.errors.contains("points[0] > 0"));
        CHECK(run.errors.contains("program.car:" + std::to_string(at)));
        CHECK_EQUAL(run.output, "");
    }
    CHECK_EQUAL(outputAtEveryLimit("givenBackChecked", source + R"(start(s)[0] = 3
either(free, s.points, true)[0] = -1
print(s, free)
)"),
                "Ship(points = [3, 2]) [-1, 2]\n");
}

// A struct around the window that only the function knows, in a list or on one side of an `if`, is checked too: each
// has its own `least`, so checking another one shows.
TEST(aStructOnlyTheFunctionKnowsIsCheckedAfterAChangeThroughItsWindow) {
    const std::string source = R"(Ship := struct
    points: List[i64]
    least: i64
    check points[0] > least
Crew := struct
    left: Ship
    right: Ship
Fleet := struct
    ships: List[Ship]
    most: i64
    check ships[0].points[0] < most
    start(mut self, i: i64) := self.ships[i].points[0 .. 0]
head(mut fleet: List[Ship], i: i64) := fleet[i].points[0 .. 0]
again(mut fleet: List[Ship], i: i64) := head(fleet, i)
inner(mut all: List[Fleet], i: i64, j: i64) := head(all[i].ships, j)
deep(mut all: List[Fleet], i: i64, j: i64) := all[i].ships[j].points[0 .. 0]
side(mut c: Crew, left: bool) := if left then c.left.points[0 .. 0] else c.right.points[0 .. 0]
usual(mut fleet: List[Ship], i: i64 = 1) := fleet[i].points[0 .. 0]
down(mut fleet: List[Ship], i: i64, n: i64) :=
    if n == 0 then return fleet[i].points[0 .. 0]
    return down(fleet, i, n - 1)
found(mut fleet: List[Ship], above: i64) :=
    for s in mut fleet do
        if s.points[0] > above then return s.points[0 .. 0]
    return fleet[0].points[0 .. 0]
picked(mut fleet: List[Ship], first: bool) :=
    part := if first then mut fleet[0].points[0 .. 0] else mut fleet[1].points[0 .. 0]
    return part
fill(mut xs: slice List[i64], n: i64) :=
    for x in mut xs do x = n
fleet := [Ship([1, 2], 0), Ship([10, 20], 5)]
crew := Crew(Ship([1, 2], 0), Ship([10, 20], 5))
all := [Fleet([Ship([1, 2], 0)], 4), Fleet([Ship([10, 20], 5), Ship([7, 8], 3)], 50)]
)";
    const std::string ship = "check failed: points[0] > least";
    const std::string whole = "check failed: ships[0].points[0] < most";
    const std::vector<std::pair<std::string, std::string>> cases = {
        {"head(fleet, 1)[0] = 3\n", ship},
        {"head(fleet, 1) = 3\n", ship},
        {"head(fleet, 1) = [3]\n", ship},
        {"fill(head(fleet, 1), 3)\n", ship},
        {"m := mut head(fleet, 1)\nm[0] = 3\n", ship},
        {"for x in mut head(fleet, 1) do x = 3\n", ship},
        {"n := 0\nhead(fleet, 1)[0], n = 3, 4\n", ship},
        {"again(fleet, 1)[0] = 3\n", ship},
        {"side(crew, false)[0] = 3\n", ship},
        {"usual(fleet)[0] = 3\n", ship},
        {"down(fleet, 1, 3)[0] = 3\n", ship},
        {"found(fleet, 5)[0] = 3\n", ship},
        {"picked(fleet, false)[0] = 3\n", ship},
        {"p := if fleet.len() > 5 then mut head(fleet, 0) else mut head(fleet, 1)\np[0] = 3\n", ship},
        {"all[1].start(0)[0] = 3\n", ship},
        {"all[1].start(0)[0] = 60\n", whole},
        {"inner(all, 1, 0)[0] = 3\n", ship},
        {"inner(all, 1, 0)[0] = 60\n", whole},
        {"deep(all, 1, 1)[0] = 2\n", ship},
        {"deep(all, 1, 0)[0] = 60\n", whole},
    };
    int number = 0;
    for (const auto& [line, failed] : cases) {
        const ProgramRun run =
            buildAndRun("givenBackInside" + std::to_string(number++), source + line + "print(fleet, crew, all)\n");
        CHECK_EQUAL(line + std::to_string(run.exitCode), line + std::to_string(runtimeErrorExitCode));
        CHECK(run.errors.contains(failed));
        CHECK_EQUAL(run.output, "");
    }
    CHECK_EQUAL(outputAtEveryLimit("givenBackInsideFine", source + R"(head(fleet, 0)[0] = 3
print(fleet)
side(crew, true)[0] = 3
print(crew)
down(fleet, 0, 2)[0] = 4
found(fleet, 100)[0] += 1
picked(fleet, true)[0] += 1
print(fleet)
deep(all, 1, 1)[0] = 60
inner(all, 0, 0)[0] = 3
print(all)
head(fleet, 1)[0] = 6
)"),
                R"([Ship(points = [3, 2], least = 0), Ship(points = [10, 20], least = 5)]
Crew(left = Ship(points = [3, 2], least = 0), right = Ship(points = [10, 20], least = 5))
[Ship(points = [6, 2], least = 0), Ship(points = [10, 20], least = 5)]
[
    Fleet(ships = [Ship(points = [3, 2], least = 0)], most = 4),
    Fleet(ships = [Ship(points = [10, 20], least = 5), Ship(points = [60, 8], least = 3)], most = 50)
]
)");
}

// Of two lists a function was given, the one its window lies in is the one checked, also handed on by another function
// and by a call of itself the other way round: each port has its own `most`.
TEST(theListAWindowGivenBackLiesInIsTheOneChecked) {
    const std::string source = R"(Port := struct
    speeds: List[i64]
    most: i64
    check speeds[0] < most
World := struct
    name: i64
    port: Port
either(mut a: List[i64], mut b: List[i64], first: bool) := if first then a[0 .. 0] else b[0 .. 0]
wrapped(mut ws: List[World], first: bool) := either(ws[0].port.speeds, ws[1].port.speeds, first)
deeper(mut ws: List[World], first: bool, n: i64) :=
    if n == 0 then return wrapped(ws, first)
    return deeper(ws, first, n - 1)
turned(mut a: World, mut b: World, n: i64) :=
    if n == 0 then return a.port.speeds[0 .. 0]
    return turned(b, a, n - 1)
ws := [World(1, Port([5], 10)), World(2, Port([50], 100))]
v := World(1, Port([5], 10))
w := World(2, Port([50], 100))
)";
    const std::vector<std::string> stopped = {
        "wrapped(ws, true)[0] = 15",     "wrapped(ws, false)[0] = 150", "deeper(ws, true, 2)[0] = 15",
        "deeper(ws, false, 2)[0] = 150", "turned(v, w, 0)[0] = 15",     "turned(v, w, 1)[0] = 150",
        "turned(v, w, 2)[0] = 15",
    };
    int number = 0;
    for (const std::string& line : stopped) {
        const ProgramRun run = buildAndRun("givenBackEither" + std::to_string(number++), source + line + "\n");
        CHECK_EQUAL(line + " " + std::to_string(run.exitCode), line + " " + std::to_string(runtimeErrorExitCode));
        CHECK(run.errors.contains("check failed: speeds[0] < most"));
    }
    CHECK_EQUAL(outputAtEveryLimit("givenBackEitherFine", source + R"(wrapped(ws, false)[0] = 15
deeper(ws, true, 3)[0] = 6
turned(v, w, 1)[0] = 16
turned(v, w, 2)[0] = 7
print(ws[0].port.speeds, ws[1].port.speeds, v.port.speeds, w.port.speeds)
)"),
                "[6] [15] [7] [16]\n");
}

// Two structs around one window, both broken by the change: the inner one is told, as for a change written out.
TEST(theInnerStructAroundAWindowGivenBackIsCheckedFirst) {
    const ProgramRun run = buildAndRun("givenBackInnerFirst", R"(Ship := struct
    points: List[i64]
    check points[0] > 0
Fleet := struct
    ships: List[Ship]
    check ships[0].points[0] != -1
deep(mut all: List[Fleet]) := all[0].ships[0].points[0 .. 0]
all := [Fleet([Ship([1])])]
deep(all)[0] = -1
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK(run.errors.contains("check failed: points[0] > 0"));
}

// Large structs read before a change through the window are the ones from before it.
TEST(aLargeStructReadBeforeAChangeThroughAWindowGivenBack) {
    CHECK_EQUAL(outputAtEveryLimit("givenBackLarge", R"(Body := struct
    a: f64
    b: f64
    c: f64
    d: f64
    e: f64
    f: f64
tail(mut ps: List[Body]) := ps[1 ..]
bump(mut ps: slice List[Body]) :=
    ps[0].a += 10.0
    return ps[0].a
add(p: Body, n: f64) := p.a + n
ps := [Body(1, 1, 1, 1, 1, 1), Body(2, 2, 2, 2, 2, 2)]
m := mut tail(ps)
print(add(ps[1], bump(m)))
m[0].a = 5.0
print(add(ps[1], bump(tail(ps))), ps[1].a)
)"),
                R"(14.0
20.0 15.0
)");
}

// Two windows of one list in a call that changes one: compared as the program runs, as the line shows no positions.
TEST(windowsGivenBackAreComparedWhileRunning) {
    const std::string source = R"(after(mut u: List[i64], i: i64, j: i64) := u[i .. j]
addTo(mut a: slice List[i64], b: List[i64]) :=
    for i in 0 ..< a.len() do a[i] += b[i]
u := [1, 2, 3, 4, 5]
m := mut after(u, 0, 1)
)";
    CHECK_EQUAL(outputAtEveryLimit("givenBackApart", source + R"(addTo(m, u[3 ..])
print(u)
addTo(u[3 ..], m)
print(u)
)"),
                R"([5, 7, 3, 4, 5]
[5, 7, 3, 9, 12]
)");
    const std::vector<std::pair<std::string, std::string>> cases = {
        {"addTo(m, u[1 .. 2])\n", "`m` and `u[1 .. 2]` overlap"},
        {"addTo(u[1 .. 2], m)\n", "`u[1 .. 2]` and `m` overlap"},
    };
    int number = 0;
    for (const auto& [line, message] : cases) {
        const ProgramRun run = buildAndRun("givenBackMeet" + std::to_string(number++), source + line);
        CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
        CHECK(run.errors.contains(message));
    }
}

// A list of the wrong length written in, known only as the program runs.
TEST(aWrongLengthIntoAWindowGivenBackStops) {
    const ProgramRun run = buildAndRun("givenBackLength", R"(middle(mut u: List[i64]) := u[1 .. 3]
u := [1, 2, 3, 4, 5]
middle(u) = [7, 8]
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK(run.errors.contains("the slice holds 3 elements, but the list written in has 2"));
}
