#include "test.h"

#include "build_helpers.h"

// Lists given to functions that only look at them (docs/design/parameters.md): nothing is copied or moved, and the
// caller still owns the list. Every program runs on a checked heap, which finds a list never freed, freed twice, or
// read after it was freed. Messages: tests/messages/check/fail_list_parameters.car.

TEST(aFunctionLooksAtAList) {
    CHECK_EQUAL(outputAtEveryLimit("listParameter", R"(mean(xs: List[f64]) -> f64 :=
    total := 0.0
    for x in xs do
        total += x
    return total / xs.len()

ends(xs: List[f64]) := (xs[0], xs[last])

temps: List[f64] = [20, 80, 20]
print(mean(temps), ends(temps))
temps.append(40)
print(mean(temps), ends(temps))
print(temps)
moved := temps
print(mean(moved))
)"),
                R"(40.0 (20.0, 20.0)
40.0 (20.0, 40.0)
[20.0, 80.0, 20.0, 40.0]
40.0
)");
}

// With no type written, each type of list gets a copy of the function of its own.
TEST(aFunctionWithNoTypesLooksAtAList) {
    CHECK_EQUAL(outputAtEveryLimit("listParameterUntyped", R"(total(xs) :=
    sum := xs[0]
    for i in 1 ..< xs.len() do
        sum += xs[i]
    return sum

show(xs, n) := print(xs, n)

whole := [1, 2, 3]
decimals := [0.5, 0.25]
print(total(whole), total(decimals))
show(whole, 1)
show([[1], [2, 3]], 2)
)"),
                R"(6 0.75
[1, 2, 3] 1
[[1], [2, 3]] 2
)");
}

// Handed on from one function to the next, and to itself.
TEST(aListLookedAtIsHandedOn) {
    CHECK_EQUAL(outputAtEveryLimit("listParameterHandedOn", R"(sumFrom(xs: List[i64], start: i64) -> i64 :=
    if start == xs.len() then
        return 0
    return xs[start] + sumFrom(xs, start + 1)

sum(xs: List[i64]) := sumFrom(xs, 0)

twice(xs: List[i64]) := sum(xs) + sum(xs)

xs := [1, 2, 3, 4]
print(twice(xs), xs)
)"),
                R"(20 [1, 2, 3, 4]
)");
}

// A list with no name is freed once the call is over, also where a default is left out.
TEST(aListMadeForACallIsFreedAfterIt) {
    CHECK_EQUAL(outputAtEveryLimit("listParameterMade", R"(scaled(xs: List[f64], factor: f64 = 2.0) := xs[0] * factor

counted(n: i64, xs: List[i64] = [7, 8, 9]) := n + xs.len()

xs := [1.5, 2.5]
for turn in 1 .. 3 do
    print(scaled([turn -> f64, 1]), scaled(xs.copy()), scaled(xs), scaled(xs, 3.0))
print(counted(1), counted(1, [4]), counted(1, []))
print(xs)
)"),
                R"(2.0 3.0 3.0 4.5
4.0 3.0 3.0 4.5
6.0 3.0 3.0 4.5
4 2 1
[1.5, 2.5]
)");
}

// A variable waiting for its type takes the parameter's; with none written it is settled as by any read.
TEST(aWaitingListTakesTheParametersType) {
    CHECK_EQUAL(outputAtEveryLimit("listParameterWaiting", R"(count(xs: List[f64]) := xs.len()

first(xs) := xs[0]

empty := []
print(count(empty), empty)
empty.append(1)
written := [1, 2]
print(count(written), written, empty)
whole := [3, 4]
print(first(whole), whole)
)"),
                R"(0 []
2 [1.0, 2.0] [1.0]
3 [3, 4]
)");
}

// What lies in a list or a struct, a look, and one of two lists.
TEST(aPartThatIsAListIsLookedAt) {
    CHECK_EQUAL(outputAtEveryLimit("listParameterPart", R"(Ship := struct
    id: i64
    points: List[f64]

sum(xs: List[f64]) :=
    total := 0.0
    for x in xs do
        total += x
    return total

ids(ships: List[Ship]) :=
    total := 0
    for ship in ships do
        total += ship.id
    return total

grid := [[1.0, 2.0], [3.0]]
print(sum(grid[0]), sum(grid[last]))
for row in grid do
    print(sum(row))
row := grid[0]
print(sum(row), sum(if grid.len() > 5 then grid[0] else grid[1]))
ships := [Ship(1, [1.5, 2]), Ship(2, [4])]
print(sum(ships[0].points), ids(ships))
ship := Ship(3, [5, 6])
print(sum(ship.points), ship)
)"),
                R"(3.0 3.0
3.0
3.0
3.0 3.0
3.5 3
11.0 Ship(id = 3, points = [5.0, 6.0])
)");
}

// Looks, rows and loops work on a parameter as on a variable, and `.copy()` gives a list of one's own.
TEST(aParameterListIsReadAsAVariableIs) {
    CHECK_EQUAL(outputAtEveryLimit("listParameterInside", R"(longest(grid: List[List[i64]]) -> i64 :=
    most := 0
    for row in grid do
        if row.len() > most then
            most = row.len()
    return most

widest(grid: List[List[i64]]) :=
    row := grid[0]
    other := if row.len() > 1 then grid[0] else grid[1]
    print(row, other, if row.len() > 5 then row else grid[last])

grown(xs: List[i64]) :=
    ys := xs.copy()
    ys.append(9)
    print(xs, ys)

grid := [[1], [2, 3], [4, 5, 6]]
print(longest(grid))
widest(grid)
grown(grid[1])
print(grid)
)"),
                R"(3
[1] [2, 3] [4, 5, 6]
[2, 3] [2, 3, 9]
[[1], [2, 3], [4, 5, 6]]
)");
}

// A small element is copied out before the call changes it; a list beside another's element is fine.
TEST(aListBesideAnotherListsElement) {
    CHECK_EQUAL(outputAtEveryLimit("listParameterBeside", R"(Ship := struct
    fuel: i64
    hits: i64 = 0

    avoid(mut self, others: List[Ship]) :=
        for other in others do
            self.hits += other.fuel

fill(mut ship: Ship, amounts: List[i64]) -> i64 :=
    ship.fuel += amounts[0]
    return ship.fuel

show(n: i64, ships: List[Ship]) := print(n, ships)

ships := [Ship(1), Ship(2)]
rocks := [Ship(10), Ship(20)]
ships[0].avoid(rocks)
for ship in mut ships do
    ship.avoid(rocks)
alone := Ship(5)
alone.avoid(ships)
print(alone)
amounts := [3, 4]
show(fill(ships[1], amounts), ships)
fleets := [[Ship(1)], [Ship(2)]]
fleets[0][0].avoid(fleets[1])
print(fleets[0], fill(fleets[1][0], amounts))
)"),
                R"(Ship(fuel = 5, hits = 3)
5 [Ship(fuel = 1, hits = 60), Ship(fuel = 5, hits = 30)]
[Ship(fuel = 1, hits = 2)] 5
)");
}

// A method takes a list, and a function taking one is a value like any other.
TEST(methodsAndFunctionValuesTakeLists) {
    CHECK_EQUAL(outputAtEveryLimit("listParameterValues", R"(Line := struct
    slope: f64

    at(self, xs: List[f64]) := self.slope * xs[0]

apply(f: List[f64] -> f64, xs: List[f64]) := f(xs)

last2(xs: List[f64]) := xs[last] * 2

data := [1.5, 2.5]
print(Line(2).at(data))
print(apply(last2, data), apply(xs => xs[0], data))
largest := last2
print(largest(data), data)
)"),
                R"(3.0
5.0 1.5
5.0 [1.5, 2.5]
)");
}
