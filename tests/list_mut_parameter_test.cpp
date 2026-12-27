#include "test.h"

#include "build_helpers.h"

// Lists a function changes through a `mut` parameter (docs/design/parameters.md): the caller's own list, reached by its
// address, changed inside and in size. Every program runs on a checked heap, which finds a list never freed, freed
// twice, or read after it was freed. Messages: tests/messages/check/fail_list_mut_parameters.car.

TEST(aFunctionChangesAList) {
    CHECK_EQUAL(outputAtEveryLimit("listMut", R"(Particle := struct
    x: f64
    v: f64

step(mut ps: List[Particle], dt: f64) :=
    for p in mut ps do
        p.x += p.v * dt

spawn(mut ps: List[Particle], x: f64) :=
    ps.append(Particle(x, 1))

ps := [Particle(0, 2)]
step(ps, 0.5)
spawn(ps, 10)
step(ps, 0.5)
print(ps)
)"),
                R"([Particle(x = 2.0, v = 2.0), Particle(x = 10.5, v = 1.0)]
)");
}

// Past the room it had, so its elements move, and down to nothing again.
TEST(aListGrowsAndEmptiesInACall) {
    CHECK_EQUAL(outputAtEveryLimit("listMutGrow", R"(fill(mut xs: List[i64], n: i64) -> i64 :=
    xs.reserve(2)
    for i in 1 .. n do
        xs.append(i)
    return xs.len()

empty(mut xs: List[i64]) :=
    xs.clear()
    xs.shrinkToFit()

xs: List[i64] = []
print(fill(xs, 100), xs[0], xs[last])
print(fill(xs, 3), xs.len())
empty(xs)
print(xs)
print(fill(xs, 2), xs)
)"),
                R"(100 1 100
103 103
[]
2 [1, 2]
)");
}

// With no type written, each type of list gets a copy of the function of its own; a list waiting for its type takes the
// parameter's, or is settled as by any read.
TEST(aChangedListsTypeIsFound) {
    CHECK_EQUAL(outputAtEveryLimit("listMutTypes", R"(double(mut xs) :=
    for x in mut xs do
        x *= 2

add(mut xs: List[f64], x: f64) := xs.append(x)

whole := [1, 2]
decimals := [0.5]
double(whole)
double(decimals)
print(whole, decimals)
empty := []
add(empty, 1)
written := [1, 2]
add(written, 3)
print(empty, written)
)"),
                R"([2, 4] [1.0]
[1.0] [1.0, 2.0, 3.0]
)");
}

// Handed on from one function to the next, and to itself.
TEST(aChangedListIsHandedOn) {
    CHECK_EQUAL(outputAtEveryLimit("listMutHandedOn", R"(countDown(mut xs: List[i64], n: i64) :=
    if n == 0 then
        return
    xs.append(n)
    countDown(xs, n - 1)

sum(xs: List[i64]) -> i64 :=
    total := 0
    for x in xs do
        total += x
    return total

twice(mut xs: List[i64], n: i64) -> i64 :=
    countDown(xs, n)
    countDown(xs, n)
    xs[0] = sum(xs)
    return xs.len()

xs := [10]
print(twice(xs, 3), xs)
)"),
                R"(7 [22, 3, 2, 1, 3, 2, 1]
)");
}

// The rows a function puts in, replaces, trades and drops are the caller's grid's.
TEST(aFunctionChangesRows) {
    CHECK_EQUAL(outputAtEveryLimit("listMutRows", R"(change(mut grid: List[List[i64]], n: i64) :=
    row := [n, n + 1]
    grid.append(row)
    grid[0] = [n]
    grid[1].append(n)
    last2 := mut grid[last]
    last2[0] = 0
    grid[0], grid[1] = grid[1], grid[0]

drop(mut grid: List[List[i64]]) :=
    grid.clear()

grow(mut row: List[i64], n: i64) :=
    for i in 1 .. n do
        row.append(i)

grid := [[1], [2, 3]]
change(grid, 7)
print(grid)
grow(grid[1], 2)
for row in mut grid do
    grow(row, 1)
first := mut grid[0]
grow(first, 9)
print(first.len(), first[last], grid[1], grid[2])
drop(grid)
print(grid)
)"),
                R"([[2, 3, 7], [7], [0, 8]]
13 9 [7, 1, 2, 1] [0, 8, 1]
[]
)");
}

// A list in a struct's field or a tuple, also one in a list; a `check` runs after the call.
TEST(aFunctionChangesAPartThatIsAList) {
    CHECK_EQUAL(outputAtEveryLimit("listMutPart", R"(Ship := struct
    id: i64
    points: List[f64]
    check points.len() < 9

grow(mut xs: List[f64], x: f64) := xs.append(x)

ship := Ship(1, [0.5])
grow(ship.points, ship.points[0])
print(ship)
ships := [Ship(2, []), Ship(3, [1])]
for i in 0 .. 1 do
    grow(ships[i].points, 4)
print(ships)
pair := ([1.5], 2)
grow(pair[0], 3)
print(pair)
)"),
                R"(Ship(id = 1, points = [0.5, 0.5])
[Ship(id = 2, points = [4.0]), Ship(id = 3, points = [1.0, 4.0])]
([1.5, 3.0], 2)
)");
}

// Two lists changed at once; one changed and another looked at; an element read for the call is copied before it.
TEST(aChangedListBesideOthers) {
    CHECK_EQUAL(outputAtEveryLimit("listMutBeside", R"(Wide := struct
    a: i64
    b: i64 = 2
    c: i64 = 3
    d: i64 = 4
    e: i64 = 5

both(mut xs: List[i64], mut ys: List[i64]) :=
    for y in ys do
        xs.append(y)
    ys.clear()

addAll(mut xs: List[i64], ys: List[i64]) :=
    for y in ys do
        xs.append(y)

repeat(mut wides: List[Wide], one: Wide, n: i64) :=
    for _ in 1 .. n do
        wides.append(one)

swapFirst(mut xs: List[i64], mut n: i64) := xs[0], n = n, xs[0]

xs := [1]
ys := [2, 3]
both(xs, ys)
print(xs, ys)
addAll(ys, xs)
addAll(ys, xs.copy())
print(ys)
grid := [[1], [2]]
both(grid[0], grid[1])
addAll(grid[1], grid[0])
print(grid)
wides := [Wide(1)]
repeat(wides, wides[0], 20)
print(wides.len(), wides[last])
swapFirst(xs, ys[1])
print(xs, ys)
)"),
                R"([1, 2, 3] []
[1, 2, 3, 1, 2, 3]
[[1, 2], [1, 2]]
21 Wide(a = 1, b = 2, c = 3, d = 4, e = 5)
[2, 2, 3] [1, 1, 3, 1, 2, 3]
)");
}

// What the line read before the call is kept as it was, a large struct as a copy: the list may have moved.
TEST(aLineReadsBeforeAListGrows) {
    CHECK_EQUAL(outputAtEveryLimit("listMutLine", R"(Wide := struct
    a: i64
    b: i64 = 2
    c: i64 = 3
    d: i64 = 4
    e: i64 = 5

grow(mut xs, n: i64) -> i64 :=
    for _ in 1 .. n do
        xs.append(xs[0])
    xs[0] = xs[last]
    return xs.len()

show(wide: Wide, n: i64) := print(wide.a, wide.e, n)

xs := [4]
print(xs[0] + grow(xs, 20), xs.len(), xs.len() < grow(xs, 1))
wides := [Wide(7)]
show(wides[0], grow(wides, 20))
seen := mut wides[1]
show(seen, grow(wides, 50))
print(xs[0], grow(xs, 1))
xs.append(grow(xs, 1))
twice(mut xs: List[i64], n: i64) := xs.append(n)

twice(xs, grow(xs, 1))
print(xs.len(), xs[last])
grid := [[1, 2]]
grid[0].append(grow(grid[0], 1))
print(grid)
)"),
                R"(25 21 true
7 5 21
7 5 71
4 23
27 26
[[1, 2, 1, 3]]
)");
}

// A default left out beside a changed list, methods taking one, and one of two lists.
TEST(methodsAndDefaultsChangeLists) {
    CHECK_EQUAL(outputAtEveryLimit("listMutMethods", R"(Adder := struct
    amount: i64

    put(mut self, mut xs: List[i64]) :=
        xs.append(self.amount)
        self.amount += 1

pad(mut xs: List[i64], n: i64 = 2, with: i64 = xs.len()) :=
    for _ in 1 .. n do
        xs.append(with)

adder := Adder(5)
xs := [1]
adder.put(xs)
adder.put(xs)
pad(xs)
pad(xs, 1)
pad(xs, with = 0)
print(xs, adder)
grid := [[1], [2]]
for i in 0 .. 1 do
    picked := if i == 0 then mut grid[0] else mut grid[1]
    pad(picked, 1)
print(grid)
)"),
                R"([1, 5, 6, 3, 3, 5, 0, 0] Adder(amount = 7)
[[1, 1], [2, 1]]
)");
}

// `ps = next`: the caller's list is the new one, its old one freed at the `=`, however often and on whichever way.
TEST(aFunctionGivesANewList) {
    CHECK_EQUAL(outputAtEveryLimit("listMutReplace", R"(Wide := struct
    a: i64
    b: i64 = 2
    c: i64 = 3
    d: i64 = 4
    e: i64 = 5

keepBig(mut xs: List[i64], least: i64) :=
    next := []
    for x in xs do
        if x >= least then
            next.append(x)
    xs = next

cool(mut temps: List[f64], steps: i64) :=
    for _ in 1 .. steps do
        next := []
        for t in temps do
            next.append(t / 2)
        temps = next

reset(mut xs: List[i64], n: i64) -> i64 :=
    if n == 0 then
        return xs.len()
    if n > 1 then
        xs = []
    else
        xs = [n, xs[0]]
        xs.append(n)
    return xs.len()

copied(mut xs, ys) :=
    xs = xs.copy()
    xs = ys.copy()

first(mut wides: List[Wide]) -> i64 :=
    wide := Wide(0)
    wide, wides = wides[last], [wides[0]]
    wides = [wide, wides[0]]
    return wides.len()

xs := [5, 1, 7, 3]
keepBig(xs, 4)
print(xs)
temps := [8.0, 4.0]
cool(temps, 2)
print(temps)
print(reset(xs, 0), xs)
print(reset(xs, 1), xs)
print(reset(xs, 2), xs)
copied(xs, [4])
xs.append(6)
print(xs)
wides := [Wide(7), Wide(8), Wide(9)]
print(first(wides), wides[0].a, wides[1].a, wides[1].e)
never := [1]
keepBig(never, 2)
)"),
                R"([5, 7]
[2.0, 1.0]
2 [5, 7]
3 [1, 5, 1]
0 []
[4, 6]
2 9 7 5
)");
}

// A row, a field whose `check` runs after the call, a grid with its rows, and one handed on.
TEST(aFunctionGivesANewListToAPart) {
    CHECK_EQUAL(outputAtEveryLimit("listMutReplacePart", R"(Ship := struct
    id: i64
    points: List[i64]
    check points.len() < 9

fill(mut xs: List[i64], n: i64) :=
    xs = [n, n]

fillOn(mut xs: List[i64], n: i64) :=
    fill(xs, n)
    xs.append(n)

turn(mut grid: List[List[i64]]) :=
    turned := []
    for i in 0 .. 1 do
        row := []
        for old in grid do
            row.append(old[i])
        turned.append(row)
    grid = turned
    grid[0] = [0]

grid := [[1, 2], [3, 4], [5, 6]]
fill(grid[1], 7)
print(grid)
for row in mut grid do
    fillOn(row, row.len())
turn(grid)
print(grid)
ship := Ship(1, [3])
fillOn(ship.points, 4)
ships := [Ship(2, []), Ship(3, [1])]
fill(ships[last].points, 5)
print(ship, ships)
)"),
                R"([[1, 2], [7, 7], [5, 6]]
[[0], [2, 2, 2]]
Ship(id = 1, points = [4, 4, 4]) [Ship(id = 2, points = []), Ship(id = 3, points = [5, 5])]
)");
}

// `a, b = b, a`, also with a list of the function's own: the two exchange, nothing copied or freed.
TEST(aFunctionTradesLists) {
    CHECK_EQUAL(outputAtEveryLimit("listMutTrade", R"(trade(mut a: List[i64], mut b: List[i64]) :=
    a, b = b, a

flush(mut batch: List[i64], mut log: List[List[i64]]) :=
    full: List[i64] = []
    full, batch = batch, full
    log.append(full)

rowFor(mut batch: List[i64], mut log: List[List[i64]]) :=
    batch, log[0] = log[0], batch

both(mut a: List[i64], mut b: List[i64]) :=
    a, b = [b.len()], [a.len()]

a := [1]
b := [2, 3]
trade(a, b)
print(a, b)
log := []
flush(a, log)
a.append(9)
flush(a, log)
print(a, log)
rowFor(a, log)
print(a, log)
trade(log[0], log[1])
both(a, b)
print(a, b, log)
)"),
                R"([2, 3] [1]
[] [[2, 3], [9]]
[2, 3] [[], [9]]
[1] [2] [[9], []]
)");
}

// `log.append(batch)` then `batch = []`: the caller's list moves away, and the caller has a new one on every way out.
TEST(aFunctionMovesTheListOutAndRefillsIt) {
    CHECK_EQUAL(outputAtEveryLimit("listMutMoveOut", R"(flush(mut batch: List[i64], mut log: List[List[i64]]) :=
    log.append(batch)
    batch = []

early(mut batch: List[i64], mut log: List[List[i64]], n: i64) -> i64 :=
    if n == 0 then
        return batch.len()
    taken := batch
    if n == 1 then
        batch = [n]
        return taken.len()
    for i in 1 .. n do
        batch = taken
        batch.append(i)
        taken = batch
    batch = [taken.len()]
    log.append(taken)
    return n

rotate(mut a: List[i64], mut b: List[i64], mut c: List[i64]) :=
    a, b, c = b, c, a

longer(mut a: List[i64], mut b: List[i64], mut log: List[List[i64]]) :=
    log.append(if a.len() > b.len() then a else b)
    a = [0]
    b = [0, 0]

batch := [1, 2]
log := []
flush(batch, log)
batch.append(3)
flush(batch, log)
flush(batch, log)
print(batch, log)
xs := [5]
print(early(xs, log, 0), xs)
print(early(xs, log, 1), xs)
print(early(xs, log, 3), xs, log)
grid := [[1], [2, 2], [3]]
flush(grid[1], log)
print(grid, log[last])
a := [1]
b := [2, 2]
c := [3, 3, 3]
rotate(a, b, c)
print(a, b, c)
longer(a, c, log)
print(a, c, log[last])
)"),
                R"([] [[1, 2], [3], []]
1 [5]
1 [1]
3 [4] [[1, 2], [3], [], [1, 1, 2, 3]]
[[1], [], [3]] [2, 2]
[2, 2] [3, 3, 3] [1]
[0] [0, 0] [2, 2]
)");
}
