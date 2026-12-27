#include "test.h"

#include "build_helpers.h"

// Lists of a blank's type, `total[T: Adds](xs: List[T])` (docs/design/parameters.md): one `T` for the elements and
// whatever else is a `T` in the call. Every program runs on a checked heap, which finds a list never freed, freed
// twice, or read after it was freed. Messages: tests/messages/check/fail_blank_lists.car.

namespace {

const std::string interfaces = R"(Adds := interface
    (a: ThisType) + (b: ThisType) -> ThisType

Averages := interface
    (a: ThisType) + (b: ThisType) -> ThisType
    (a: ThisType) / (n: i64) -> ThisType

)";

} // namespace

TEST(blankListTakesAListOfAnything) {
    CHECK_EQUAL(outputAtEveryLimit("blankListAnything", interfaces + R"(Vec := struct
    x: f64
    y: f64

(a: Vec) + (b: Vec) := Vec(a.x + b.x, a.y + b.y)
(a: Vec) / (n: i64) := Vec(a.x / n, a.y / n)

mean[T: Averages](xs: List[T]) -> T :=
    total := xs[0]
    for i in 1 ..< xs.len() do
        total = total + xs[i]
    return total / xs.len()

ends[T](xs: List[T]) := (xs[0], xs[last])

heights := [1.5, 2.5, 5]
small: List[f32] = [0.5, 0.25]
print(mean(heights), mean(small), mean([Vec(1, 2), Vec(3, 6)]))
print(ends(heights), ends([1, 2, 3]), ends([true, false]), ends([(1, 0.5), (2, 1)]))
heights.append(1)
print(mean(heights), ends(heights), heights)
)"),
                R"(3.0 0.375 Vec(x = 2.0, y = 4.0)
(1.5, 5.0) (1, 3) (true, false) ((1, 0.5), (2, 1.0))
2.5 (1.5, 1.0) [1.5, 2.5, 5.0, 1.0]
)");
}

// A list written in the call joins the others' type, as a written number does; a variable's list stays what it is.
TEST(blankListSharesTWithTheOthers) {
    CHECK_EQUAL(outputAtEveryLimit("blankListShared", R"(with[T](xs: List[T], x: T) := (xs[0], x)
both[T](xs: List[T], ys: List[T]) := (xs[0], ys[last], xs.len() + ys.len())
tiny: List[u8] = [200, 1]
halves := [0.5, 1.5]
single: List[f32] = [0.1]
n := 3
print(with([1, 2], 2.5), with(halves, n), with(halves, 4), with(tiny, 7), with(single, 0.1))
print(both(tiny, [3, 4]), both([1], halves), both([1, 2], [0.5]), both([n], [4]), with([300], n))
)"),
                R"((1.0, 2.5) (0.5, 3.0) (0.5, 4.0) (200, 7) (0.1, 0.1)
(200, 4, 4) (1.0, 1.5, 3) (1.0, 0.5, 3) (3, 4, 2) (300, 3)
)");
}

// The elements may be lists, tuples or pairs holding the `T`.
TEST(blankListOfWhatHoldsTheT) {
    CHECK_EQUAL(outputAtEveryLimit("blankListInside", R"(Pair[T] := struct
    first: T
    second: T

corner[T](grid: List[List[T]]) := grid[last][0]
firstKey[K, V](entries: List[(K, V)]) := entries[0][0]
seconds[T](pairs: List[Pair[T]], at: i64) := pairs[at].second
deep[T](t: (List[T], i64)) := t[0][t[1]]

grid := [[1, 2], [3]]
print(corner(grid), corner([[], [2.5]]), corner([[(0, 1.5)], [(1.5, 0)]]))
print(firstKey([(true, 1), (false, 2)]), firstKey([(1, 2), (1.5, 3)]))
pairs := [Pair(1, 2), Pair(3, 4)]
print(seconds(pairs, 1), seconds([Pair(0.5, 1)], 0), deep(([4, 5, 6], 2)))
)"),
                R"(3 2.5 (1.5, 0.0)
true 1.0
4 1.0 6
)");
}

TEST(blankListChangedByTheFunction) {
    CHECK_EQUAL(outputAtEveryLimit("blankListChanged", R"(addTwice[T](mut xs: List[T], x: T) :=
    xs.append(x)
    xs.append(x)

turn[T](mut xs: List[T]) :=
    for i in 0 ..< xs.len() // 2 do
        xs[i], xs[last - i] = xs[last - i], xs[i]

restart[T](mut xs: List[T], x: T) :=
    old := xs
    xs = [x]
    print(old)

halves := [0.5]
addTwice(halves, 2)
turn(halves)
print(halves)
restart(halves, 7)
print(halves)
grid := [[1], [2, 3]]
turn(grid)
grid[0].append(4)
turn(grid[0])
print(grid)
)"),
                R"([2.0, 2.0, 0.5]
[2.0, 2.0, 0.5]
[7.0]
[[4, 3, 2], [1]]
)");
}

// A list waiting for its type takes the one the call gives `T`; with nothing else to go on, it is read as it is.
TEST(blankListSettlesAWaitingList) {
    CHECK_EQUAL(outputAtEveryLimit("blankListWaiting", R"(add[T](mut xs: List[T], x: T) := xs.append(x)
size[T](xs: List[T]) := xs.len()
both[T](xs: List[T], ys: List[T]) := (xs[0], ys[0])
addRow[T](mut rows: List[List[T]], x: T) := rows.append([x])

results := []
add(results, 1.5)
add(results, 2)
print(results)
bytes := [1, 2]
small: u8 = 250
add(bytes, small)
print(bytes)
whole := [1, 2]
print(size(whole), whole)
tiny: List[u8] = [9]
waits := [7]
print(both(tiny, waits), waits)
rows := [[]]
addRow(rows, true)
print(rows)
picked := [0, 0]
add(picked, 0.5)
print(picked)
)"),
                R"([1.5, 2.0]
[1, 2, 250]
2 [1, 2]
(9, 7) [7]
[[], [true]]
[0.0, 0.0, 0.5]
)");
}

// An empty list says nothing of `T`, which the rest of the call then does.
TEST(blankListMayBeEmpty) {
    CHECK_EQUAL(outputAtEveryLimit("blankListEmpty", R"(with[T](xs: List[T], x: T) :=
    own: List[T] = [x]
    own.append(x)
    return xs.len() + own.len()
count[T](xs: List[T], x: T) := xs.len()
longest[T](xs: List[T], ys: List[T] = []) := if xs.len() > ys.len() then xs.len() else ys.len()
map[T, U](xs: List[T], f: T -> U) :=
    made: List[U] = []
    for x in xs do
        made.append(f(x))
    print(made)

print(with([], 1.5), count([[]], [1]), longest([1, 2]), longest([], [2.5]))
map([1, 2, 3], n => n / 2)
map([0.5, 1.5], x => x > 1)
none: List[i64] = []
map(none, n => n)
)"),
                R"(2 1 2 1
[0.5, 1.0, 1.5]
[false, true]
[]
)");
}

// Handed on to another such function, to itself, and to a method or an operator with the same blank.
TEST(blankListHandedOn) {
    CHECK_EQUAL(outputAtEveryLimit("blankListHandedOn", interfaces + R"(Pair[T] := struct
    first: T
    second: T

    give(self, mut xs: List[T]) :=
        xs.append(self.first)
        xs.append(self.second)

(p: Pair[f64]) * (xs: List[f64]) := p.first * xs[0]
[T: Adds](p: Pair[T]) + (xs: List[T]) := Pair(p.first + xs[0], p.second + xs[last])

totalFrom[T: Adds](xs: List[T], start: i64, sum: T) -> T :=
    if start == xs.len() then
        return sum
    return totalFrom(xs, start + 1, sum + xs[start])

total[T: Adds](xs: List[T]) -> T := totalFrom(xs, 1, xs[0])
apply(f: List[i64] -> i64, xs: List[i64]) := f(xs)

xs := [1, 2, 3]
pair := Pair(4, 5)
pair.give(xs)
print(xs, total(xs), apply(total, xs))
print(pair + xs, Pair(0.5, 1) + [2.5, 1], Pair(2.0, 1) * [3, 1])
)"),
                R"([1, 2, 3, 4, 5] 15 15
Pair(first = 5, second = 10) Pair(first = 3.0, second = 2.0) 6.0
)");
}

// A default given or left out, beside a list: left out, it says what `T` is where the list is empty, as if written.
TEST(blankListBesideADefault) {
    CHECK_EQUAL(outputAtEveryLimit("blankListDefault", R"(Whole := interface
    writtenWhole -> ThisType
    (a: ThisType) + (b: ThisType) -> ThisType

fill[T: Whole](mut xs: List[T], value: T = 0) := xs.append(value)
sumFrom[T: Whole](xs: List[T], start: T = 1) -> T :=
    added := start
    for x in xs do
        added += x
    return added

bytes: List[u8] = [1, 2]
fill(bytes)
print(bytes, sumFrom(bytes), sumFrom([0.5]), sumFrom([], 4), sumFrom([]), sumFrom([], 2.5))
waits := []
fill(waits)
fill(waits)
print(waits)
)"),
                R"([1, 2, 0] 4 1.5 4 1 2.5
[0, 0]
)");
}

// What a call may do with any list: trade two, change each element, take what an `if` picks.
TEST(blankListTradedPickedAndLoopedOver) {
    CHECK_EQUAL(outputAtEveryLimit("blankListTraded", R"(trade[T](mut a: List[T], mut b: List[T]) :=
    a, b = b, a
call[T](mut xs: List[T], f: T -> T) :=
    for x in mut xs do
        x = f(x)
show[T](xs: List[T], x: T) := print(xs, x)

n := 3
one := [1]
other := []
trade(one, other)
print(one, other)
grid := [[1], [2, 3]]
at := n - 2
trade(grid[0], grid[at])
show(grid, [5])
show(if n > 2 then grid[0] else [7], 4)
waits := [1, 2]
call(waits, x => x * 2)
print(waits)
show([(n, 0.5), (0.5, 1)], (1, 2))
)"),
                R"([] [1]
[[2, 3], [1]] [5]
[2, 3] 4
[2, 4]
[(3.0, 0.5), (0.5, 1.0)] (1.0, 2.0)
)");
}
