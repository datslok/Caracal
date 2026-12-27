#include "test.h"

#include "build_helpers.h"

// `b.values()`, a tuple without its names (docs/design/tuples.md): all the way in, through tuples and lists. One
// holding a list is looked at where it lies, nothing copied; any other is a value of its own.

TEST(valuesDropsTheNamesOfATupleAndOfThoseInsideIt) {
    CHECK_EQUAL(outputAtEveryLimit("valuesNames", R"(b := (low := 1.0, high := 2.5)
print(b.values())
m := (at := (low := 1, high := 2), id := 3)
print(m.values(), m.values()[0])
lists := (pts := [(x := 1, y := 2), (x := 3, y := 4)], rows := [[(a := 5, b := 6)], []])
print(lists.values())
print(lists.values()[0][last], lists.values()[1][0][0][1])
plain := (1, 2)
print(plain.values(), (low := 7, high := 8).values())
print(b, m)
)"),
                R"((1.0, 2.5)
((1, 2), 3) (1, 2)
([(1, 2), (3, 4)], [[(5, 6)], []])
(3, 4) 6
(1, 2) (7, 8)
(low := 1.0, high := 2.5) (at := (low := 1, high := 2), id := 3)
)");
}

// The rule's own examples: names that clash are an error without it (fail_tuple_values.car).
TEST(tuplesWithOtherNamesCompareByTheirValues) {
    CHECK_EQUAL(outputAtEveryLimit("valuesCompared", R"(p := (x := 1.0, y := 2.0)
b := (low := 1.0, high := 2.0)
print(p == b.values(), p.values() == b, p.values() != b.values())
n := (at := (x := 1, y := 2), id := 3)
m := (at := (low := 1, high := 2), id := 3)
print(n == m.values())
m.at.high = 9
print(n == m.values())
q := (pts := [(x := 1, y := 2)], id := 3)
r := (pts := [(low := 1, high := 2)], id := 3)
print(q == r.values(), q.values() != r)
r.pts.append((low := 3, high := 4))
print(q == r.values(), q.values() != r)
print(r)
)"),
                R"(true true false
true
false
true false
false true
(pts := [(low := 1, high := 2), (low := 3, high := 4)], id := 3)
)");
}

// A written tuple's numbers stay written, each taking the type beside it as with its names on.
TEST(valuesOfAWrittenTupleKeepsItsNumbersWritten) {
    CHECK_EQUAL(outputAtEveryLimit("valuesWritten", R"(small: f32 = 0.1
at := (x := 1, y := 2)
print((small, 1) == (low := 0.1, high := 1).values())
print(((small, 1), 2) == (at := (low := 0.1, high := 1), id := 2).values())
print((at := at, id := 3) == (at := (low := 1, high := 2), id := 3).values(), (at := at, id := 0.5).values())
wide: (f64, f64) = (low := 1, high := 2).values()
print(wide)
)"),
                R"(true
true
true ((1, 2), 0.5)
(1.0, 2.0)
)");
}

// A struct is a type of its own, its fields' names with it.
TEST(valuesKeepsAStructsFieldNames) {
    CHECK_EQUAL(outputAtEveryLimit("valuesStruct", R"(Spot := struct
    x: i64
    at: (low: i64, high: i64)

b := (spot := Spot(1, (2, 3)), id := 4)
print(b.values())
)"),
                "(Spot(x = 1, at = (low := 2, high := 3)), 4)\n");
}

// With no list in it, it is small as any tuple: what changes in one doesn't show in the other.
TEST(valuesOfNumbersIsAValueOfItsOwn) {
    CHECK_EQUAL(outputAtEveryLimit("valuesOwn", R"(b := (low := 1, high := 2)
c := b.values()
c[0] = 7
b.high = 9
print(b, c)
bs := [(low := 1, high := 2), (low := 3, high := 4)]
d := bs[1].values()
d[1] = 8
bs[1].low = 5
print(bs[1], d)
plain: List[(i64, i64)] = []
for one in bs do
    plain.append(one.values())
print(plain)
big := (a := 1, b := 2, c := 3, d := 4, e := 5, f := 6)
e := big.values()
big.a = 10
e[5] = 60
print(big, e)
)"),
                R"((low := 1, high := 9) (7, 2)
(low := 5, high := 4) (3, 8)
[(1, 2), (5, 4)]
(a := 10, b := 2, c := 3, d := 4, e := 5, f := 6) (1, 2, 3, 4, 5, 60)
)");
}

// A part named `values` is that part, as one named `copy` is.
TEST(aPartNamedValuesIsFoundFirst) {
    CHECK_EQUAL(outputAtEveryLimit("valuesPart", R"(b := (values := [1, 2], id := 3)
print(b.values, b.values[1])
)"),
                "[1, 2] 2\n");
}

TEST(valuesOfATupleHoldingAListLooksAtIt) {
    CHECK_EQUAL(outputAtEveryLimit("valuesLook", R"(b := (pts := [(low := 1, high := 2)], id := 3)
c := b.values()
print(c, c[1], c[0].len())
seen: look (List[(i64, i64)], i64) = b.values()
print(seen == b)
d := b.values().copy()
d[0].append((5, 6))
d[1] = 4
b.pts.append((low := 7, high := 8))
print(b, d)
print(b.values().values())
kept := [b.values().copy(), d]
print(kept)
)"),
                R"(([(1, 2)], 3) 3 1
true
(pts := [(low := 1, high := 2), (low := 7, high := 8)], id := 3) ([(1, 2), (5, 6)], 4)
([(1, 2), (7, 8)], 3)
[([(1, 2), (7, 8)], 3), ([(1, 2), (5, 6)], 4)]
)");
}

// What nothing else names is handed on, its lists the new name's own.
TEST(valuesOfWhatACallMadeIsAValueOfItsOwn) {
    CHECK_EQUAL(outputAtEveryLimit("valuesMade", R"(made(n: i64) := (pts := [(low := n, high := n + 1)], id := n)
c := made(1).values()
c[0].append((8, 9))
c[1] = 5
print(c)
rows := []
for n in 1 .. 3 do
    rows.append(made(n).values())
print(rows)
print(made(4).values(), made(5).values()[0], made(6).values() == made(6))
xs, n := made(8).values()
print(xs, n)
print([made(1), made(2)][1].values())
)"),
                R"(([(1, 2), (8, 9)], 5)
[([(1, 2)], 1), ([(2, 3)], 2), ([(3, 4)], 3)]
([(4, 5)], 4) [(5, 6)] true
[(8, 9)] 8
([(2, 3)], 2)
)");
}

// Beside the older rules: a part of a list or a struct, an `if`, a loop, a parameter, a call.
TEST(valuesWorksWhereverATupleLies) {
    CHECK_EQUAL(outputAtEveryLimit("valuesPlaces", R"(Box := struct
    held: (pts: List[(x: i64, y: i64)], id: i64)

total(t: (List[(i64, i64)], i64)) :=
    sum := t[1]
    for p in t[0] do
        sum += p[0] * p[1]
    return sum

change(mut t: (pts: List[(x: i64, y: i64)], id: i64)) :=
    print(t.values())
    t.pts.append((x := 9, y := 9))
    t.id = t.values()[0].len()

bs := [(pts := [(x := 1, y := 2)], id := 3), (pts := [(x := 4, y := 5)], id := 6)]
box := Box((pts := [(x := 2, y := 2)], id := 1))
print(bs[1].values(), box.held.values())
print(total(bs[0].values()), total(box.held.values()))
for b in bs do
    print(b.values(), total(b.values()))
first := bs.len() == 2
picked := if first then bs[0].values() else bs[1].values()
print(picked)
print((if first then bs[1] else bs[0]).values())
change(bs[0])
change(box.held)
print(bs[0], box)
)"),
                R"(([(4, 5)], 6) ([(2, 2)], 1)
5 5
([(1, 2)], 3) 5
([(4, 5)], 6) 26
([(1, 2)], 3)
([(4, 5)], 6)
([(1, 2)], 3)
([(2, 2)], 1)
(pts := [(x := 1, y := 2), (x := 9, y := 9)], id := 2) Box(held = (pts := [(x := 2, y := 2), (x := 9, y := 9)], id := 2))
)");
}

// A tuple of the function's own, given to a call of itself that may give it back, goes on to the caller.
TEST(aCallOfItselfMayGiveBackTheValuesOfATupleMadeHere) {
    CHECK_EQUAL(
        outputAtEveryLimit("valuesHandedOver",
                           R"(passOn(a: (x: List[(p: i64, q: i64)], y: i64), n: i64) -> look (List[(i64, i64)], i64) :=
    t := (x := [(p := n, q := n)], y := n)
    if n > 0 then return passOn(t, n - 1)
    return a.values()
worked(a: (x: List[(p: i64, q: i64)], y: i64), n: i64) :=
    if n == 0 then return a.values()
    t := (x := [(p := n, q := n)], y := n)
    return worked(t, n - 1)
# That `b` may be given back is known only after the call of itself.
second(a: (x: List[(p: i64, q: i64)], y: i64), b: (x: List[(p: i64, q: i64)], y: i64), n: i64) :=
    if n == 0 then return a.values()
    if n > 1 then
        t := (x := [(p := n, q := n)], y := n)
        return second(a, t, n - 2)
    return b.values()
nines := (x := [(p := 9, q := 9)], y := 9)
print(passOn(nines, 3), passOn(nines, 0))
print(worked(nines, 3), worked(nines, 0))
print(second(nines, nines, 5), second(nines, nines, 4))
print(nines)
)"),
        R"(([(1, 1)], 1) ([(9, 9)], 9)
([(1, 1)], 1) ([(9, 9)], 9)
([(3, 3)], 3) ([(9, 9)], 9)
(x := [(p := 9, q := 9)], y := 9)
)");
}

// The caller looks at what it gave, whichever names the first line writes, or none.
TEST(aFunctionGivesBackTheValuesOfWhatItWasGiven) {
    CHECK_EQUAL(outputAtEveryLimit("valuesGivenBack", R"(bare(t) := t.values()
said(t: (pts: List[(x: i64, y: i64)], id: i64)) -> look (List[(i64, i64)], i64) := t.values()
renamed(t: (pts: List[i64], id: i64)) -> look (rows: List[i64], n: i64) := t.values()
points(t: (pts: List[(x: i64, y: i64)], id: i64)) := t.values()[0]
deeper(t: (pts: List[(x: i64, y: i64)], id: i64), n: i64) -> look (List[(i64, i64)], i64) :=
    if n == 0 then return t.values()
    return deeper(t, n - 1)

b := (pts := [(x := 1, y := 2)], id := 3)
print(bare(b), said(b), points(b), deeper(b, 3))
print(renamed((pts := [1], id := 2)).rows)
own := said(b).copy()
own[0].append((3, 4))
print(own, b)
print(bare((low := 1, high := 2)))
)"),
                R"(([(1, 2)], 3) ([(1, 2)], 3) [(1, 2)] ([(1, 2)], 3)
[1]
([(1, 2), (3, 4)], 3) (pts := [(x := 1, y := 2)], id := 3)
(1, 2)
)");
}
