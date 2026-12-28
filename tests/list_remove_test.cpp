#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"
#include "program_text.h"

#include <algorithm>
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

// `xs.removeWhere(x => x < 0)` takes out every element the function says true for, in one pass, and gives them back.
TEST(removeWhereTakesOutEveryElementItsConditionHoldsFor) {
    CHECK_EQUAL(cleanOutput("removeWhere", R"(xs := [3, -1, 4, -5, 9]
gone := xs.removeWhere(x => x < 0)
print(gone, xs)
print(xs.removeWhere(x => x > 100), xs)
print(xs.removeWhere(x => x == 3), xs)
print(xs.removeWhere(x => x == 9), xs)
xs.append(7)
xs.append(8)
print(xs.removeWhere(x => true), xs)
print(xs.removeWhere(x => true), xs)
xs.append(6)
gone.append(5)
print(xs, gone)
)"),
                "[-1, -5] [3, 4, 9]\n[] [3, 4, 9]\n[3] [4, 9]\n[9] [4]\n[4, 7, 8] []\n[] []\n[6] [-1, -5, 5]\n");
}

// Asked about each element once, from the first to the last, as the list was.
TEST(removeWhereAsksOnceAboutEachInOrder) {
    CHECK_EQUAL(cleanOutput("removeWhereOrder", R"(isOdd(n: i64) -> bool :=
    print(n)
    return n % 2 == 1

xs := [1, 2, 3, 4, 5]
xs.removeWhere(isOdd)
print(xs)
)"),
                "1\n2\n3\n4\n5\n[2, 4]\n");
}

// The condition may be a function with a name, one kept in a variable, or one keeping variables of its own.
TEST(removeWhereTakesAnyFunctionThatAnswersTrueOrFalse) {
    CHECK_EQUAL(cleanOutput("removeWhereFunctions", R"(isSmall(x) := x < 3
Limit := struct
    low: i64
    below(self, x: i64) -> bool := x < self.low

xs := [1, 2, 3, 4, 5, 6]
print(xs.removeWhere(isSmall), xs)
high := 5
isHigh := x => x > high
print(xs.removeWhere(isHigh), xs)
limit := Limit(4)
print(xs.removeWhere(x => limit.below(x)), xs)
halves := [0.5, 2.5, 3.5]
print(halves.removeWhere(isSmall), halves)
cut(mut xs: List[i64], f: i64 -> bool) -> List[i64] := xs.removeWhere(f)
ys := [1, 2, 3]
print(cut(ys, y => y != 2), ys)
)"),
                "[1, 2] [3, 4, 5, 6]\n[6] [3, 4, 5]\n[3] [4, 5]\n[0.5, 2.5] [3.5]\n[1, 3] [2]\n");
}

// Rows and structs holding lists are moved, never copied: each is owned once, by the list it ends in.
TEST(removeWhereMovesRowsAndStructs) {
    CHECK_EQUAL(cleanOutput("removeWhereRows", R"(Ship := struct
    fuel: f64
    points: List[i64]

grid := [[1, 2], [], [3], [], [4, 5]]
grid.removeWhere(row => row.len() == 0)
print(grid)
long := grid.removeWhere(row => row.len() > 1)
long[0].append(9)
grid[0].append(6)
print(long, grid)
ships := [Ship(0.0, [1]), Ship(2.0, [2, 2]), Ship(0.0, [3]), Ship(4.0, [])]
dead := ships.removeWhere(s => s.fuel <= 0)
dead[1].points.append(7)
ships[0].points.append(8)
for s in dead do print(s.points)
for s in ships do print(s.fuel, s.points)
ships.removeWhere(s => s.points.len() > 0)
print(ships.len(), ships[0].fuel)
)"),
                std::string("[[1, 2], [3], [4, 5]]\n[[1, 2, 9], [4, 5]] [[3, 6]]\n[1]\n[3, 7]\n") +
                    "2.0 [2, 2, 8]\n4.0 []\n1 4.0\n");
}

TEST(removeWhereWorksOnElementsOfEverySize) {
    CHECK_EQUAL(outputAtEveryLimit("removeWhereSizes", R"(Big := struct
    a: f64
    b: f64
    c: f64
    d: f64
    e: f64
    f: f64

big(x: f64) := Big(x, x, x, x, x, x)
seen := [true, false, true]
print(seen.removeWhere(s => s), seen)
small: List[u8] = [1, 2, 3]
print(small.removeWhere(n => n != 2), small)
pairs := [(1, 2.5), (3, 4.5), (5, 6.5)]
print(pairs.removeWhere(p => p[0] == 3), pairs)
bigs := [big(1.0), big(2.0), big(3.0), big(4.0)]
gone := bigs.removeWhere(b => b.f == 1 or b.a == 3)
print(gone[0].a, gone[1].f, bigs[0].f, bigs[1].a, gone.len(), bigs.len())
total(one: Big, two: Big) -> f64 := one.a * 10 + two.f
print(total(bigs[0], bigs.removeWhere(b => b.a == 2)[0]), bigs[0].a)
)"),
                "[true, true] [false]\n[1, 3] [2]\n[(3, 4.5)] [(1, 2.5), (5, 6.5)]\n1.0 3.0 2.0 4.0 2 2\n22.0 4.0\n");
}

// A list wherever it lies, in a function, a field, a row and a loop's row, and what it gives used at once.
TEST(removeWhereReachesAListWhereverItLies) {
    CHECK_EQUAL(cleanOutput("removeWhereReach", R"(Bag := struct
    items: List[i64]
    tidy(mut self) := self.items.removeWhere(x => x == 0)

drop[T](mut xs: List[T], f: T -> bool) := xs.removeWhere(f)
clean(mut xs) -> nothing :=
    xs.removeWhere(x => x == 0)

bag := Bag([0, 1, 0, 2])
print(bag.tidy(), bag)
print(bag.items.removeWhere(x => x == 1).len(), bag)
grid := [[1, 0, 2], [0], [3]]
print(grid[0].removeWhere(x => x == 0), grid)
for row in mut grid do
    row.removeWhere(x => x < 2)
print(grid)
print(drop(grid, row => row.len() == 0), grid)
clean(bag.items)
xs := [1, 2, 3, 4]
for x in xs.removeWhere(x => x % 2 == 0) do print(x)
print(xs.removeWhere(x => x > 0)[last], xs)
rows := [[1], [2, 2]]
rows.append(rows[1].removeWhere(x => x == 2))
print(rows)
)"),
                std::string("[0, 0] Bag(items = [1, 2])\n1 Bag(items = [2])\n[0] [[1, 2], [0], [3]]\n") +
                    "[[2], [], [3]]\n[[]] [[2], [3]]\n2\n4\n3 []\n[[1], [], [2, 2]]\n");
}

// Through a name with `mut`, one an `if` picked and a function giving back a row; the blind reader's cases.
TEST(removeWhereReachesAListThroughNames) {
    CHECK_EQUAL(cleanOutput("removeWhereNames", R"(row(mut grid: List[List[i64]], i: i64) -> mut List[i64] := grid[i]

grid := [[1, 2, 3], [4, 5], [3, 4, 5]]
first := mut grid[0]
first.removeWhere(x => x == 2)
print(first, grid)
n := 5
picked := if n > 3 then mut grid[1] else mut grid[0]
print(picked.removeWhere(x => x % 2 == 0), grid)
print(row(grid, 2).removeWhere(x => x != 4), grid)
print(grid.removeWhere(r => r[last] == 4), grid)
)"),
                std::string("[1, 3] [[1, 3], [4, 5], [3, 4, 5]]\n[4] [[1, 3], [5], [3, 4, 5]]\n") +
                    "[3, 5] [[1, 3], [5], [4]]\n[[4]] [[1, 3], [5]]\n");
}

// What went is a list of its own: it replaces the list it came from, fills another field, grows from empty, and is
// looped over while the first grows.
TEST(removeWhereGivesAListOfItsOwn) {
    CHECK_EQUAL(cleanOutput("removeWhereOwn", R"(Fleet := struct
    alive: List[i64]
    dead: List[i64]

Bag := struct
    items: List[i64]
    removeWhere(mut self, n: i64) := self.items.removeWhere(x => x == n)

xs := [3, -1, 4, -5]
xs = xs.removeWhere(x => x < 0)
print(xs)
grid := [[1], [2, 3], [4]]
grid = grid.removeWhere(r => r.len() == 1)
print(grid)
fleet := Fleet([5, 0, 7, 0], [])
fleet.dead = fleet.alive.removeWhere(f => f == 0)
print(fleet)
ys := [3, -1, 4, -5]
for y in ys.removeWhere(y => y < 0) do
    ys.append(-y)
print(ys)
none := ys.removeWhere(y => y > 100)
none.append(8)
ys.append(9)
print(none, ys)
bag := Bag([1, 2, 1])
print(bag.removeWhere(1), bag)
)"),
                std::string("[-1, -5]\n[[1], [4]]\nFleet(alive = [5, 7], dead = [0, 0])\n[3, 4, 1, 5]\n") +
                    "[8] [3, 4, 1, 5, 9]\n[1, 1] Bag(items = [2])\n");
}

// In a choice, beside other uses on its line, after an `and`, and in a function that returns early.
TEST(removeWhereBesideOthersOnItsLine) {
    CHECK_EQUAL(cleanOutput("removeWhereBeside", R"(few(mut xs: List[i64]) -> List[i64] :=
    if xs.len() > 3 then return xs.removeWhere(x => x > 1)
    return []

xs := [1, 2, 3, 4]
print(xs[0] * 100 + xs.removeWhere(x => x < 3).len() * 10 + xs[0])
print(xs.len(), xs.removeWhere(x => x == 3), xs.len())
no := false
print(no and xs.removeWhere(x => true).len() == 1, xs)
gone := if no then xs.removeWhere(x => true) else xs.removeWhere(x => x == 5)
print(gone, xs)
ys := [1, 2, 3, 4]
print(few(ys), few(ys), ys)
a, b := [1, 2, 3], [4, 5, 6]
c, d := a.removeWhere(x => x == 2), b.removeWhere(x => x != 5)
print(a, b, c, d)
total := 0
for i in 1 .. 3 do
    zs := [1, 2, 3, 4]
    big := zs.removeWhere(z => z > i)
    if i == 2 then continue
    total += big.len() * 10 + zs.len()
print(total)
)"),
                std::string("123\n2 [3] 1\nfalse [4]\n[] [4]\n[2, 3, 4] [] [1]\n[1, 3] [5] [2] [4, 6]\n") + "44\n");
}

TEST(removeWhereSettlesAWaitingList) {
    CHECK_EQUAL(cleanOutput("removeWhereWaiting", R"(xs := [1, 2, 3]
gone: List[i64] = xs.removeWhere(x => x == 2)
zs := []
zs.append(1.5)
print(gone, xs, zs.removeWhere(z => z > 1), zs)
)"),
                "[2] [1, 3] [1.5] []\n");
}

// The struct's check runs once, after the last is out; one that fails and a condition that does stop the program.
TEST(removeWhereStopsWhereAConditionOrACheckFails) {
    checkStops("removeWhereCheck", R"(Crew := struct
    names: List[i64]
    check names.len() != 1

crew := Crew([1, 2, 3])
crew.names.removeWhere(n => n > 0)
print(crew.names.len())
crew.names = [4, 5]
crew.names.removeWhere(n => n == 4)
)",
               "check failed: names.len() != 1");
    checkStops("removeWhereFails", "xs := [1, 0]\nxs.removeWhere(x => 6 // x == 6)\n", "division by zero");
}

// Alone on its line, no list is made for what went; the `[1, 2]` is the only one.
TEST(removeWhereOnALineOfItsOwnMakesNoList) {
    const auto listsMade = [](const std::string& line) {
        const auto front = runFrontEnd("xs := [1, 2]\n" + line);
        CHECK_EQUAL(front->collector.errorCount(), 0U);
        return std::ranges::count_if(programText(front->program, front->names, "script"),
                                     [](const std::string& text) { return text.contains("makeList"); });
    };
    CHECK_EQUAL(listsMade("xs.removeWhere(x => x > 1)\n"), 1);
    CHECK_EQUAL(listsMade("gone := xs.removeWhere(x => x > 1)\nprint(gone)\n"), 2);
}
