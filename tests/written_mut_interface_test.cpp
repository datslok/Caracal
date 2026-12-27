#include "test.h"

#include "build_helpers.h"

// `-> mut List[i64]`, `-> mut slice List[i64]` and `-> mut i64` asked for by an interface: what its method gives back
// can be changed by a function taking the interface (docs/design/given-back-to-change.md). Every program runs on a
// checked heap. Messages: tests/messages/check/fail_written_mut_interface.car.

// Methods saying it, or not; changed in place, grown, replaced, named with `mut`, given on and given back.
TEST(anInterfaceAsksForAListToChange) {
    CHECK_EQUAL(outputAtEveryLimit("interfaceMut", R"(HasRow := interface
    row(mut self, i: i64) -> mut List[i64]
Grid := struct
    implements HasRow
    rows: List[List[i64]]
    row(mut self, i: i64) -> mut List[i64] := self.rows[i]
Track := struct
    implements HasRow
    name: i64
    points: List[i64]
    row(mut self, i: i64) := self.points
Two := struct
    a: List[i64]
    b: List[i64]
    row(mut self, i) := if i == 0 then self.a else self.b
Outer := struct
    use track: Track
    n: i64
grow(mut xs: List[i64], n: i64) := xs.append(n)
change(mut t: HasRow, i: i64) :=
    t.row(i)[0] = 9
    t.row(i)[0] += 1
    t.row(i).append(5)
    grow(t.row(i), 6)
    r := mut t.row(i)
    r.append(7)
    r[1] = 20
    n := r.len()
    print(t.row(i), n)
replace(mut t: HasRow, i: i64) :=
    t.row(i) = [1, 2, 3]
    t.row(i)[1 ..] = [4, 5]
written(mut t: HasRow, i: i64) -> mut List[i64] := t.row(i)
unsaid(mut t: HasRow, i: i64) := t.row(i)
helped(mut t, i) := t.row(i).append(8)
all[T: HasRow](mut ts: List[T]) :=
    for t in mut ts do t.row(0).append(1)
    ts[0].row(0)[0] = 3
    helped(ts[last], 0)
late(mut t: HasRow, n: i64) -> mut List[i64] := if n == 0 then t.row(0) else late(t, n - 1)
only(mut t: HasRow) :=
    own := t.row(0).copy()
    own.append(100)
    total := 0
    for x in t.row(0) do total += x
    print(own.len(), total)

grid := Grid([[1, 1], [2, 2]])
change(grid, 1)
track := Track(0, [3, 3])
change(track, 0)
two := Two([4, 4], [5, 5])
change(two, 0)
change(two, 1)
outer := Outer(Track(0, [6, 6]), 1)
change(outer, 0)
print(grid.rows, track.points, two.a, two.b, outer.points)
replace(grid, 0)
replace(track, 0)
replace(two, 1)
print(grid.rows[0], track.points, two.b)
written(grid, 0).append(6)
unsaid(two, 1).append(7)
late(track, 3).append(8)
written(outer, 0) = [0]
print(grid.rows[0], two.b, track.points, outer.points)
tracks := [Track(0, [1]), Track(1, [2])]
all(tracks)
print(tracks[0].points, tracks[1].points)
only(track)
)"),
                R"([10, 20, 5, 6, 7] 5
[10, 20, 5, 6, 7] 5
[10, 20, 5, 6, 7] 5
[10, 20, 5, 6, 7] 5
[10, 20, 5, 6, 7] 5
[[1, 1], [10, 20, 5, 6, 7]] [10, 20, 5, 6, 7] [10, 20, 5, 6, 7] [10, 20, 5, 6, 7] [10, 20, 5, 6, 7]
[1, 4, 5] [1, 4, 5] [1, 4, 5]
[1, 4, 5, 6] [1, 4, 5, 7] [1, 4, 5, 8] [0]
[3, 1] [2, 1, 8]
5 18
)");
}

// Asked of an element of a list, through a function with no types, in a swap and a loop, by a function calling itself,
// and of a struct with a check.
TEST(whatAnInterfaceGivesToChangeMeetsOtherRules) {
    CHECK_EQUAL(outputAtEveryLimit("interfaceMutBeside", R"(Grid := interface
    row(mut self, i: i64) -> mut List[i64]
    part(mut self, i: i64) -> mut slice List[i64]
    cell(mut self, i: i64) -> mut i64
Rows := struct
    implements Grid
    rows: List[List[i64]]
    row(mut self, i: i64) -> mut List[i64] := self.rows[i]
    part(mut self, i: i64) := self.rows[i][0 .. 1]
    cell(mut self, i: i64) := self.rows[i][0]
Counted := struct
    implements Grid
    xs: List[i64]
    check xs.len() > 0
    row(mut self, i: i64) := self.xs
    part(mut self, i: i64) := self.xs[0 .. 1]
    cell(mut self, i: i64) := self.xs[i]
rec(mut g: Grid, n: i64) -> mut i64 :=
    if n == 0 then return g.cell(0)
    rec(g, n - 1) += 1
    return g.cell(1)
swaps(mut g: Grid) :=
    a := g.cell(0)
    b := g.cell(1)
    g.cell(0) = b
    g.cell(1) = a
twoGrids(mut a: Grid, mut b: Grid) :=
    n := b.cell(0)
    a.row(0).append(n)
    b.cell(0) = a.cell(0) + 1
    a.part(0)[0 ..] = b.part(0)
    for x in mut a.row(0) do x += 1
inList[T: Grid](mut gs: List[T], i: i64) :=
    gs[i].row(0).append(60)
    gs[i].cell(0) += 5
    gs[i].part(0)[1] = 61
    r := mut gs[i].row(0)
    r.append(62)
picks[T: Grid](mut gs: List[T], i: i64) -> mut List[i64] := gs[i].row(0)
through(mut g, i) := g.row(i)
outer(mut g: Grid) :=
    through(g, 0).append(70)
    m := mut through(g, 0)
    m[0] = 71

g := Rows([[1, 2], [3, 4]])
h := Rows([[5, 6], [7, 8]])
swaps(g)
print(g.rows)
twoGrids(g, h)
print(g.rows, h.rows)
rec(g, 2) = 40
print(g.rows)
gs := [Rows([[1, 2]]), Rows([[9, 9]])]
inList(gs, 1)
picks(gs, 0).append(10)
print(gs[0].rows, gs[1].rows)
outer(h)
print(h.rows)
c := Counted([1, 2])
swaps(c)
outer(c)
print(c.xs)
)"),
                R"([[3, 2], [1, 4]]
[[5, 7, 6], [1, 4]] [[4, 6], [7, 8]]
[[6, 7, 6], [40, 4]]
[[1, 2, 10]] [[14, 61, 60, 62]]
[[71, 6, 70], [7, 8]]
[71, 1, 70]
)");
}

// A slice asked for: methods giving one, a whole list, or either.
TEST(anInterfaceAsksForASliceToChange) {
    CHECK_EQUAL(outputAtEveryLimit("interfaceMutSlice", R"(HasMiddle := interface
    middle(mut self) -> mut slice List[i64]
Said := struct
    implements HasMiddle
    xs: List[i64]
    middle(mut self) -> mut slice List[i64] := self.xs[1 .. 2]
Unsaid := struct
    implements HasMiddle
    xs: List[i64]
    middle(mut self) := self.xs[1 .. 2]
Whole := struct
    implements HasMiddle
    xs: List[i64]
    middle(mut self) -> mut List[i64] := self.xs
Either := struct
    implements HasMiddle
    xs: List[i64]
    all: bool
    middle(mut self) := if self.all then self.xs else self.xs[1 .. 2]
double(mut xs) :=
    for x in mut xs do x *= 2
change(mut t: HasMiddle) :=
    t.middle()[0] = 7
    double(t.middle())
    m := mut t.middle()
    m[last] += 1
    n := m.len()
    t.middle()[0 .. 0] = 5
    t.middle()[1 ..] = [30]
    print(t.middle(), n)
written(mut t: HasMiddle) -> mut slice List[i64] := t.middle()

a := Said([1, 2, 3, 4])
b := Unsaid([1, 2, 3, 4])
c := Whole([1, 2])
d := Either([1, 2, 3, 4], false)
e := Either([1, 2], true)
change(a)
change(b)
change(c)
change(d)
change(e)
print(a.xs, b.xs, c.xs, d.xs, e.xs)
written(a) = [8, 9]
written(c) = [8, 9]
written(e)[0] = 6
print(a.xs, c.xs, e.xs)
)"),
                R"([5, 30] 2
[5, 30] 2
[5, 30] 2
[5, 30] 2
[5, 30] 2
[1, 5, 30, 4] [1, 5, 30, 4] [5, 30] [1, 5, 30, 4] [5, 30]
[1, 8, 9, 4] [8, 9] [6, 30]
)");
}

// Numbers, structs with lists and without, `ThisType`, and a kind of a struct with a blank.
TEST(anInterfaceAsksForANumberOrAStructToChange) {
    CHECK_EQUAL(outputAtEveryLimit("interfaceMutNumber", R"(P := struct
    x: i64
    y: i64
    move(mut self, n: i64) := self.x += n
Ship := struct
    fuel: i64
    points: List[i64]
Holds := interface
    cell(mut self, i: i64) -> mut i64
    at(mut self, i: i64) -> mut P
    ship(mut self) -> mut Ship
    itself(mut self) -> mut ThisType
    count: i64
Said := struct
    implements Holds
    xs: List[i64]
    ps: List[P]
    own: Ship
    count: i64
    cell(mut self, i: i64) -> mut i64 := self.xs[i]
    at(mut self, i: i64) -> mut P := self.ps[i]
    ship(mut self) -> mut Ship := self.own
    itself(mut self) -> mut Said := self
Unsaid := struct
    implements Holds
    a: i64
    b: i64
    p: P
    ships: List[Ship]
    count: i64
    cell(mut self, i) := if i == 0 then self.a else self.b
    at(mut self, i: i64) := self.p
    ship(mut self) := self.ships[last]
    itself(mut self) := self
put(mut x: i64, n: i64) := x = n
change(mut h: Holds) :=
    h.cell(0) = 10
    h.cell(0) += 1
    put(h.cell(1), 20)
    x := mut h.cell(1)
    x += 2
    own := h.cell(1)
    own = 0
    h.at(0).x = 5
    h.at(0).move(3)
    h.ship().fuel = 6
    h.ship().points.append(7)
    h.itself().count = 8
    h.itself().cell(0) += 100
    print(h.cell(0) + h.cell(1), own, h.at(0), h.ship().points)
cellOf(mut h: Holds, i: i64) -> mut i64 := h.cell(i)
unsaidCell(mut h: Holds, i: i64) := h.cell(i)

HasItem := interface
    item(mut self) -> mut i64
Box[T] := struct
    value: T
    item(mut self) -> mut T := self.value
Loose[T] := struct
    values: List[T]
    item(mut self) := self.values[0]
bump(mut b: HasItem) := b.item() += 1

said := Said([1, 2], [P(1, 2)], Ship(1, [1]), 0)
unsaid := Unsaid(1, 2, P(1, 2), [Ship(1, [1])], 0)
change(said)
change(unsaid)
cellOf(said, 1) = 3
unsaidCell(unsaid, 1) += 1
print(said.xs, said.ps, said.own, said.count)
print(unsaid.a, unsaid.b, unsaid.p, unsaid.ships, unsaid.count)
box := Box(4)
loose := Loose([6])
bump(box)
bump(loose)
print(box.value, loose.values)
)"),
                R"(133 0 P(x = 8, y = 2) [1, 7]
133 0 P(x = 8, y = 2) [1, 7]
[111, 3] [P(x = 8, y = 2)] Ship(fuel = 6, points = [1, 7]) 8
111 23 P(x = 8, y = 2) [Ship(fuel = 6, points = [1, 7])] 8
5 [7]
)");
}
