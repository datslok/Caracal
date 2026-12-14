#include "test.h"

#include "build_helpers.h"

// Lists given back by the function they were given to (docs/design/returned-lists.md): the caller looks at them where
// they lie. Every program runs on a checked heap, which finds a list never freed, freed twice, or read after it was
// freed. Messages: tests/messages/check/fail_returned_looks.car and fail_returned_looks_cut.car.

// Named and with no name; the lists are the caller's as before, and a change of an element shows through the look.
TEST(aFunctionGivesBackAListItWasGiven) {
    CHECK_EQUAL(outputAtEveryLimit("returnedLook", R"(longest(a, b) := if len(a) > len(b) then a else b
same[T](x: T) := x
pick(a: List[i64], b: List[i64], first: bool) :=
    if first: return a
    return b

monday := [1.5, 2.5]
tuesday := [3.5, 4.5, 5.5]
best := longest(monday, tuesday)
tuesday[0] = 9.0
print(best, best[last], len(best))
monday.append(0.5)
tuesday.append(6.5)
print(monday, tuesday)
for x in longest(monday, [7.0]): print(x)
mine := longest(monday, tuesday).copy()
mine.append(1.0)
print(mine, tuesday)
print(pick([1], [2, 3], true), pick([1], [2, 3], false), same([4]), same(same(monday))[0])
)"),
                R"([9.0, 4.5, 5.5] 5.5 3
[1.5, 2.5, 0.5] [9.0, 4.5, 5.5, 6.5]
1.5
2.5
0.5
[9.0, 4.5, 5.5, 6.5, 1.0] [9.0, 4.5, 5.5, 6.5]
[1] [2, 3] [4] 1.5
)");
}

// The same function gives one it was given or a new one, which is freed after its last use.
TEST(aFunctionGivesBackAnInputOrANewList) {
    CHECK_EQUAL(outputAtEveryLimit("returnedLookOrNew", R"(orZero(xs) := if len(xs) > 0 then xs else [0.0]
upTo(xs: List[i64], n: i64) :=
    if len(xs) >= n: return xs
    found := xs.copy()
    while len(found) < n: found.append(len(found))
    return found
orEmpty(xs: List[u8], empty: bool) :=
    if empty: return []
    return xs

speeds := [1.0, 2.0]
none: List[f64] = []
first, second := len(orZero(speeds)), len(orZero(none))
kept := orZero(speeds)
new := orZero(none)
print(kept, new, first, second)
for n in 1 .. 4:
    row := upTo([7, 8], n)
    if n == 3: continue
    print(row)
bytes: List[u8] = [1, 2]
print(orEmpty(bytes, true), orEmpty(bytes, false))
)"),
                R"([1.0, 2.0] [0.0] 2 1
[7, 8]
[7, 8]
[7, 8, 2, 3]
[] [1, 2]
)");
}

// A list made for the call lasts as long as what may be it; a function's own list is handed over, whichever it was.
TEST(aReturnedLookKeepsItsListsAlive) {
    CHECK_EQUAL(outputAtEveryLimit("returnedLookLists", R"(longest(a, b) := if len(a) > len(b) then a else b
evens(n) :=
    found := []
    for i in 1 .. n: found.append(2 * i)
    return found
longestOf(a, b, c) := longest(longest(a, b), c)
orTens(xs: List[i64], n: i64) :=
    tens := [10]
    for i in 2 .. n: tens.append(10 * i)
    best := longest(tens, xs)
    print(len(best))
    return best
orEvens(xs, n) := longest(evens(n), xs)
either(xs, n) :=
    mine := evens(n)
    return if n > 2 then mine else xs
deep(a, b, n) := if n == 0 then longest(a, b) else (if n == 1 then evens(1) else b)

best := longest(evens(3), [1])
print(best, best[0])
print(longestOf(evens(1), evens(2), evens(3)), longestOf([1, 2, 3], [1], evens(2)))
xs := [5, 6]
print(orTens(xs, 1), orTens(xs, 3))
print(orEvens(xs, 1), orEvens(xs, 4))
print(either(xs, 1), either(xs, 3))
print(deep(xs, [1], 0), deep(xs, [1], 1), deep(xs, [1], 2))
xs.append(7)
print(xs)
)"),
                R"([2, 4, 6] 2
[2, 4, 6] [1, 2, 3]
2
3
[5, 6] [10, 20, 30]
[5, 6] [2, 4, 6, 8]
[5, 6] [2, 4, 6]
[5, 6] [2] [1]
[5, 6, 7]
)");
}

// In branches, loops and choices, beside lists and looks of other kinds.
TEST(aReturnedLookIsPickedByAnIf) {
    CHECK_EQUAL(outputAtEveryLimit("returnedLookPicked", R"(longest(a, b) := if len(a) > len(b) then a else b
grid := [[1], [2, 3], [4, 5, 6]]
xs := [7, 8]
for n in 0 .. 3:
    if n == 0:
        row := longest(xs, [9])
    elif n == 1:
        row := [n, n]
    else:
        row := grid[n - 1]
    print(row)
for n in 1 .. 2:
    row := if n == 1 then longest(grid[0], xs) else grid[2]
    print(row, if n == 1 then longest(xs, grid[2]) else [n])
xs.append(0)
kept(a, b, n) :=
    if n > 0:
        row := longest(a, b)
    else:
        row := [n]
    return row
print(kept(xs, [1], 1), kept(xs, [1], 0), xs)
rows := longest(grid, [[1]])
one := rows[1]
print(one, rows)
for row in longest(grid, [[0]]): print(len(row))
)"),
                R"([7, 8]
[1, 1]
[2, 3]
[4, 5, 6]
[7, 8] [4, 5, 6]
[4, 5, 6] [2]
[7, 8, 0] [0] [7, 8, 0]
[2, 3] [[1], [2, 3], [4, 5, 6]]
1
2
3
)");
}

// A `mut` input, a default left out, a method, an operator and an unnamed function.
TEST(everyKindOfFunctionGivesBackAnInput) {
    CHECK_EQUAL(outputAtEveryLimit("returnedLookKinds", R"(grown(xs: mut List[i64], n: i64) :=
    xs.append(n)
    return xs
orElse(xs: List[f64], other: List[f64] = [0.5, 1.5]) := if len(xs) > 0 then xs else other
Limit := struct
    most: i64

    within(self, a: List[i64], b: List[i64]) := if len(a) > self.most then b else a
(limit: Limit) * (xs: List[i64]) := if len(xs) > limit.most then [0] else xs
chosen(f, a, b) := len(f(a, b))

xs := [1, 2]
print(grown(xs, 3))
more := grown(xs, 4)
print(more, len(more))
xs.append(5)
print(xs)
none: List[f64] = []
print(orElse(none), orElse([2.5]), orElse(none, [3.5]))
other := orElse(none)
print(other)
limit := Limit(2)
print(limit.within(xs, [1]), limit.within([2], xs), limit * xs, limit * [6, 7])
print(chosen((a, b) => if len(a) > len(b) then a else b, xs, [1]))
)"),
                R"([1, 2, 3]
[1, 2, 3, 4] 4
[1, 2, 3, 4, 5]
[0.5, 1.5] [2.5] [3.5]
[0.5, 1.5]
[1] [2] [0] [6, 7]
5
)");
}

// A function calling itself, where a later call gives back what an earlier one was given.
TEST(aReturnedLookComesFromAFunctionCallingItself) {
    CHECK_EQUAL(outputAtEveryLimit("returnedLookItself", R"(swapped(a, b, n: i64) :=
    if n == 0: return a
    return swapped(b, a, n - 1)
grow(xs: List[i64], n: i64) :=
    if len(xs) >= n: return xs
    more := xs.copy()
    more.append(n)
    return grow(more, n)
padded(xs: List[i64], n: i64) := if n == 0 then xs else padded([n, n], n - 1)

a, b := [1], [2, 2]
one := swapped(a, b, 3)
print(one, swapped(a, b, 2))
print(grow([0], 3), grow(b, 1), grow(b, 4))
print(padded(a, 0), padded(a, 2))
b.append(3)
print(a, b)
)"),
                R"([2, 2] [1]
[0, 3, 3] [2, 2] [2, 2, 4, 4]
[1] [1, 1]
[1] [2, 2, 3]
)");
}

// Lists of lists: the lists inside are the caller's too, freed once.
TEST(aReturnedLookAtAListOfLists) {
    CHECK_EQUAL(outputAtEveryLimit("returnedLookRows", R"(longest(a, b) := if len(a) > len(b) then a else b
orOne(grid: List[List[i64]]) := if len(grid) > 0 then grid else [[1]]
grid := [[1, 2], [3]]
none: List[List[i64]] = []
best := longest(grid, none)
print(best, orOne(grid), orOne(none), longest(none, [[4], [5]]))
grid[1].append(4)
grid.append([6])
print(grid)
)"),
                R"([[1, 2], [3]] [[1, 2], [3]] [[1]] [[4], [5]]
[[1, 2], [3, 4], [6]]
)");
}
