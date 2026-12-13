#include "test.h"

#include "build_helpers.h"

#include <string>

// A look named in every branch of an `if` and used after it (docs/design/memory.md): it means the place that was
// picked, changes it if every branch says `mut`, and else only reads. Every program runs on a checked heap, which finds
// a list never freed, freed twice, or written after it was freed. Messages:
// tests/messages/check/fail_branch_looks.car.

namespace {

const std::string ships = R"(Ship := struct
    name: i64
    speed: f64

Fleet := struct
    id: i64
    speeds: List[f64] = []

)";

} // namespace

TEST(aPickedElementIsChangedAfterTheIf) {
    CHECK_EQUAL(outputAtEveryLimit("branchLookElement", ships + R"(ships := [Ship(1, 10), Ship(2, 20)]
boats := [Ship(3, 30)]
for n in 0 ..< 3:
    if n == 0:
        p := mut ships[0]
    elif n == 1:
        p := mut ships[1]
    else:
        p := mut boats[last]
    p.speed += 1
    p.name *= 10
    print(n, p)
print(ships[0], ships[1], boats[0])
)"),
                R"(0 Ship(name = 10, speed = 11.0)
1 Ship(name = 20, speed = 21.0)
2 Ship(name = 30, speed = 31.0)
Ship(name = 10, speed = 11.0) Ship(name = 20, speed = 21.0) Ship(name = 30, speed = 31.0)
)");
}

// A field has no local of its own as an element has, so the two kinds meet as places.
TEST(aPickedFieldOrElementIsChangedAfterTheIf) {
    CHECK_EQUAL(outputAtEveryLimit("branchLookField", ships + R"(ship := Ship(1, 10)
other := Ship(2, 20)
xs := [1.5, 2.5]
for n in 0 ..< 3:
    if n == 0:
        v := mut ship.speed
    elif n == 1:
        v := mut other.speed
    else:
        v := mut xs[1]
    v *= 2
    print(v)
print(ship, other, xs)
)"),
                R"(20.0
40.0
5.0
Ship(name = 1, speed = 20.0) Ship(name = 2, speed = 40.0) [1.5, 5.0]
)");
}

TEST(aPickedRowIsReadOrChangedAfterTheIf) {
    CHECK_EQUAL(outputAtEveryLimit("branchLookRow", ships + R"(grid := [[1.5, 2.5], [3.5]]
fleet := Fleet(1, [4.5])
for n in 0 ..< 3:
    if n < 2:
        row := grid[n]
    else:
        row := fleet.speeds
    total := 0.0
    for x in row:
        total += x
    print(n, row, len(row), total)
for n in 0 ..< 2:
    if n == 0:
        row := mut grid[1]
    else:
        row := mut fleet.speeds
    row.append(0.5)
    row[0] = 9
print(grid, fleet)
)"),
                R"(0 [1.5, 2.5] 2 4.0
1 [3.5] 1 3.5
2 [4.5] 1 4.5
[[1.5, 2.5], [9.0, 0.5]] Fleet(id = 1, speeds = [9.0, 0.5])
)");
}

// The list made in a branch is freed after the name's last use, each round of a loop, and changes while in its branch.
TEST(aListOfItsOwnInOneBranchIsReadAfterTheIf) {
    CHECK_EQUAL(outputAtEveryLimit("branchLookOwn", ships + R"(grid := [[1.5], [2.5]]
given := [7.5]
for n in 0 ..< 4:
    if n < 2:
        row := grid[n]
    else:
        row := [0.5]
        row.append(n -> f64)
    print(n, row)
if len(grid) > 5:
    moved := grid[0]
else:
    moved := given
print(moved)
flotilla := [Fleet(4, [5])]
if len(grid) > 5:
    fleet := flotilla[0]
else:
    fleets := [Fleet(2, [3])]
    fleets.append(Fleet(3))
    fleet := fleets[0].copy()
print(fleet)
if len(grid) > 5:
    unused := grid[0]
else:
    unused := [1.5]
)"),
                R"(0 [1.5]
1 [2.5]
2 [0.5, 2.0]
3 [0.5, 3.0]
[7.5]
Fleet(id = 2, speeds = [3.0])
)");
}

// A list made in one branch and looked into there lasts as long as the name after the `if`, with a name of its own or
// none, its struct small or large; the round after finds nothing left of it.
TEST(aLookIntoAListMadeInOneBranchIsReadAfterTheIf) {
    CHECK_EQUAL(outputAtEveryLimit("branchLookInner", ships + R"(Pair := struct
    rows: List[List[f64]]
    id: i64

grid := [[1.5]]
for n in 0 ..< 6:
    if n % 3 == 0:
        made := [[2.5], [n -> f64]]
        row := made[1]
    elif n % 3 == 1:
        row := grid[0]
    else:
        row := [[3.5], [n -> f64, 4.5]][1]
    if n % 2 == 0:
        part := Pair([[n -> f64]], n).rows[0]
    else:
        part := row
    print(n, row, part)
)"),
                R"(0 [0.0] [0.0]
1 [1.5] [1.5]
2 [2.0, 4.5] [2.0]
3 [3.0] [3.0]
4 [1.5] [4.0]
5 [5.0, 4.5] [5.0, 4.5]
)");
}

// What a round leaves early, by `break`, `continue` or `return`, is freed, and so is what only one branch made.
TEST(aListOfItsOwnIsFreedHoweverTheRoundEnds) {
    CHECK_EQUAL(outputAtEveryLimit("branchLookLeft", ships + R"(total(stop: i64) -> f64 :=
    grid := [[1.5], [2.5]]
    sum := 0.0
    for n in 0 ..< 6:
        if n % 2 == 0:
            row := [n -> f64, 10]
        elif n == 3:
            row := grid[1]
        else:
            if n == 1:
                row := [100.0]
            else:
                row := grid[0]
        if n == 2: continue
        if n == stop: return sum + row[0]
        for x in row:
            if x > 50: break
            sum += x
        if n == 4: break
    return sum
print(total(0), total(1), total(3), total(9))
)"),
                R"(0.0 110.0 12.5 26.5
)");
}

// The lists looked into are named no more after the `if`, yet last as long as the look.
TEST(everyListAPickedLookMayLieInLastsAsLong) {
    CHECK_EQUAL(outputAtEveryLimit("branchLookLasts", ships + R"(for n in 0 ..< 2:
    first := [[1.5]]
    second := [[2.5]]
    if n == 0:
        row := mut first[0]
    else:
        row := mut second[0]
    row.append(3.5)
    print(row)
)"),
                R"([1.5, 3.5]
[2.5, 3.5]
)");
}

TEST(aLookIsPickedInNestedIfs) {
    CHECK_EQUAL(outputAtEveryLimit("branchLookNested", ships + R"(grid := [[1.5], [2.5]]
for n in 0 ..< 3:
    if n < 2:
        if n == 0:
            row := grid[0]
        else:
            row := [8.5]
    else:
        row := grid[1]
    print(n, row)
)"),
                R"(0 [1.5]
1 [8.5]
2 [2.5]
)");
}

// An `if` inside any branch, its look picked again by the outer one, then looked into by a third `if`.
TEST(aPickedLookIsPickedAgain) {
    CHECK_EQUAL(outputAtEveryLimit("branchLookAgain", ships + R"(grid := [[1.5], [2.5], [3.5]]
fleet := Fleet(1, [4.5])
for n in 0 ..< 4:
    if n == 0:
        row := mut grid[0]
    else:
        if n == 1:
            row := mut grid[1]
        else:
            if n == 2:
                row := mut fleet.speeds
            else:
                row := mut grid[2]
    row.append(n -> f64)
    for y in mut row:
        y += 1
    if n < 2:
        x := mut row[0]
    else:
        x := mut row[last]
    x *= 2
    print(n, row, x)
print(grid, fleet)
)"),
                R"(0 [5.0, 1.0] 5.0
1 [7.0, 2.0] 7.0
2 [5.5, 6.0] 6.0
3 [4.5, 8.0] 8.0
[[5.0, 1.0], [7.0, 2.0], [4.5, 8.0]] Fleet(id = 1, speeds = [5.5, 6.0])
)");
}

// What is read through the look before a change by the variable's own name, or the other way, keeps its value, also
// where a large struct is only an address.
TEST(aPickedLookIsReadBeforeAChange) {
    CHECK_EQUAL(outputAtEveryLimit("branchLookOrder", ships + R"(Pair := struct
    first: Ship
    second: Ship

faster(ship: mut Ship) -> f64 :=
    ship.speed += 1
    return ship.speed
pair := Pair(Ship(1, 10), Ship(2, 20))
ships := [Ship(3, 30), Ship(4, 40)]
for n in 0 ..< 2:
    if n == 0:
        p := mut pair.second
    else:
        p := mut ships[1]
    print(p, faster(p), p)
    print(p, faster(pair.second), p)
    kept := p
    p = Ship(9, 90)
    print(kept, p)
print(pair, ships)
)"),
                R"(Ship(name = 2, speed = 20.0) 21.0 Ship(name = 2, speed = 21.0)
Ship(name = 2, speed = 21.0) 22.0 Ship(name = 2, speed = 22.0)
Ship(name = 2, speed = 22.0) Ship(name = 9, speed = 90.0)
Ship(name = 4, speed = 40.0) 41.0 Ship(name = 4, speed = 41.0)
Ship(name = 4, speed = 41.0) 91.0 Ship(name = 4, speed = 41.0)
Ship(name = 4, speed = 41.0) Ship(name = 9, speed = 90.0)
Pair(first = Ship(name = 1, speed = 10.0), second = Ship(name = 9, speed = 91.0)) [Ship(name = 3, speed = 30.0), Ship(name = 9, speed = 90.0)]
)");
}

// The same for a part of what was picked, changed by its whole path.
TEST(aPickedLooksPartIsReadBeforeAChange) {
    CHECK_EQUAL(outputAtEveryLimit("branchLookPart", ships + R"(Pair := struct
    first: Ship
    second: Ship

Fours := struct
    left: Pair
    right: Pair

faster(ship: mut Ship) -> f64 :=
    ship.speed += 1
    return ship.speed
fours := Fours(Pair(Ship(1, 10), Ship(2, 20)), Pair(Ship(3, 30), Ship(4, 40)))
if fours.left.first.name > 1:
    pair := mut fours.left
else:
    pair := mut fours.right
print(pair.first, faster(fours.right.first), pair.first)
)"),
                R"(Ship(name = 3, speed = 30.0) 31.0 Ship(name = 3, speed = 31.0)
)");
}

// A change in a struct with checks is checked inside a branch, and by its own checks after the `if`.
TEST(aPickedStructIsChecked) {
    const std::string source = R"(Span := struct
    low: f64
    high: f64
    check low <= high

spans := [Span(1, 2), Span(3, 4)]
if len(spans) > 5:
    s := mut spans[0]
else:
    s := mut spans[1]
s.high = 5
print(s)
s.low = 6
print(s)
)";
    const ProgramRun run = buildAndRun("branchLookCheck", source);
    CHECK_EQUAL(run.output, "Span(low = 3.0, high = 5.0)\n");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
}

// One branch looks with `mut`, the other copies: after the `if` the name reads whichever it was.
TEST(aLookBesideACopyIsReadAfterTheIf) {
    CHECK_EQUAL(outputAtEveryLimit("branchLookCopy", ships + R"(xs := [1.5, 2.5]
for n in 0 ..< 3:
    if n == 0:
        x := mut xs[0]
        x += 10
    elif n == 1:
        x := xs[1]
    else:
        x := 0.25
    xs[0] += 1
    xs[1] += 1
    print(n, x)
)"),
                R"(0 12.5
1 3.5
2 0.25
)");
}

// Once the look is done, its list may grow.
TEST(aPickedLookEndsAtItsLastUse) {
    CHECK_EQUAL(outputAtEveryLimit("branchLookEnds", ships + R"(pick(n: i64) -> f64 :=
    xs := [1.5, 2.5]
    if n == 0:
        x := mut xs[0]
    else:
        x := mut xs[1]
    x += 1
    kept := x
    xs.append(kept)
    return xs[last]
print(pick(0), pick(1))
)"),
                R"(2.5 3.5
)");
}
