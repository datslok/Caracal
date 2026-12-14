#include "test.h"

#include "build_helpers.h"

// Lists a function changes through a `mut` parameter (docs/design/parameters.md): the caller's own list, reached by its
// address, changed inside and in size. Every program runs on a checked heap, which finds a list never freed, freed
// twice, or read after it was freed. Messages: tests/messages/check/fail_list_mut_parameters.car.

TEST(aFunctionChangesAList) {
    CHECK_EQUAL(outputAtEveryLimit("listMut", R"(Particle := struct
    x: f64
    v: f64

step(ps: mut List[Particle], dt: f64) :=
    for p in mut ps:
        p.x += p.v * dt

spawn(ps: mut List[Particle], x: f64) :=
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
    CHECK_EQUAL(outputAtEveryLimit("listMutGrow", R"(fill(xs: mut List[i64], n: i64) -> i64 :=
    xs.reserve(2)
    for i in 1 .. n:
        xs.append(i)
    return len(xs)

empty(xs: mut List[i64]) :=
    xs.clear()
    xs.shrinkToFit()

xs: List[i64] = []
print(fill(xs, 100), xs[0], xs[last])
print(fill(xs, 3), len(xs))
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
    CHECK_EQUAL(outputAtEveryLimit("listMutTypes", R"(double(xs: mut) :=
    for x in mut xs:
        x *= 2

add(xs: mut List[f64], x: f64) := xs.append(x)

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
    CHECK_EQUAL(outputAtEveryLimit("listMutHandedOn", R"(countDown(xs: mut List[i64], n: i64) :=
    if n == 0:
        return
    xs.append(n)
    countDown(xs, n - 1)

sum(xs: List[i64]) -> i64 :=
    total := 0
    for x in xs:
        total += x
    return total

twice(xs: mut List[i64], n: i64) -> i64 :=
    countDown(xs, n)
    countDown(xs, n)
    xs[0] = sum(xs)
    return len(xs)

xs := [10]
print(twice(xs, 3), xs)
)"),
                R"(7 [22, 3, 2, 1, 3, 2, 1]
)");
}

// The rows a function puts in, replaces, trades and drops are the caller's grid's.
TEST(aFunctionChangesRows) {
    CHECK_EQUAL(outputAtEveryLimit("listMutRows", R"(change(grid: mut List[List[i64]], n: i64) :=
    row := [n, n + 1]
    grid.append(row)
    grid[0] = [n]
    grid[1].append(n)
    last2 := mut grid[last]
    last2[0] = 0
    grid[0], grid[1] = grid[1], grid[0]

drop(grid: mut List[List[i64]]) :=
    grid.clear()

grow(row: mut List[i64], n: i64) :=
    for i in 1 .. n:
        row.append(i)

grid := [[1], [2, 3]]
change(grid, 7)
print(grid)
grow(grid[1], 2)
for row in mut grid:
    grow(row, 1)
first := mut grid[0]
grow(first, 9)
print(len(first), first[last], grid[1], grid[2])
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
    check len(points) < 9

grow(xs: mut List[f64], x: f64) := xs.append(x)

ship := Ship(1, [0.5])
grow(ship.points, ship.points[0])
print(ship)
ships := [Ship(2, []), Ship(3, [1])]
for i in 0 .. 1:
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

both(xs: mut List[i64], ys: mut List[i64]) :=
    for y in ys:
        xs.append(y)
    ys.clear()

addAll(xs: mut List[i64], ys: List[i64]) :=
    for y in ys:
        xs.append(y)

repeat(wides: mut List[Wide], one: Wide, n: i64) :=
    for _ in 1 .. n:
        wides.append(one)

swapFirst(xs: mut List[i64], n: mut i64) := xs[0], n = n, xs[0]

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
print(len(wides), wides[last])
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

grow(xs: mut, n: i64) -> i64 :=
    for _ in 1 .. n:
        xs.append(xs[0])
    xs[0] = xs[last]
    return len(xs)

show(wide: Wide, n: i64) := print(wide.a, wide.e, n)

xs := [4]
print(xs[0] + grow(xs, 20), len(xs), len(xs) < grow(xs, 1))
wides := [Wide(7)]
show(wides[0], grow(wides, 20))
look := mut wides[1]
show(look, grow(wides, 50))
print(xs[0], grow(xs, 1))
xs.append(grow(xs, 1))
twice(xs: mut List[i64], n: i64) := xs.append(n)

twice(xs, grow(xs, 1))
print(len(xs), xs[last])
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

    put(self: mut, xs: mut List[i64]) :=
        xs.append(self.amount)
        self.amount += 1

pad(xs: mut List[i64], n: i64 = 2, with: i64 = len(xs)) :=
    for _ in 1 .. n:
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
for i in 0 .. 1:
    picked := if i == 0 then mut grid[0] else mut grid[1]
    pad(picked, 1)
print(grid)
)"),
                R"([1, 5, 6, 3, 3, 5, 0, 0] Adder(amount = 7)
[[1, 1], [2, 1]]
)");
}
