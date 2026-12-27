#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"
#include "program/last_uses.h"
#include "program_text.h"

#include <format>
#include <string>
#include <vector>

// A list's memory is freed right after its last use (the user's rule, docs/design/memory.md): where each free goes,
// and programs whose checked heap finds nothing left, nothing freed twice and nothing read after it was freed.

namespace {

std::string ownerText(const program::ListOwner& owner) {
    return owner.local ? std::format("L{}", owner.local->value) : std::format("%{}", owner.made.value);
}

// Each free as the instruction it follows and what it frees, `3: print %2 | L0`; one on the path that skips a right
// side or an `if` without an `else` as `skipping 3: … | L0`, and a way leaving a list empty as `empty from 3: … | L0`.
Lines frees(const std::string& source, std::string_view functionName = "script") {
    const std::unique_ptr<FrontEnd> front = runFrontEnd(source);
    REQUIRE(front->collector.empty());
    const Lines text = programText(front->program, front->names, functionName);
    const program::Function* function = nullptr;
    for (const program::Function& candidate : front->program.functions) {
        if (functionName == "script" ? &candidate == &front->program.functions[front->program.script]
                                     : front->names.text(candidate.name) == functionName) {
            function = &candidate;
        }
    }
    REQUIRE(function != nullptr);
    const program::LastUses found = program::findLastUses(front->program, *function);
    Lines lines;
    for (const program::LastUse& last : found.after) {
        lines.push_back(std::format("{} | {}", text[last.at.value], ownerText(last.owner)));
    }
    for (const program::LastUse& last : found.whenSkipped) {
        lines.push_back(std::format("skipping {} | {}", text[last.at.value], ownerText(last.owner)));
    }
    for (const program::LastUse& empty : found.empty) {
        lines.push_back(std::format("empty from {} | {}", text[empty.at.value], ownerText(empty.owner)));
    }
    return lines;
}

// Runs the program on a checked heap: its output, with no leak, double free or write after a free.
std::string cleanOutput(const std::string& testName, const std::string& source) {
    const ProgramRun run = buildAndRun(testName, source);
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
    return run.output;
}

} // namespace

TEST(aListIsFreedRightAfterItsLastUse) {
    CHECK_EQUAL(frees("xs := [1.5, 2.5]\nprint(xs[0])\nprint(7)\n"), (Lines{"6: listElement f64 %4 | L0"}));
    // Changing it is a use; so is asking for room.
    CHECK_EQUAL(frees("xs := [1.5]\nxs.append(2.5)\nprint(7)\n"), (Lines{"4: appendToList %0 | L0"}));
    // Never used: freed as soon as it is made.
    CHECK_EQUAL(frees("xs := [1.5]\nprint(7)\n"), (Lines{"2: writeLocal L0 %1 | L0"}));
    // With no name: after the value that takes it.
    CHECK_EQUAL(frees("print([1.5, 2.5].len())\nprint(7)\n"), (Lines{"3: listLength i64 %2 | %2"}));
}

// A struct read from a list may be its place there, so the list outlives what uses it; a number read from it is out.
TEST(aListIsFreedAfterItsElementIsUsed) {
    const std::string ball = "Ball := struct\n    x: f64\n    grow(mut self) := self.x += 1\nsize(b: Ball) := b.x\n";
    CHECK_EQUAL(frees(ball + "bs := [Ball(1)]\nprint(size(bs[0]))\nprint(7)\n"), (Lines{"7: call f64 size %6 | L0"}));
    CHECK_EQUAL(frees(ball + "bs := [Ball(1)]\nbs[0].grow()\nprint(7)\n"), (Lines{"9: call Ball.grow %8 | L0"}));
    CHECK_EQUAL(frees(ball + "bs := [Ball(1)]\nprint(bs[0].x)\nprint(7)\n"), (Lines{"7: tuplePart f64 %6[0] | L0"}));
}

// A moved list's free is its new variable's. The old one is left empty by the move, so its own free, where its last
// use is, does nothing; a copy is a list of its own.
TEST(aMovedListIsFreedByItsNewVariable) {
    CHECK_EQUAL(frees("xs := [1.5]\nys := xs\nprint(ys[0])\n"),
                (Lines{"3: takeLocal List[f64] L0 | L0", "7: listElement f64 %5 | L1"}));
    CHECK_EQUAL(frees("xs := [1.5]\nys := xs.copy()\nprint(ys[0])\n"),
                (Lines{"4: copyList List[f64] %3 | L0", "8: listElement f64 %6 | L1"}));
    CHECK_EQUAL(frees("xs := [1.5]\nprint(xs.copy().len())\n"),
                (Lines{"4: copyList List[f64] %3 | L0", "5: listLength i64 %4 | %4"}));
}

// Each `=` starts a new list, so the old one goes after its own last use, not where the new one comes.
TEST(aReplacedListIsFreedAfterItsOwnLastUse) {
    CHECK_EQUAL(frees("xs := [1.5]\nprint(xs[0])\nprint(7)\nxs = [2.5]\nprint(xs[0])\n"),
                (Lines{"5: listElement f64 %3 | L0", "14: listElement f64 %12 | L0"}));
    // Written before it is read in each round, so no round needs the last one's.
    CHECK_EQUAL(frees(R"(f(x: f64) :=
    row := [x]
    for i in 0 ..< 3 do
        row = [x]
        print(row[0])
    print(7)
f(1)
)",
                      "f"),
                (Lines{"2: writeLocal L1 %1 | L1", "12: listElement f64 %10 | L1"}));
    // Read before it is written, so each round frees the last one's, and the end the newest.
    CHECK_EQUAL(frees(R"(f(x: f64) :=
    row := [x]
    for i in 0 ..< 3 do
        print(row[0])
        row = [x]
    print(7)
f(1)
)",
                      "f"),
                (Lines{"9: listElement f64 %7 | L1", "14: loopEnd | L1"}));
}

TEST(aBranchThatNeverUsesAListFreesItAtItsStart) {
    CHECK_EQUAL(frees(R"(f(windy: bool) :=
    xs := [1.5]
    if windy then
        print(xs[0])
    else
        print(7)
    print(8)
f(true)
)",
                      "f"),
                (Lines{"7: listElement f64 %5 | L1", "9: elseStart | L1"}));
    CHECK_EQUAL(frees(R"(f(windy: bool) :=
    xs := [1.5]
    if windy then
        print(xs[0])
    print(8)
f(true)
)",
                      "f"),
                (Lines{"7: listElement f64 %5 | L1", "skipping 9: ifEnd | L1"}));
}

TEST(aRightSideOrAChoiceFreesOnBothPaths) {
    CHECK_EQUAL(frees(R"(f(windy: bool) :=
    xs := [1.5]
    print(windy and xs[0] > 1)
f(true)
)",
                      "f"),
                (Lines{"7: listElement f64 %5 | L1", "skipping 4: andStart %3 | L1"}));
    CHECK_EQUAL(frees(R"(f(windy: bool) :=
    xs := [1.5]
    print(if windy then xs[0] else 2.5)
f(true)
)",
                      "f"),
                (Lines{"7: listElement f64 %5 | L1", "8: choiceElse | L1"}));
}

TEST(aLoopFreesAListFromOutsideAfterItsLastRound) {
    CHECK_EQUAL(frees(R"(xs := [1.5]
for i in 0 ..< 3 do
    print(xs[0])
print(7)
)"),
                (Lines{"11: loopEnd | L0"}));
    // Made inside, it is freed every round.
    CHECK_EQUAL(frees(R"(for i in 0 ..< 3 do
    xs := [1.5]
    print(xs[0])
print(7)
)"),
                (Lines{"9: listElement f64 %7 | L1"}));
    // Looped over with no name.
    CHECK_EQUAL(frees(R"(for x in [1.5, 2.5] do
    print(x)
print(7)
)"),
                (Lines{"6: loopEnd | %2"}));
}

TEST(leavingEarlyFreesWhatIsLeft) {
    CHECK_EQUAL(frees(R"(f(n: i64) -> f64 :=
    xs := [1.5]
    for i in 0 ..< n do
        ys := [2.5]
        if i == 3 then
            break
        if i == 4 then
            return 0.5
        print(ys[0])
    return xs[0]
print(f(1))
)",
                      "f"),
                (Lines{"13: ifStart %12 | L3", "19: ifStart %18 | L1", "19: ifStart %18 | L3",
                       "25: listElement f64 %23 | L3", "30: listElement f64 %28 | L1"}));
}

// A body that always returns never comes round to the code after the loop, so it frees what only that code uses.
TEST(aLoopThatAlwaysReturnsFreesWhatComesAfterIt) {
    const std::string source = R"(f(n: i64) -> f64 :=
    xs := [1.5]
    while n > 0 do
        return 0.5
    return xs[0]
print(f(1), f(0))
)";
    CHECK_EQUAL(frees(source, "f"), (Lines{"7: exitUnless %6 | L1", "13: listElement f64 %11 | L1"}));
    CHECK_EQUAL(cleanOutput("freeAlwaysReturns", source), "0.5 1.5\n");
}

// Every way a list's life can end, each run taking both sides.
TEST(everyPathFreesItsListsOnce) {
    CHECK_EQUAL(cleanOutput("freeBranches", R"(f(windy: bool) -> f64 :=
    xs := [1.5, 2.5]
    unused := [9.5]
    if windy then
        ys := [xs[0], 4.0]
        return ys[1]
    elif xs[1] > 100 then
        return 0.0
    both := [1, 2]
    if both.len() == 2 then
        print(both[1])
    print(windy or xs[1] > 2)
    print(if not windy then xs[0] else 3.5)
    return 6.5
print(f(true))
print(f(false))
g(a: bool) :=
    xs := [1.5]
    print(a and xs[0] > 1)
g(true)
g(false)
h(a: bool) :=
    if a then
        xs := [1, 2]
    else
        xs := [3, 4, 5]
    print(xs.len())
h(true)
h(false)
)"),
                "4.0\n2\ntrue\n1.5\n6.5\ntrue\nfalse\n2\n3\n");
}

TEST(everyLoopFreesItsListsOnce) {
    CHECK_EQUAL(cleanOutput("freeLoops", R"(find(wanted: f64) -> i64 :=
    heights := [1.5, 2.5, 4.0]
    place := 0
    for h in heights do
        pair := [h, wanted]
        if pair[0] == pair[1] then
            return place
        for x in [1, 2, 3] do
            if x == 2 then continue
            if x == 3 then break
            place += x
    return -heights.len()
print(find(1.5), find(4.0), find(7.0))
xs := [0]
n := 0
while xs.len() < 50 do
    xs.append(n)
    row := []
    for k in 0 ..< 20 do
        row.append(k * 0.5)
    n += 1
    if n % 2 == 0 then continue
    if n > 30 then break
    if n == 1 then print(row[last])
print(xs[last])
for a in [1, 2] do
    for b in [10, 20] do
        if b == 20 then break
        print(a + b)
none := []
none.append(1)
none.clear()
none.shrinkToFit()
again := [1.5]
for i in 0 ..< 100 do again.append(i)
print(again[100])
while true do
    inner := [5]
    if inner[0] == 5 then break
)"),
                "0 2 -3\n9.5\n30\n11\n12\n99.0\n");
}

// A list freed early gives its memory to the next one, and what was read from it stays.
TEST(whatWasReadFromAFreedListStays) {
    CHECK_EQUAL(cleanOutput("freeReuse", R"(total := 0.0
for i in 0 ..< 10000 do
    a := [i -> f64, 1.5]
    x := a[0]
    b := [7.5, 8.5]
    total += x + b[0]
print(total)
)"),
                "50070000.0\n");
}

// A list made in one branch is freed once, after the `if`; the other branch leaves it empty, and only that one.
TEST(aListMadeInOneBranchIsLeftEmptyInTheOther) {
    CHECK_EQUAL(frees(R"(grid := [[1.5]]
if grid.len() > 1 then
    row := grid[0]
else
    row := [2.5]
print(row)
)"),
                (Lines{"19: print %18 | L0", "19: print %18 | L2", "empty from 8: ifStart %7 | L2"}));
}

// A choice's value may lie in a list only one side made, freed once the value is done with, whichever side ran.
TEST(aListOnlyOneSideOfAChoiceMakesIsFreed) {
    CHECK_EQUAL(outputAtEveryLimit("choiceListOneSide", R"(Big := struct
    a: f64
    b: f64
    c: f64

kept := Big(1, 2, 3)
for n in 0 ..< 3 do
    print(if n % 2 == 0 then [Big(n -> f64, 5, 6)][0] else kept)
    print(if n % 2 == 0 then kept else [Big(n -> f64, 5, 6)][0])
    big := if n == 1 then [Big(n -> f64, 7, 8)][0] else [Big(n -> f64, 9, 10)][0]
    print(big)
)"),
                R"(Big(a = 0.0, b = 5.0, c = 6.0)
Big(a = 1.0, b = 2.0, c = 3.0)
Big(a = 0.0, b = 9.0, c = 10.0)
Big(a = 1.0, b = 2.0, c = 3.0)
Big(a = 1.0, b = 5.0, c = 6.0)
Big(a = 1.0, b = 7.0, c = 8.0)
Big(a = 2.0, b = 5.0, c = 6.0)
Big(a = 1.0, b = 2.0, c = 3.0)
Big(a = 2.0, b = 9.0, c = 10.0)
)");
}

// The branches of nested `if`s name one variable, whichever of them holds the inner `if`.
TEST(aListNamedInNestedIfsIsFreedOnce) {
    CHECK_EQUAL(cleanOutput("freeNestedIfs", R"(for n in 0 ..< 5 do
    if n == 0 then
        row := [1.5]
    else
        if n == 1 then
            row := [2.5]
        else
            if n == 2 then
                row := [3.5]
            else
                row := [4.5]
    row.append(9)
    moved := row
    if n < 3 then
        if n < 2 then
            row = [5.5]
        else
            row = moved.copy()
    else
        row = [6.5]
    print(n, moved, row)
)"),
                R"(0 [1.5, 9.0] [5.5]
1 [2.5, 9.0] [5.5]
2 [3.5, 9.0] [3.5, 9.0]
3 [4.5, 9.0] [6.5]
4 [4.5, 9.0] [6.5]
)");
}

// A plain heap frees them too, and a program built without freeing runs the same until its report.
TEST(freeingChangesNoOutput) {
    const std::string source = "xs := [1.5]\nfor i in 0 ..< 100 do xs.append(i)\nprint(xs[last])\n";
    pipeline::Settings plain;
    plain.lower.checkedHeap = false;
    const ProgramRun unchecked = buildAndRun("freePlainHeap", source, {}, plain);
    CHECK_EQUAL(unchecked.output, "99.0\n");
    CHECK_EQUAL(unchecked.exitCode, 0);
    const ProgramRun leaking = buildAndRun("freeNothing", source, {}, withoutFreeing());
    CHECK_EQUAL(leaking.output, "99.0\n");
    CHECK_EQUAL(leaking.exitCode, leakExitCode);
}
