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
    give(self: mut, other: mut Ship, much: f64) :=
        self.fuel -= much
        other.fuel += much

shipAt(x: f64) := Ship(Vec2(x, 0), Vec2(1, 0))
refuel(a: mut Ship, b: mut Ship) :=
    b.fuel += a.fuel
    a.fuel = 0
trade(a: mut f64, b: mut f64) := a, b = b, a
shift(v: mut Vec2, x: mut f64) :=
    v.y += 1
    x += 2
fleet := [shipAt(0), shipAt(5), shipAt(9)]
)";

// The script stops at its last line, after printing nothing, with this message.
void callStops(const std::string& name, const std::string& script, const std::string& message) {
    const ProgramRun run = buildAndRun(name, ships + script);
    CHECK_EQUAL(run.output, "");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    const std::string first = run.errors.substr(0, run.errors.find('\n'));
    CHECK_EQUAL(first, "error at run time: " + message);
    const auto lines = std::ranges::count(ships + script, '\n');
    CHECK(run.errors.contains("program.car:" + std::to_string(lines) + ":"));
}

// How many calls of the script check two places while running.
long checksIn(const std::string& script) {
    const auto front = runFrontEnd(ships + script);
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
for k in 0 ..< len(fleet):
    for m in k + 1 ..< len(fleet):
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
    callStops("callSameLoop", "for m in mut fleet:\n    for n in mut fleet: refuel(m, n)\n",
              "`refuel` changes both `a` and `b`, but here `m` and `n` are the same place");
    callStops("callSamePicked", R"(m := mut fleet[0]
if len(fleet) > 2:
    n := mut fleet[0]
else:
    n := mut fleet[1]
refuel(m, n)
)",
              "`refuel` changes both `a` and `b`, but here `m` and `n` are the same place");
    callStops("callSamePickedField", R"(pair := (1.5, 2.5)
m := if len(fleet) > 2 then mut pair[1] else mut pair[0]
trade(m, pair[1])
)",
              "`trade` changes both `a` and `b`, but here `m` and `pair[1]` are the same place");
    callStops("callPickedPart", R"(ship := shipAt(1)
m := if len(fleet) > 2 then mut ship.position else mut ship.velocity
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
m := if len(fleet) > 5 then mut pair[1] else mut pair[0]
trade(m, pair[1])
print(pair)
n := if len(fleet) > 5 then mut fleet[0] else mut fleet[1]
refuel(n, fleet[0])
print(fleet[0].fuel, n.fuel)
ship := shipAt(1)
v := if len(fleet) > 5 then mut ship.position else mut ship.velocity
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
bool keepsItsCheck(const std::string& name, const std::string& script) {
    const Built built = build(name, ships + script);
    CHECK(built.succeeded);
    std::ifstream file(built.executable, std::ios::binary);
    const std::string bytes{std::istreambuf_iterator<char>(file), {}};
    CHECK(!bytes.empty());
    return bytes.contains("changes both");
}

// A loop over pairs, or one skipping `i == j`, pays nothing for the check (measured, docs/BUILDLOG.md).
TEST(aLoopOverPairsDropsItsCheck) {
    const std::string grow = "for n in 0 ..< 50: fleet.append(shipAt(n))\n";
    CHECK(!keepsItsCheck("pairLoop", grow + R"(for i in 0 ..< len(fleet):
    for j in i + 1 ..< len(fleet):
        refuel(fleet[i], fleet[j])
print(fleet[0].fuel)
)"));
    CHECK(!keepsItsCheck("skipLoop", grow + R"(for i in 0 ..< len(fleet):
    for j in 0 ..< len(fleet):
        if i != j:
            refuel(fleet[i], fleet[j])
print(fleet[0].fuel)
)"));
    CHECK(keepsItsCheck("everyLoop", grow + R"(for i in 0 ..< len(fleet):
    for j in 0 ..< len(fleet):
        refuel(fleet[i], fleet[j])
print(fleet[0].fuel)
)"));
}
