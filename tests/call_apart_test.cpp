#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"
#include "program_text.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <string>

// A call changing two elements of one list (docs/design/parameters.md): fine when they are two, the program stopped
// when they are one. What is seen while compiling: tests/messages/check/fail_calls_apart.car.

namespace {

const std::string ships = R"(Vec2 := struct
    x: f64
    y: f64

Ship := struct
    position: Vec2
    velocity: Vec2
    fuel: f64 = 10
    give(mut self, mut other: Ship, much: f64) :=
        self.fuel -= much
        other.fuel += much

shipAt(x: f64) := Ship(Vec2(x, 0), Vec2(1, 0))
refuel(mut a: Ship, mut b: Ship) :=
    b.fuel += a.fuel
    a.fuel = 0
trade(mut a: f64, mut b: f64) := a, b = b, a
shift(mut v: Vec2, mut x: f64) :=
    v.y += 1
    x += 2
fleet := [shipAt(0), shipAt(5), shipAt(9)]
)";

// The program stops at its last line, after printing nothing, with this message.
void programStops(const std::string& name, const std::string& source, const std::string& message) {
    const ProgramRun run = buildAndRun(name, source);
    CHECK_EQUAL(run.output, "");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    const std::string first = run.errors.substr(0, run.errors.find('\n'));
    CHECK_EQUAL(first, "error at run time: " + message);
    const auto lines = std::ranges::count(source, '\n');
    CHECK(run.errors.contains("program.car:" + std::to_string(lines) + ":"));
}

void callStops(const std::string& name, const std::string& script, const std::string& message) {
    programStops(name, ships + script, message);
}

// Lists given beside a part of another, or of the same one.
const std::string rows = R"(addAll(mut xs: List[i64], ys: List[i64]) :=
    for y in ys do xs.append(y)
join(mut xs: List[i64], mut ys: List[i64]) :=
    for y in ys do xs.append(y)
    ys.clear()
take(mut xs: List[i64], mut n: i64) :=
    xs.append(n)
    n = 0
give(mut n: i64, mut xs: List[i64]) := take(xs, n)
count(mut n: i64, xs: List[i64]) := n += xs.len()
countAll(mut n: i64, square: List[List[i64]]) := n += square.len()
grid := [[1, 2], [3], [4, 5, 6]]
cubes := [[[1], [2]], [[3], [4]]]
other := [[7], [8]]
)";

// Structs holding lists given beside a part of another, or of the same one.
const std::string holders = R"(Point := struct
    x: i64
Group := struct
    n: i64
    rows: List[(i64, List[i64])]
Ship := struct
    id: i64
    at: Point = Point(0)
    points: List[i64] = [1, 2]
    parts: List[Point] = [Point(1)]
    groups: List[Group] = [Group(1, [(1, [2])])]
    join(mut self, other: Ship) := self.id += other.id
take(mut ship: Ship, mut n: i64) :=
    ship.points.append(n)
    n = 0
peek(ship: Ship, mut n: i64) := n += ship.points.len()
lookRow(ship: Ship, mut row: List[i64]) := row.append(ship.id)
feed(mut ship: Ship, row: List[i64]) := ship.id += row.len()
nudge(mut ship: Ship, mut p: Point) := p.x += ship.id
both(mut a: Ship, mut b: Ship) := a.id += b.id
fleet := [Ship(1), Ship(2)]
)";

void holdersStop(const std::string& name, const std::string& script, const std::string& message) {
    programStops(name, holders + script, message);
}

void rowsStop(const std::string& name, const std::string& script, const std::string& message) {
    programStops(name, rows + script, message);
}

// How many calls of the script check two places while running.
long checksIn(const std::string& script, const std::string& before = ships) {
    const auto front = runFrontEnd(before + script);
    CHECK(front->collector.empty());
    return std::ranges::count_if(programText(front->program, front->names, "script"),
                                 [](const std::string& line) { return line.contains("checkApart"); });
}

} // namespace

TEST(aCallChangesTwoElements) {
    const std::string source = ships + R"(i, j := 0, 2
refuel(fleet[i], fleet[j])
print(fleet[0].fuel, fleet[2].fuel)
fleet[1].give(fleet[j], 4)
print(fleet[1].fuel, fleet[2].fuel)
a := mut fleet[i]
b := mut fleet[last]
refuel(b, a)
print(a.fuel, b.fuel)
refuel(a, fleet[i + 1])
print(a.fuel, fleet[1].fuel)
trade(fleet[i].position.x, fleet[j].position.x)
trade(a.position.y, a.velocity.x)
shift(fleet[i].position, fleet[i].velocity.x)
print(a.position.x, a.position.y, a.velocity.x, b.position.x)
for k in 0 ..< fleet.len() do
    for m in k + 1 ..< fleet.len() do
        fleet[k].give(fleet[m], 1)
print(fleet[0].fuel, fleet[1].fuel, fleet[2].fuel)
grid := [[1.0, 2.0], [3.0, 4.0]]
trade(grid[i][j - 2], grid[i + 1][j - 2])
print(grid)
)";
    CHECK_EQUAL(outputAtEveryLimit("callsApart", source), R"(0.0 20.0
6.0 24.0
24.0 0.0
0.0 30.0
9.0 2.0 2.0 0.0
-2.0 30.0 2.0
[[3.0, 2.0], [1.0, 4.0]]
)");
}

TEST(aCallChangingOneElementTwiceStops) {
    callStops("callSame", "i, j := 2, 2\nrefuel(fleet[i], fleet[j])\n",
              "`refuel` changes both `a` and `b`, but here both are `fleet[2]`");
    callStops("callSameMethod", "i := 1\nfleet[1].give(fleet[i], 3)\n",
              "`give` changes both `self` and `other`, but here both are `fleet[1]`");
    callStops("callSameField", "i := 0\ntrade(fleet[0].position.x, fleet[i].position.x)\n",
              "`trade` changes both `a` and `b`, but here both are `fleet[0].position.x`");
    callStops("callSameLooks", "i := 1\nm := mut fleet[last - 1]\nn := mut fleet[i]\nrefuel(m, n)\n",
              "`refuel` changes both `a` and `b`, but here both are `fleet[1]`");
    callStops("callSameRow", "grid := [[1.5], [2.5]]\ni := 1\ntrade(grid[1][0], grid[i][0])\n",
              "`trade` changes both `a` and `b`, but here both are `grid[i][0]`");
    callStops("callSameBrackets", "i := 1\nrefuel((fleet[1]), (fleet[i]))\n",
              "`refuel` changes both `a` and `b`, but here `(fleet[1])` and `(fleet[i])` are the same place");
    callStops("callSamePart", "i := 1\nshift(fleet[1].position, fleet[i].position.y)\n",
              "`shift` changes both `v` and `x`, but here `fleet[i].position.y` is part of `fleet[1].position`");
}

// A loop's look, or one an `if` picked, is told by its name, as no line says which element it is.
TEST(aCallChangingOneElementTwiceByNamesStops) {
    callStops("callSameLoop", "for m in mut fleet do\n    for n in mut fleet do refuel(m, n)\n",
              "`refuel` changes both `a` and `b`, but here `m` and `n` are the same place");
    callStops("callSamePicked", R"(m := mut fleet[0]
if fleet.len() > 2 then
    n := mut fleet[0]
else
    n := mut fleet[1]
refuel(m, n)
)",
              "`refuel` changes both `a` and `b`, but here `m` and `n` are the same place");
    callStops("callSamePickedField", R"(pair := (1.5, 2.5)
m := if fleet.len() > 2 then mut pair[1] else mut pair[0]
trade(m, pair[1])
)",
              "`trade` changes both `a` and `b`, but here `m` and `pair[1]` are the same place");
    callStops("callPickedPart", R"(ship := shipAt(1)
m := if fleet.len() > 2 then mut ship.position else mut ship.velocity
shift(m, ship.position.y)
)",
              "`shift` changes both `v` and `x`, but here one of `m` and `ship.position.y` is part of the other");
}

// The same `i` in both lines, another number by then.
TEST(looksMadeBeforeAndAfterAPositionChangesAreTwo) {
    const std::string source = ships + R"(i := 0
m := mut fleet[i]
i = 1
n := mut fleet[i]
refuel(m, n)
print(fleet[0].fuel, fleet[1].fuel)
)";
    CHECK_EQUAL(outputAtEveryLimit("callsMoved", source), "0.0 20.0\n");
}

TEST(aPickedLookPassedBesideAnotherPlaceIsFine) {
    const std::string source = ships + R"(pair := (1.5, 2.5)
m := if fleet.len() > 5 then mut pair[1] else mut pair[0]
trade(m, pair[1])
print(pair)
n := if fleet.len() > 5 then mut fleet[0] else mut fleet[1]
refuel(n, fleet[0])
print(fleet[0].fuel, n.fuel)
ship := shipAt(1)
v := if fleet.len() > 5 then mut ship.position else mut ship.velocity
shift(v, ship.position.y)
print(ship.position.y, ship.velocity.y)
)";
    CHECK_EQUAL(outputAtEveryLimit("callsPicked", source), "(2.5, 1.5)\n20.0 0.0\n2.0 1.0\n");
}

// What the line itself shows to be apart costs nothing.
TEST(onlyACallThatMayMeetIsChecked) {
    CHECK_EQUAL(checksIn("i, j := 0, 1\nrefuel(fleet[i], fleet[j])\n"), 1);
    CHECK_EQUAL(checksIn("refuel(fleet[0], fleet[1])\n"), 0);
    CHECK_EQUAL(checksIn("m := mut fleet[0]\nn := mut fleet[1]\nrefuel(m, n)\n"), 0);
    CHECK_EQUAL(checksIn("i, j := 0, 1\ntrade(fleet[i].fuel, fleet[j].position.x)\n"), 0);
    CHECK_EQUAL(checksIn("other := [shipAt(1)]\ni := 0\nrefuel(fleet[i], other[i])\n"), 0);
    CHECK_EQUAL(checksIn("ship := shipAt(1)\ni := 0\nrefuel(fleet[i], ship)\n"), 0);
}

// Whether the built program holds the message of a check, which goes with the check when LLVM sees it never fails.
bool keepsItsCheck(const std::string& name, const std::string& script, const std::string& before = ships) {
    const Built built = build(name, before + script);
    CHECK(built.succeeded);
    std::ifstream file(built.executable, std::ios::binary);
    const std::string bytes{std::istreambuf_iterator<char>(file), {}};
    CHECK(!bytes.empty());
    return bytes.contains("changes both");
}

// A loop over pairs, or one skipping `i == j`, pays nothing for the check (measured, docs/BUILDLOG.md).
TEST(aLoopOverPairsDropsItsCheck) {
    const std::string grow = "for n in 0 ..< 50 do fleet.append(shipAt(n))\n";
    CHECK(!keepsItsCheck("pairLoop", grow + R"(for i in 0 ..< fleet.len() do
    for j in i + 1 ..< fleet.len() do
        refuel(fleet[i], fleet[j])
print(fleet[0].fuel)
)"));
    CHECK(!keepsItsCheck("skipLoop", grow + R"(for i in 0 ..< fleet.len() do
    for j in 0 ..< fleet.len() do
        if i != j then
            refuel(fleet[i], fleet[j])
print(fleet[0].fuel)
)"));
    CHECK(keepsItsCheck("everyLoop", grow + R"(for i in 0 ..< fleet.len() do
    for j in 0 ..< fleet.len() do
        refuel(fleet[i], fleet[j])
print(fleet[0].fuel)
)"));
}

TEST(aCallGetsAListAndAPartOfAnother) {
    const std::string source = rows + R"(i, j := 0, 1
addAll(grid[i], grid[j])
take(grid[i], grid[j][0])
count(grid[j][0], grid[i])
print(grid)
join(grid[i], grid[j + 1])
print(grid)
row := mut grid[i]
cell := mut grid[j][0]
take(row, cell)
for x in mut grid[j] do count(x, grid[i])
print(grid)
take(cubes[i][1], cubes[j][1][0])
countAll(cubes[i][0][0], cubes[j])
for square in mut cubes[j] do
    for x in mut square do countAll(x, cubes[i])
print(cubes)
)";
    CHECK_EQUAL(outputAtEveryLimit("rowsApart", source), R"([[1, 2, 3, 3], [4], [4, 5, 6]]
[[1, 2, 3, 3, 4, 5, 6], [4], []]
[[1, 2, 3, 3, 4, 5, 6, 4], [8], []]
[[[3], [2, 4]], [[5], [2]]]
)");
}

// Two empty lists have no elements to compare, so it is where the lists themselves lie that counts.
TEST(aCallGettingAListAndAPartOfItStops) {
    rowsStop("rowsSame", "i := 1\naddAll(grid[1], grid[i])\n",
             "`addAll` changes `xs` and looks at `ys`, but here both are `grid[1]`");
    rowsStop("rowsEmpty", "i := 1\ngrid[1].clear()\naddAll(grid[1], grid[i])\n",
             "`addAll` changes `xs` and looks at `ys`, but here both are `grid[1]`");
    rowsStop("rowsJoined", "i := 2\njoin(grid[i], grid[last])\n",
             "`join` changes both `xs` and `ys`, but here both are `grid[2]`");
    rowsStop("rowsPart", "i := 1\ntake(grid[i], grid[1][0])\n",
             "`take` changes both `xs` and `n`, but here `grid[1][0]` is part of `grid[i]`");
    rowsStop("rowsGiven", "i := 1\ngive(grid[i][0], grid[1])\n",
             "`give` changes both `n` and `xs`, but here `grid[i][0]` is part of `grid[1]`");
    rowsStop("rowsLooked", "i := 1\ncount(grid[i][0], grid[1])\n",
             "`count` changes `n` and looks at `xs`, but here `grid[i][0]` is part of `grid[1]`");
    rowsStop("rowsLook", "i := 1\ncell := mut grid[1][0]\ntake(grid[i], cell)\n",
             "`take` changes both `xs` and `n`, but here `cell` is part of `grid[i]`");
    rowsStop("rowsLoop", "i := 2\nfor x in mut grid[2] do count(x, grid[i])\n",
             "`count` changes `n` and looks at `xs`, but here `x` is part of `grid[i]`");
}

// The part lies two lists deep in the other, so its own address says nothing of it.
TEST(aPartOfARowInsideTheListStops) {
    rowsStop("deepPart", "i := 1\ncountAll(cubes[1][0][0], cubes[i])\n",
             "`countAll` changes `n` and looks at `square`, but here `cubes[1][0][0]` is part of `cubes[i]`");
    rowsStop("deepLook", "i := 1\nsquare := mut cubes[1]\ncell := mut square[0][0]\ncountAll(cell, cubes[i])\n",
             "`countAll` changes `n` and looks at `square`, but here `cell` is part of `cubes[i]`");
    rowsStop("deepLoop", R"(i := 0
for square in mut cubes do
    for row in mut square do
        for x in mut row do countAll(x, cubes[i])
)",
             "`countAll` changes `n` and looks at `square`, but here `x` is part of `cubes[i]`");
}

// Which list or which part an `if` picked is compared, not all it might have.
TEST(aPickedListOrPartIsCompared) {
    const std::string pickedRow = "row := if grid.len() > 2 then mut grid[0] else mut grid[1]\n";
    const std::string pickedCell = "cell := if grid.len() > 2 then mut cubes[0][1][0] else mut cubes[1][0][0]\n";
    const std::string source = rows + pickedRow + pickedCell + R"(take(row, grid[1][0])
addAll(row, grid[1])
countAll(cell, cubes[1])
if grid.len() > 5 then
    square := mut cubes[0]
else
    square := mut cubes[1]
inside := mut square[1][0]
countAll(inside, cubes[0])
addAll(grid[2], if grid.len() > 5 then grid[2] else other[0])
print(grid, cubes)
)";
    CHECK_EQUAL(outputAtEveryLimit("rowsPicked", source),
                "[[1, 2, 3, 0], [0], [4, 5, 6, 7]] [[[1], [4]], [[3], [6]]]\n");
    rowsStop("pickedRow", pickedRow + "take(row, grid[0][1])\n",
             "`take` changes both `xs` and `n`, but here `grid[0][1]` is part of `row`");
    rowsStop("pickedSame", pickedRow + "addAll(row, grid[0])\n",
             "`addAll` changes `xs` and looks at `ys`, but here `row` and `grid[0]` are the same place");
    rowsStop("pickedCell", pickedCell + "countAll(cell, cubes[0])\n",
             "`countAll` changes `n` and looks at `square`, but here `cell` is part of `cubes[0]`");
    rowsStop("pickedWhole", R"(cell := if grid.len() > 2 then mut cubes[0][1][0] else mut other[0][0]
take(cubes[0][1], cell)
)",
             "`take` changes both `xs` and `n`, but here `cell` is part of `cubes[0][1]`");
    rowsStop("pickedBefore", R"(if grid.len() > 2 then
    square := mut cubes[0]
else
    square := mut cubes[1]
cell := mut square[1][0]
countAll(cell, cubes[0])
)",
             "`countAll` changes `n` and looks at `square`, but here `cell` is part of `cubes[0]`");
}

// A choice with no name looks at rows through a name of its own for each side, and an `if` may pick from what one
// before it picked.
TEST(aPartPickedThroughNamesIsCompared) {
    const std::string functions =
        rows + R"(addRow(mut square: List[List[i64]], row: List[i64]) := square.append(row.copy())
)";
    const std::string picks = R"(row := mut cubes[1][0]
if grid.len() > 5 then
    square := mut cubes[0]
else
    square := mut cubes[1]
if grid.len() > 2 then
    cell := mut square[0][0]
else
    cell := mut other[0][0]
)";
    CHECK_EQUAL(outputAtEveryLimit("namedPicks", functions + picks + R"(countAll(cell, cubes[0])
addRow(cubes[0], if grid.len() > 2 then row else other[0])
addRow(cubes[0], if grid.len() > 5 then cubes[0][1] else other[0])
print(cubes)
)"),
                "[[[1], [2], [5], [7]], [[5], [4]]]\n");
    programStops(
        "namedPick", functions + picks + "addRow(cubes[1], if grid.len() > 2 then row else other[0])\n",
        "`addRow` changes `square` and looks at `row`, but here `if grid.len() > 2 then row else other[0]` is " "part " "of " "`cubes[" "1]`");
    programStops("pickOfPick", functions + picks + "countAll(cell, cubes[1])\n",
                 "`countAll` changes `n` and looks at `square`, but here `cell` is part of `cubes[1]`");
}

TEST(aListInAFieldIsCompared) {
    const std::string ships = rows + R"(Ship := struct
    id: i64
    points: List[i64]
move(mut ships: List[Ship], i: i64, j: i64) -> bool :=
    take(ships[i].points, ships[j].points[0])
    return ships[j].points[0] == 0
fleet := [Ship(1, [1]), Ship(2, [2, 3])]
)";
    CHECK_EQUAL(outputAtEveryLimit("fieldsApart", ships + R"(print(fleet.len() > 1 and move(fleet, 0, 1))
count(fleet[0].id, fleet[0].points)
i := 1
count(fleet[i].id, fleet[1].points)
for ship in mut fleet do count(ship.id, fleet[i].points)
print(fleet)
)"),
                "true\n[Ship(id = 5, points = [1, 2]), Ship(id = 6, points = [0, 3])]\n");
    programStops("fieldPart", ships + "i := 1\nship := mut fleet[1]\ntake(fleet[i].points, ship.points[0])\n",
                 "`take` changes both `xs` and `n`, but here `ship.points[0]` is part of `fleet[i].points`");
}

TEST(onlyAListThatMayHoldThePartIsChecked) {
    CHECK_EQUAL(checksIn("i, j := 0, 1\ntake(grid[i], grid[j][0])\n", rows), 1);
    CHECK_EQUAL(checksIn("i, j := 0, 1\naddAll(grid[i], grid[j])\n", rows), 1);
    CHECK_EQUAL(checksIn("take(grid[0], grid[1][0])\n", rows), 0);
    CHECK_EQUAL(checksIn("i := 0\ntake(grid[i], other[i][0])\n", rows), 0);
    CHECK_EQUAL(checksIn("cell := mut grid[1][0]\ntake(grid[0], cell)\n", rows), 0);
}

TEST(aLoopOverPairsOfRowsDropsItsCheck) {
    const std::string grow = "for n in 0 ..< 50 do grid.append([n])\n";
    CHECK(!keepsItsCheck("rowLoop", grow + R"(for i in 0 ..< grid.len() do
    for j in 0 ..< grid.len() do
        if i != j then
            take(grid[i], grid[j][0])
print(grid[0][0])
)",
                         rows));
    CHECK(keepsItsCheck("everyRowLoop", grow + R"(for i in 0 ..< grid.len() do
    for j in 0 ..< grid.len() do
        take(grid[i], grid[j][0])
print(grid[0][0])
)",
                        rows));
}

TEST(aCallGetsAStructHoldingListsAndAPartOfAnother) {
    CHECK_EQUAL(outputAtEveryLimit("holdersApart", holders + R"(i, j := 0, 1
take(fleet[i], fleet[j].points[0])
peek(fleet[i], fleet[j].points[0])
peek(fleet[i], fleet[j].id)
lookRow(fleet[i], fleet[j].points)
lookRow(fleet[i], fleet[j].groups[0].rows[0][1])
feed(fleet[i], fleet[j].points)
nudge(fleet[j], fleet[i].parts[0])
nudge(fleet[j], fleet[i].at)
both(fleet[i], fleet[j])
fleet[i].join(fleet[j])
for ship in fleet do print(ship.id, ship.at, ship.points, ship.parts, ship.groups)
p := if i == 0 then mut fleet[0].at else mut fleet[1].parts[0]
nudge(fleet[j], p)
ship := if i == 1 then mut fleet[0] else mut fleet[1]
take(ship, fleet[0].points[0])
print(fleet[0].at, fleet[1].points)
)"),
                R"(14 Point(x = 5) [1, 2, 1] [Point(x = 6)] [Group(n = 1, rows = [(1, [2])])]
5 Point(x = 0) [3, 2, 1] [Point(x = 1)] [Group(n = 1, rows = [(1, [2, 1])])]
Point(x = 10) [3, 2, 1, 1]
)");
}

TEST(aCallGettingAStructHoldingListsAndAPartOfItStops) {
    const std::string changesBoth = "`take` changes both `ship` and `n`, but here ";
    holdersStop("holderElement", "i := 1\ntake(fleet[1], fleet[i].points[0])\n",
                changesBoth + "`fleet[i].points[0]` is part of `fleet[1]`");
    holdersStop("holderField", "i := 1\ntake(fleet[1], fleet[i].id)\n",
                changesBoth + "`fleet[i].id` is part of `fleet[1]`");
    holdersStop("holderDeep", "i := 1\ntake(fleet[1], fleet[i].groups[0].rows[0][1][0])\n",
                changesBoth + "`fleet[i].groups[0].rows[0][1][0]` is part of `fleet[1]`");
    holdersStop("holderRow", "i := 1\nlookRow(fleet[1], fleet[i].points)\n",
                "`lookRow` changes `row` and looks at `ship`, but here `fleet[i].points` is part of `fleet[1]`");
    holdersStop("holderFeed", "i := 1\nfeed(fleet[i], fleet[1].points)\n",
                "`feed` changes `ship` and looks at `row`, but here `fleet[1].points` is part of `fleet[i]`");
    holdersStop("holderSame", "i := 1\nfleet[i].join(fleet[1])\n",
                "`join` changes `self` and looks at `other`, but here both are `fleet[1]`");
    holdersStop("holderLoop", "for ship in mut fleet do take(ship, fleet[0].points[0])\n",
                changesBoth + "`fleet[0].points[0]` is part of `ship`");
}

// One branch's place lies in the struct itself, the other's in a block of its list.
TEST(aPickedPartOfAStructHoldingListsIsCompared) {
    const std::string picked = "p := if fleet.len() > 5 then mut fleet[1].at else mut fleet[1].parts[0]\n";
    const std::string meets = "`nudge` changes both `ship` and `p`, but here `p` is part of ";
    holdersStop("holderPickedElement", "i := 1\n" + picked + "nudge(fleet[i], p)\n", meets + "`fleet[i]`");
    holdersStop("holderPickedField",
                "p := if fleet.len() > 1 then mut fleet[1].at else mut fleet[1].parts[0]\ni := 1\nnudge(fleet[i], p)\n",
                meets + "`fleet[i]`");
    holdersStop("holderPickedLook", picked + "ship := mut fleet[1]\nnudge(ship, p)\n", meets + "`ship`");
    CHECK_EQUAL(
        outputAtEveryLimit("holderPickedFine", holders + picked + "nudge(fleet[0], p)\nprint(fleet[1].parts)\n"),
        "[Point(x = 2)]\n");
}

TEST(onlyAStructThatMayHoldThePartIsChecked) {
    CHECK_EQUAL(checksIn("i, j := 0, 1\ntake(fleet[i], fleet[j].points[0])\n", holders), 1);
    CHECK_EQUAL(checksIn("i, j := 0, 1\nnudge(fleet[i], fleet[j].at)\n", holders), 1);
    CHECK_EQUAL(checksIn("take(fleet[0], fleet[1].points[0])\n", holders), 0);
    CHECK_EQUAL(checksIn("i := 0\nother := fleet.copy()\ntake(fleet[i], other[i].points[0])\n", holders), 0);
}
