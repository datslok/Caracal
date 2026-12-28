#include "test.h"

#include "build_helpers.h"

#include <string>

// `xs.remove(i)` takes out the element at a position and gives it back, moved, with `last` a position in that list
// (docs/design/taking-out.md). Every program runs on a checked heap, which finds a list never freed, freed twice, or
// read after it was freed. Messages: tests/messages/check/fail_list_remove.car.

namespace {

std::string cleanOutput(const std::string& testName, const std::string& source) {
    const ProgramRun run = buildAndRun(testName, source);
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
    return run.output;
}

// The program stops, told these words.
void checkStops(const std::string& testName, const std::string& source, const std::string& told) {
    const ProgramRun run = buildAndRun(testName, source);
    CHECK_EQUAL(run.exitCode, 101);
    CHECK_EQUAL(run.errors.substr(0, run.errors.find('\n')), "error at run time: " + told);
}

} // namespace

TEST(removeTakesOutAnElementAndKeepsTheOrder) {
    CHECK_EQUAL(cleanOutput("removeOrder", R"(xs := [10, 20, 30, 40, 50]
print(xs.remove(1), xs)
print(xs.remove(0), xs)
print(xs.remove(2), xs)
xs.append(60)
x := xs.remove(0) + 1
print(x, xs, xs.len())
)"),
                "20 [10, 30, 40, 50]\n10 [30, 40, 50]\n50 [30, 40]\n31 [40, 60] 2\n");
}

TEST(lastInRemoveIsTheListsLastPosition) {
    CHECK_EQUAL(cleanOutput("removeLast", R"(back(i: i64) -> i64 := i - 1
xs := [10, 20, 30, 40, 50]
ys := [1, 2, 3]
print(xs.remove(last), xs)
print(xs.remove(last - 1), xs)
print(xs.remove(back(last)), xs)
print(xs.remove(ys[last] - ys[0] - 1), xs)
print(xs[ys.remove(last) - 3], ys)
only := [7]
print(only.remove(last), only)
only.append(8)
print(only)
)"),
                "50 [10, 20, 30, 40]\n30 [10, 20, 40]\n20 [10, 40]\n40 [10]\n10 [1, 2]\n7 []\n[8]\n");
}

// Several `last`s on one line, each its own list's, read where it stands; a `remove` not reached takes nothing out.
TEST(everyLastOnARemovesLineIsItsOwnLists) {
    CHECK_EQUAL(cleanOutput("removeLasts", R"(Bag := struct
    size: i64
    remove(self, i: i64) -> i64 := i - self.size

grid := [[1, 2], [3, 4, 5]]
print(grid[last].remove(last - 1), grid)

xs := [10, 20, 30, 40, 50]
ys := [0, 3]
print(xs.remove(last - ys[last]), xs)
print(xs.remove(Bag(2).remove(last)), xs)

zs := [1, 20, 30, 40]
print(zs.remove(last - zs.remove(0)), zs)

for row in mut grid do
    row.remove(last)
print(grid)

no := false
print(no and xs.remove(0) == 10, if no then xs.remove(0) else 7, xs)
)"),
                R"(4 [[1, 2], [3, 5]]
20 [10, 30, 40, 50]
30 [10, 40, 50]
40 [20, 30]
[[1], [3]]
false 7 [10, 40, 50]
)");
}

TEST(removeDroppedOnItsOwnLineFreesWhatItTook) {
    CHECK_EQUAL(cleanOutput("removeDropped", R"(xs := [1.5, 2.5, 3.5]
xs.remove(0)
grid := [[1, 2], [3], [4, 5]]
grid.remove(1)
grid.remove(last)
print(xs, grid)
)"),
                "[2.5, 3.5] [[1, 2]]\n");
}

// A row, or a struct holding lists, is moved out, not copied, so it lives on alone.
TEST(aRemovedRowIsOnesOwn) {
    CHECK_EQUAL(cleanOutput("removeRow", R"(Ship := struct
    fuel: f64
    points: List[i64]

grid := [[1, 2], [3], [4, 5]]
row := grid.remove(0)
row.append(9)
print(row, grid)
other := [grid.remove(last), row]
print(other, grid)
ships := [Ship(1.0, [1]), Ship(2.0, [2, 2]), Ship(3.0, [3])]
ship := ships.remove(1)
ship.points.append(7)
print(ship.points, ships.len(), ships[1].points)
ships.append(ships.remove(0))
print(ships[0].fuel, ships[1].fuel)
grid[0].append(6)
print(grid[0].remove(0), grid)
print(ships[0].points.remove(last), ships[0].points)
)"),
                "[1, 2, 9] [[3], [4, 5]]\n[[4, 5], [1, 2, 9]] [[3]]\n[2, 2, 7] 2 [3]\n3.0 1.0\n3 [[6]]\n3 []\n");
}

// A bool is a byte in its list, and a large struct is read where it lies.
TEST(removeWorksOnElementsOfEverySize) {
    CHECK_EQUAL(outputAtEveryLimit("removeSizes", R"(Big := struct
    a: f64
    b: f64
    c: f64
    d: f64
    e: f64
    f: f64

total(one: Big, two: Big) -> f64 := one.a * 10 + two.f

seen := [true, false, true]
print(seen.remove(1), seen)
small: List[u8] = [1, 2, 3]
print(small.remove(0), small)
pairs := [(1, 2.5), (3, 4.5)]
print(pairs.remove(0), pairs)
bigs := [Big(1.0, 1.0, 1.0, 1.0, 1.0, 1.0), Big(2.0, 2.0, 2.0, 2.0, 2.0, 2.0), Big(3.0, 3.0, 3.0, 3.0, 3.0, 3.0)]
print(total(bigs[0], bigs.remove(0)))
print(total(bigs.remove(last), bigs[0]))
big := bigs.remove(0)
print(big.a, big.f, bigs.len())
)"),
                "false [true, true]\n1 [2, 3]\n(1, 2.5) [(3, 4.5)]\n11.0\n32.0\n2.0 2.0 0\n");
}

TEST(removeInsideAFunctionChangesTheCallersList) {
    CHECK_EQUAL(cleanOutput("removeInFunction", R"(takeFirst[T](mut xs: List[T]) -> T := xs.remove(0)
drain(mut xs) :=
    while xs.len() > 1 do xs.remove(last)
Queue := struct
    items: List[i64]
    next(mut self) -> i64 := self.items.remove(0)

xs := [1, 2, 3, 4]
print(takeFirst(xs), xs)
rows := [[1], [2, 3]]
print(takeFirst(rows), rows)
drain(xs)
print(xs)
queue := Queue([5, 6])
print(queue.next(), queue.next(), queue.items)
)"),
                "1 [2, 3, 4]\n[1] [[2, 3]]\n[2]\n5 6 []\n");
}

// What the line read before is as it was; what it reads after sees the shorter list.
TEST(removeIsSeenFromLeftToRight) {
    CHECK_EQUAL(cleanOutput("removeOnALine", R"(xs := [1, 2, 3, 4]
print(xs[0] * 100 + xs.remove(0) * 10 + xs[0])
print((xs.len(), xs.remove(0), xs.len()))
print(xs.remove(xs.remove(0) - 3), xs)
ys := [1, 2, 3]
i := 0
while i < ys.len() do
    if ys[i] % 2 == 1 then
        ys.remove(i)
    else
        i += 1
print(ys)
)"),
                "112\n(3, 2, 2)\n4 []\n[2]\n");
}

// A struct's own `remove` takes what it says; `last` inside it is still the `[ ]`'s around it.
TEST(aStructsOwnRemoveIsItsOwn) {
    CHECK_EQUAL(cleanOutput("removeOwn", R"(Bag := struct
    size: i64
    remove(mut self, n: i64) -> i64 :=
        self.size -= n
        return self.size

bag := Bag(5)
xs := [1, 2]
print(bag.remove(2), xs[bag.remove(last) - 1])
)"),
                "3 2\n");
}

// Taking an element out reads it, so the list settles as its numbers are written.
TEST(removeSettlesAWaitingList) {
    CHECK_EQUAL(cleanOutput("removeWaiting", R"(xs := [1, 2, 3]
x: i64 = xs.remove(0)
grid := [[1, 2], [3]]
y: i64 = grid[0].remove(last)
zs := []
zs.append(1.5)
print(x, xs, y, grid, zs.remove(0), zs)
)"),
                "1 [2, 3] 2 [[1], [3]] 1.5 []\n");
}

TEST(aStructsCheckRunsAfterRemove) {
    checkStops("removeCheck", R"(Crew := struct
    names: List[i64]
    check names.len() > 0

crew := Crew([1, 2])
print(crew.names.remove(0))
crew.names.remove(0)
)",
               "check failed: names.len() > 0");
}

TEST(removeOutsideTheListStopsTheProgram) {
    checkStops("removePast", "xs := [1, 2]\nprint(xs.remove(2))\n", "index 2 is out of range for a list of length 2");
    checkStops("removeNegative", "xs := [1, 2]\nn := -1\nprint(xs.remove(n))\n",
               "index -1 is out of range for a list of length 2");
    checkStops("removeEmpty", "xs: List[i64] = []\nxs.remove(last)\n",
               "index -1 is out of range for a list of length 0");
    checkStops("removeStale", "xs := [1, 2]\nxs.remove(xs.remove(last))\n",
               "index 2 is out of range for a list of length 1");
}

// `keepOrder = false` puts the last element in the gap; the last one itself leaves none.
TEST(removeNotKeepingTheOrderPutsTheLastInTheGap) {
    CHECK_EQUAL(cleanOutput("removeQuick", R"(xs := [10, 20, 30, 40, 50]
print(xs.remove(1, keepOrder = false), xs)
print(xs.remove(0, false), xs)
print(xs.remove(last, keepOrder = false), xs)
print(xs.remove(last - 1, keepOrder = false), xs)
print(xs.remove(0, keepOrder = false), xs)
xs.append(60)
print(xs)
ys := [1, 2, 3, 4]
print(ys.remove(0, keepOrder = true), ys)
print(ys.remove(0, true), ys)
)"),
                "20 [10, 50, 30, 40]\n10 [40, 50, 30]\n30 [40, 50]\n40 [50]\n50 []\n[60]\n1 [2, 3, 4]\n2 [3, 4]\n");
}

// Any bool will do, worked out as the program runs, after the position and before anything is taken out.
TEST(removeAsksWhetherToKeepTheOrderAsTheProgramRuns) {
    CHECK_EQUAL(cleanOutput("removeAsked",
                            R"(takeFirst(mut xs, careful) := xs.remove(0, keepOrder = careful)
xs := [1, 2, 3, 4, 5, 6]
for careful in [false, true, false] do
    print(takeFirst(xs, careful), xs)
ys := [1, 2, 3, 4]
print(ys.remove(0, keepOrder = ys[last] > 4), ys)
zs := [1, 2, 3, 4]
print(zs.remove(0, keepOrder = zs.remove(0) == 1), zs)
)"),
                "1 [6, 2, 3, 4, 5]\n6 [2, 3, 4, 5]\n2 [5, 3, 4]\n1 [4, 2, 3]\n2 [3, 4]\n");
}

// The one taken out and the one in the gap are each owned once, dropped or not.
TEST(removeNotKeepingTheOrderMovesRowsAndStructs) {
    CHECK_EQUAL(cleanOutput("removeQuickRows", R"(Ship := struct
    fuel: f64
    points: List[i64]

grid := [[1, 2], [3], [4, 5]]
row := grid.remove(0, keepOrder = false)
row.append(9)
print(row, grid)
grid[0].append(6)
print(grid)
grid.remove(0, keepOrder = false)
print(grid)
ships := [Ship(1.0, [1]), Ship(2.0, [2, 2]), Ship(3.0, [3])]
ship := ships.remove(0, keepOrder = false)
ship.points.append(7)
ships[0].points.append(8)
print(ship.points, ships.len(), ships[0].points, ships[1].points)
)"),
                "[1, 2, 9] [[4, 5], [3]]\n[[4, 5, 6], [3]]\n[[3]]\n[1, 7] 2 [3, 8] [2, 2]\n");
}

TEST(removeNotKeepingTheOrderWorksOnElementsOfEverySize) {
    CHECK_EQUAL(outputAtEveryLimit("removeQuickSizes", R"(Big := struct
    a: f64
    b: f64
    c: f64
    d: f64
    e: f64
    f: f64

big(x: f64) := Big(x, x, x, x, x, x)
total(one: Big, two: Big) -> f64 := one.a * 10 + two.f

seen := [true, false, false]
print(seen.remove(0, keepOrder = false), seen)
small: List[u8] = [1, 2, 3]
print(small.remove(0, keepOrder = false), small)
pairs := [(1, 2.5), (3, 4.5), (5, 6.5)]
print(pairs.remove(0, keepOrder = false), pairs)
bigs := [big(1.0), big(2.0), big(3.0)]
print(total(bigs[0], bigs.remove(0, keepOrder = false)))
print(bigs[0].f, bigs[1].f)
gone := bigs.remove(last, keepOrder = false)
print(gone.f, bigs[0].f, bigs.len())
)"),
                "true [false, false]\n1 [3, 2]\n(1, 2.5) [(5, 6.5), (3, 4.5)]\n11.0\n3.0 2.0\n2.0 3.0 1\n");
}

TEST(removeNotKeepingTheOrderChecksAsRemoveDoes) {
    CHECK_EQUAL(cleanOutput("removeQuickWaiting", R"(xs := [1, 2, 3]
x: i64 = xs.remove(0, keepOrder = false)
print(x, xs)
)"),
                "1 [3, 2]\n");
    checkStops("removeQuickPast", "xs := [1, 2]\nprint(xs.remove(2, keepOrder = false))\n",
               "index 2 is out of range for a list of length 2");
    checkStops("removeQuickEmpty", "xs: List[i64] = []\nxs.remove(last, keepOrder = false)\n",
               "index -1 is out of range for a list of length 0");
    checkStops("removeQuickCheck", R"(Crew := struct
    names: List[i64]
    check names.len() > 0

crew := Crew([1])
crew.names.remove(0, keepOrder = false)
)",
               "check failed: names.len() > 0");
}

// Cases of the blind reader's, its predictions the expected answers: every way to reach the list.
TEST(removeNotKeepingTheOrderReachesAListWhereverItLies) {
    CHECK_EQUAL(cleanOutput("removeQuickReach", R"(Bag := struct
    items: List[i64]
    remove(mut self, i: i64, keepOrder: bool = true) := self.items.remove(i, keepOrder)
Ship := struct
    use hold: Bag
    id: i64
take[T](mut xs: List[T]) -> T := xs.remove(0, keepOrder = false)

grid := [[1, 2, 3], [4, 5]]
row := mut grid[0]
print(row.remove(0, keepOrder = false))
row[0] = 9
print(grid)
rows := [[1, 2, 3], [4, 5, 6]]
for numbers in mut rows do
    numbers.remove(0, keepOrder = false)
print(rows)
bags := [Bag([1]), Bag([5, 6, 7])]
print(bags[last].items.remove(0, false), bags)
ship := Ship(hold = Bag([1, 2, 3]), id = 4)
ship.items.remove(0, keepOrder = false)
print(ship.hold)
bag := Bag([5, 6, 7, 8])
print(bag.remove(0, keepOrder = false), bag.remove(0), bag)
halves := [1.5, 2.5, 3.5]
lists := [[1], [2, 2], [3]]
print(take(halves), take(lists), halves, lists)
)"),
                "1\n[[9, 2], [4, 5]]\n[[3, 2], [6, 5]]\n5 [Bag(items = [1]), Bag(items = [7, 6])]\n" +
                    std::string("Bag(items = [3, 2])\n5 8 Bag(items = [6, 7])\n") +
                    "1.5 [1] [3.5, 2.5] [[3], [2, 2]]\n");
}

// Beside others on its line, in a choice, in a loop, and `last` in `keepOrder`, a position in the same list.
TEST(removeNotKeepingTheOrderBesideOthersOnItsLine) {
    CHECK_EQUAL(cleanOutput("removeQuickBeside", R"(xs := [2, 10, 20, 30]
print(xs.remove(xs.remove(0, false), false), xs)
ys := [3, 0, 1]
print([10, 20, 30, 40][ys.remove(last - 2, false)], ys)
zs := [1, 2, 3, 4]
a, b := zs.remove(0, false), zs.remove(0, false)
print(a, b, zs)
us := [10, 20, 30]
print(if us[0] > 50 then us.remove(1, false) else us.remove(0, false), us)
vs := [1, 1, 4, 1, 3]
i := 0
while i < vs.len() do
    if vs[i] == 1 then
        vs.remove(i, keepOrder = false)
    else
        i += 1
print(vs)
ws := [10, 20, 30, 40]
ws.remove(0, keepOrder = last > 5)
print(ws)
grid := [[1], [2], [3]]
grid.append(grid.remove(0, keepOrder = false))
print(grid)
)"),
                "20 [30, 10]\n40 [1, 0]\n1 4 [3, 2]\n10 [30, 20]\n[3, 4]\n[40, 20, 30]\n[[3], [2], [1]]\n");
}
