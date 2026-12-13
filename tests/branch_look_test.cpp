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
