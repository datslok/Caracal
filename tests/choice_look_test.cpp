#include "test.h"

#include "build_helpers.h"

#include <string>

// Lists and looks chosen on one line (docs/design/memory.md): a name given `if c then a else b` is what the long `if`
// naming it on each side would make it, a list of its own, a look that reads or one that changes; `print`, `len` and
// loops only look. Every program runs on a checked heap, which finds a list never freed, freed twice, or written after
// it was freed. Messages: tests/messages/check/fail_choice_looks.car and fail_choice_moves.car.

namespace {

const std::string ships = R"(Ship := struct
    name: i64
    speed: f64

Fleet := struct
    id: i64
    speeds: List[f64] = []

)";

} // namespace

TEST(choiceOfRowsOnlyLooks) {
    CHECK_EQUAL(outputAtEveryLimit("choiceLookRows", ships + R"(grid := [[1.5], [2.5, 3.5]]
fleets := [Fleet(1, [5]), Fleet(2, [6, 7])]
for n in 0 ..< 3 do
    row := if n == 0 then mut grid[0] else mut grid[1]
    grid[1][0] += 10
    speeds := if n == 1 then fleets[0].speeds else grid[1]
    fleet := if n == 2 then fleets[1] else fleets[0]
    print(row, speeds, fleet, row.len())
grid.append([4])
print(grid)
)"),
                R"([1.5] [12.5, 3.5] Fleet(id = 1, speeds = [5.0]) 1
[22.5, 3.5] [5.0] Fleet(id = 1, speeds = [5.0]) 2
[32.5, 3.5] [32.5, 3.5] Fleet(id = 2, speeds = [6.0, 7.0]) 2
[[1.5], [32.5, 3.5], [4.0]]
)");
}

// A row, or a list of its own, freed after the name's last use.
TEST(choiceOfARowOrAnOwnListOnlyReads) {
    CHECK_EQUAL(outputAtEveryLimit("choiceLookOwn", R"(grid := [[1.5], [2.5]]
for n in 0 ..< 4 do
    given := [n -> f64]
    row := if n < 1 then grid[n] else if n == 1 then [0.5] else if n == 2 then [] else given
    print(n, row)
)"),
                "0 [1.5]\n1 [0.5]\n2 []\n3 [3.0]\n");
}

// Whole lists move: the name is a list like any other, which grows, moves on and is freed once.
TEST(choiceOfWholeListsMovesThem) {
    CHECK_EQUAL(outputAtEveryLimit("choiceMoves", ships + R"(for n in 0 ..< 3 do
    a := [1.5, 2.5]
    b := [n -> f64]
    c: List[f64] = []
    ship := Fleet(1, [9])
    longest := if n == 0 then a else if n == 1 then b else ship.speeds.copy()
    longest.append(0.5)
    other := if n > 5 then longest.copy() else c
    other.append(7)
    all := [longest]
    all.append(other)
    print(ship.id, all)
    a = [8]
    print(a)
fleet := if [1].len() == 1 then Fleet(3, [4]) else Fleet(5)
fleet.speeds.append(6)
print(fleet)
unused := if [1].len() == 1 then [1.5] else [2.5]
)"),
                R"(1 [[1.5, 2.5, 0.5], [7.0]]
[8.0]
1 [[1.0, 0.5], [7.0]]
[8.0]
1 [[9.0, 0.5], [7.0]]
[8.0]
Fleet(id = 3, speeds = [4.0, 6.0])
)");
}

// Written lists wait for their type together, settled by either side, by a later line or by the type written: a narrow
// one too, whose numbers lie closer.
TEST(choiceOfWaitingListsSettlesOnce) {
    CHECK_EQUAL(outputAtEveryLimit("choiceWaits", R"(small: u8 = 200
for n in 0 ..< 2 do
    first := if n == 0 then [] else [1.5]
    second := if n == 0 then [] else []
    second.append(small)
    third := if n == 0 then [1, 2] else [3]
    third.append(small)
    fourth := if n == 0 then [1] else [0.5]
    fifth: List[u8] = if n == 0 then [] else [4, 5]
    sixth := if n == 0 then ([1]) else (if n == 1 then [2, 3] else [])
    sixth.append(2.5)
    print(first, second, third, fourth, fifth, sixth)
)"),
                "[] [200] [1, 2, 200] [1.0] [] [1.0, 2.5]\n" "[1.5] [200] [3, 200] [0.5] [4, 5] [2.0, 3.0, 2.5]\n");
}

// With `mut` on each side the name changes what was picked: an element, a field, a row.
TEST(choiceWithMutChangesThePickedPlace) {
    CHECK_EQUAL(outputAtEveryLimit("choiceMut", ships + R"(ships := [Ship(1, 10), Ship(2, 20)]
boats := [Ship(4, 5)]
ship := Ship(3, 30)
xs := [1.5]
grid := [[1.5], [2.5]]
fleet := Fleet(1, [5])
for n in 0 ..< 3 do
    p := if n == 0 then mut ships[0] else if n == 1 then mut ships[1] else mut ships[last]
    p.speed += 1
    v := if n == 0 then mut ship.speed else (if n == 1 then mut boats[0].speed else mut xs[0])
    v *= 2
    row := if n == 2 then mut fleet.speeds else mut grid[n]
    row.append(n -> f64)
    print(n, p, v, row)
print(ships[0], ships[1])
print(boats[0], ship)
print(xs, grid, fleet)
)"),
                R"(0 Ship(name = 1, speed = 11.0) 60.0 [1.5, 0.0]
1 Ship(name = 2, speed = 21.0) 10.0 [2.5, 1.0]
2 Ship(name = 2, speed = 22.0) 3.0 [5.0, 2.0]
Ship(name = 1, speed = 11.0) Ship(name = 2, speed = 22.0)
Ship(name = 4, speed = 10.0) Ship(name = 3, speed = 60.0)
[3.0] [[1.5, 0.0], [2.5, 1.0]] Fleet(id = 1, speeds = [5.0, 2.0])
)");
}

// Beside a copy the name still reads.
TEST(choiceOfMutBesideACopyOnlyReads) {
    CHECK_EQUAL(outputAtEveryLimit("choiceMutCopy", R"(xs := [1.5, 2.5]
for n in 0 ..< 2 do
    x := if n == 0 then mut xs[0] else 7.5
    print(x)
    y := if n == 0 then xs[1] else if n == 1 then mut xs[0] else mut xs[1]
    print(y)
)"),
                "1.5\n2.5\n7.5\n1.5\n");
}

// After the change, the picked struct's checks run, and no other's.
TEST(choiceWithMutChecksThePickedStruct) {
    const ProgramRun run = buildAndRun("choiceMutChecks", R"(Ball := struct
    radius: f64
    check radius > 0

balls := [Ball(1), Ball(2)]
for n in 0 ..< 2 do
    r := if n == 0 then mut balls[0].radius else mut balls[1].radius
    r -= 1.5 * (n -> f64)
    print(balls)
r := if balls.len() == 2 then mut balls[1].radius else mut balls[0].radius
r -= 1
print(balls)
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK_EQUAL(run.output, "[Ball(radius = 1.0), Ball(radius = 2.0)]\n[Ball(radius = 1.0), Ball(radius = 0.5)]\n");
}

// Where no name is given, the choice is only looked at: every list is there after it.
TEST(choiceIsLookedAtWithoutAName) {
    CHECK_EQUAL(outputAtEveryLimit("choiceNoName", ships + R"(a := [1.5]
b := [2.5, 3.5]
grid := [[4], [5, 6, 7.5]]
ship := Fleet(1, [8])
for n in 0 ..< 3 do
    print(if n == 0 then a else b, (if n == 1 then grid[1] else a).len(), if n == 2 then [n -> f64] else grid[0])
    total := 0.0
    for x in if n == 0 then b else if n == 1 then grid[1] else [0.5, 0.25] do
        total += x
    print(total, (if n == 0 then a else b)[0], (if n == 0 then ship else Fleet(2)).speeds)
    print(if n == 0 then [1] else [0.5], (if n == 1 then a else b).copy())
print(a, b, grid, ship)
)"),
                R"([1.5] 1 [4.0]
6.0 1.5 [8.0]
[1.0] [2.5, 3.5]
[2.5, 3.5] 3 [4.0]
18.5 2.5 []
[0.5] [1.5]
[2.5, 3.5] 1 [2.0]
0.75 2.5 []
[0.5] [2.5, 3.5]
[1.5] [2.5, 3.5] [[4.0], [5.0, 6.0, 7.5]] Fleet(id = 1, speeds = [8.0])
)");
}

// A field's default too: written lists take the type written for the field.
TEST(choiceOfListsIsAFieldsDefault) {
    CHECK_EQUAL(outputAtEveryLimit("choiceDefault", R"(Mesh := struct
    id: i64
    points: List[f64] = if 1 < 2 then [1, 2] else []
    marks: List[u8] = if 1 > 2 then [1] else [2, 3]

print(Mesh(1), Mesh(2, if 1 > 2 then [4] else [5]))
)"),
                "Mesh(id = 1, points = [1.0, 2.0], marks = [2, 3]) Mesh(id = 2, points = [5.0], marks = [2, 3])\n");
}

// Both sides may be the same list, and a line may hold several choices.
TEST(choiceMovesTheSameListOnce) {
    CHECK_EQUAL(outputAtEveryLimit("choiceSame", R"(a := [1.5]
b := [2.5]
many := a.len() == 1
a, b = if many then b else [9], if many then a else [8]
print(a, b)
same := if many then a else a
same.append(3)
print(same)
)"),
                "[2.5] [1.5]\n[2.5, 3.0]\n");
}

// A name an earlier `if` left behind may be given a choice.
TEST(choiceTakesANameLeftByAnIf) {
    CHECK_EQUAL(outputAtEveryLimit("choiceLeftName", R"(xs := [1.5, 2.5]
if xs.len() > 5 then
    x := 1
x := if xs.len() == 2 then mut xs[0] else mut xs[1]
x += 1
print(xs)
)"),
                "[2.5, 2.5]\n");
}

// What keeps a list takes the picked one, and the other is freed.
TEST(choiceIsMovedIntoWhatKeepsIt) {
    CHECK_EQUAL(outputAtEveryLimit("choiceKept", ships + R"(all: List[List[f64]] = []
newest := [0.5]
for n in 0 ..< 3 do
    a := [1.5]
    b := [2.5]
    ship := Fleet(1, [3])
    all.append(if n == 0 then a else if n == 1 then ship.speeds else [1, 2])
    newest = if n == 2 then b else [n -> f64]
    c := [5.5]
    d := [6.5]
    fleet := Fleet(n, if n == 0 then c else d)
    pair := (if n == 0 then [7] else [8.5], n)
    fleet.speeds = if n == 1 then fleet.speeds else [9.5]
    print(newest, fleet, pair)
print(all)
)"),
                R"([0.0] Fleet(id = 0, speeds = [9.5]) ([7.0], 0)
[1.0] Fleet(id = 1, speeds = [6.5]) ([8.5], 1)
[2.5] Fleet(id = 2, speeds = [9.5]) ([8.5], 2)
[[1.5], [3.0], [1.0, 2.0]]
)");
}
