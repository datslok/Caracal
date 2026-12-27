#include "test.h"

#include "build_helpers.h"

#include <string>
#include <vector>

// `mut xs: slice List[i64]`, an input that takes a list or a slice and keeps its size
// (docs/design/slices-as-inputs.md). Every program runs on a checked heap. Messages:
// tests/messages/check/fail_slice_inputs.car.

// All a named slice does, on a whole list and on a slice; by functions and by a method.
TEST(aSliceInputTakesAListOrASlice) {
    CHECK_EQUAL(outputAtEveryLimit("sliceInput", R"(Ship := struct
    fuel: i64
    points: List[i64]
    paint(self, mut xs: slice List[i64]) := xs[0] = self.fuel
double(mut xs: slice List[i64]) :=
    for x in mut xs do x *= 2
set(mut xs: slice List[i64]) :=
    xs = [7, 8]
    xs[last] += 1
fill(mut xs: slice List[i64], n: i64 = 5) := xs = n
trade(mut a: slice List[i64], mut b: slice List[i64]) :=
    a, b = b, a
    a[0], a[1] = a[1], a[0]
rows(mut grid: slice List[List[i64]]) :=
    grid[0].append(5)
    grid[1] = [0]
    for row in mut grid do row[0] += 1
ships(mut fleet: slice List[Ship]) :=
    fleet[0].fuel = 3
    fleet[0].points.append(2)
    s := mut fleet[1]
    s = Ship(9, [])
u := [1, 2, 3, 4]
double(u)
double(u[0 .. 1])
part := mut u[2 .. 3]
double(part)
print(u)
set(u[1 .. 2])
print(u)
fill(u[0 .. 0])
fill(u[3 ..], 6)
fill(u[4 ..], 0)
print(u)
trade(u[0 .. 1], u[2 .. 3])
print(u)
Ship(20, []).paint(u[1 .. 2])
print(u)
grid := [[1], [2], [3]]
rows(grid)
rows(grid[1 ..])
print(grid)
fleet := [Ship(1, []), Ship(2, [1])]
ships(fleet)
print(fleet)
double(fleet[0].points)
set(xs = u[2 ..])
print(fleet[0].points, u)
)"),
                R"([4, 8, 12, 16]
[4, 7, 9, 16]
[5, 7, 9, 6]
[6, 9, 5, 7]
[6, 20, 5, 7]
[[2, 5], [2, 5], [1]]
[Ship(fuel = 3, points = [2]), Ship(fuel = 9, points = [])]
[4] [6, 20, 7, 9]
)");
}

// Handed on, to itself too, and given back; with nothing written, blanks, an `if` and a name beside it.
TEST(aSliceInputMeetsTheOldRules) {
    CHECK_EQUAL(outputAtEveryLimit("sliceInputMeets", R"(double(mut xs: slice List[i64]) :=
    for x in mut xs do x *= 2
bare(mut xs) := double(xs)
both(mut xs: slice List[i64]) :=
    bare(xs)
    double(xs[1 .. 1])
    if xs.len() > 2 then double(xs)
    if xs.len() == 2 then xs[0] = 0
down(mut xs: slice List[i64], n: i64) -> nothing :=
    if n == 0 then return
    xs[n] = n
    down(xs[.. n], n - 1)
even(mut xs: slice List[i64], n: i64) -> nothing :=
    if n > 0 then odd(xs[1 ..], n - 1)
odd(mut xs: slice List[i64], n: i64) -> nothing :=
    xs[0] = -1
    if n > 0 then even(xs[1 ..], n - 1)
swapEnds[T](mut xs: slice List[T]) := xs[0], xs[last] = xs[last], xs[0]
tail(mut xs: slice List[i64]) -> mut slice List[i64] := xs[1 ..]
tailTold(mut xs: slice List[i64]) := xs[1 ..]
all(mut xs: slice List[i64]) := xs
cell(mut xs: slice List[i64], i: i64) -> mut i64 := xs[i]
cellTold(mut xs: slice List[i64], i: i64) := xs[i]
row(mut grid: slice List[List[i64]], i: i64) -> mut List[i64] := grid[i]
pick(mut a: slice List[i64], mut b: slice List[i64], first: bool) :=
    picked := if first then mut a[0 ..] else mut b[0 ..]
    picked = [1, 1]
total(xs: List[i64]) :=
    sum := 0
    for x in xs do sum += x
    return sum
sumOf(mut xs: slice List[i64]) -> i64 :=
    own := xs.copy()
    own.append(100)
    return total(xs) + total(own)
u := [1, 2, 3, 4]
both(u)
print(u)
both(u[2 ..])
print(u)
down(u, 3)
print(u)
even(u, 4)
print(u)
swapEnds(u[0 .. 2])
names := [[0.5], [1.5]]
swapEnds(names)
print(u, names)
tail(u)[0] = 70
tailTold(u[1 ..])[0] = 71
all(u)[0] = 72
cell(u[2 ..], 1) = 73
print(u)
cellTold(u, 1) += 1
print(u)
print(sumOf(u[0 .. 1]))
grid := [[1], [2]]
row(grid[1 ..], 0).append(6)
pick(u[0 .. 1], grid[1], true)
pick(u, grid[1], false)
print(grid, u)
)"),
                R"([4, 16, 12, 16]
[4, 16, 0, 64]
[4, 1, 2, 3]
[4, -1, 2, -1]
[2, -1, 4, -1] [[1.5], [0.5]]
[72, 70, 71, 73]
[72, 71, 71, 73]
386
[[1], [1, 1]] [1, 1, 71, 73]
)");
}

// `=` writes into what was given, so its length must fit, a whole list's too; told where the `=` stands.
TEST(aSliceInputKeepsItsLength) {
    const std::string source = R"(set(mut xs: slice List[i64]) :=
    xs = [7, 8]
u := [1, 2, 3]
)";
    const std::string told = std::string("error at run time: the slice holds 3 elements, but the list written in ") +
                             "has 2\n --> program.car:2:8 in set\ncalled from program.car:4:1\n";
    CHECK_EQUAL(buildAndRun("sliceInputLength", source + "set(u)\n").errors, told);
    CHECK_EQUAL(buildAndRun("sliceInputLengthFits", source + "set(u[1 ..])\nprint(u)\n").output, "[1, 7, 8]\n");
}

// A struct with a check is checked once the call returns, as for a slice given where no type is written.
TEST(aStructAroundASliceInputIsChecked) {
    const std::string source = R"(Ship := struct
    points: List[i64]
    check points[0] > 0
fill(mut xs: slice List[i64], n: i64) := xs = n
fleet := [Ship([1, 2]), Ship([3, 4])]
)";
    const std::vector<std::string> stopped = {"fill(fleet[1].points, 0)\n", "fill(fleet[1].points[0 .. 0], 0)\n"};
    for (const std::string& line : stopped) {
        const ProgramRun run = buildAndRun("sliceInputChecked", source + line);
        CHECK_EQUAL(line + std::to_string(run.exitCode), line + std::to_string(runtimeErrorExitCode));
        CHECK(run.errors.contains("check failed: points[0] > 0"));
    }
    CHECK_EQUAL(outputAtEveryLimit("sliceInputCheckedFine", source + R"(fill(fleet[1].points[1 ..], 0)
print(fleet)
)"),
                "[Ship(points = [1, 2]), Ship(points = [3, 0])]\n");
}

// Where a whole list to change is asked for, by a function's type and an interface, one taking a slice does less than
// it may, so it fits; in a method of a struct with blanks; and a list sorted in place, each half a slice.
TEST(aSliceInputFitsWhereAListIsAsked) {
    CHECK_EQUAL(outputAtEveryLimit("sliceInputFits", R"(double(mut xs: slice List[i64]) :=
    for x in mut xs do x *= 2
Doubler := interface
    double(self, mut xs: List[i64])
Two := struct
    n: i64
    double(self, mut xs: slice List[i64]) := xs[0] *= self.n
Pair[T] := struct
    a: T
    first(self, mut xs: slice List[T]) := xs[0] = self.a
run(f: mut List[i64] -> nothing, mut u: List[i64]) := f(u)
part(f: mut slice List[i64] -> nothing, mut u: List[i64]) := f(u[0 .. 0])
through(d: Doubler, mut u: List[i64]) := d.double(u)
apply(f, mut u) := f(u)
two(mut a: slice List[i64], mut b: slice List[i64]) :=
    a[0], b[0] = b[0], a[0]
add(mut a: slice List[i64], b: List[i64]) :=
    for i in 0 ..< a.len() do a[i] += b[i]
sort(mut xs: slice List[i64]) -> nothing :=
    if xs.len() < 2 then return
    pivot := xs[last]
    k := 0
    for i in 0 ..< xs.len() do
        if xs[i] < pivot then
            xs[i], xs[k] = xs[k], xs[i]
            k += 1
    xs[k], xs[last] = xs[last], xs[k]
    sort(xs[0 ..< k])
    sort(xs[k + 1 ..])
loop(mut xs: slice List[i64]) :=
    for i in 0 ..< 3 do
        rest := mut xs[i ..]
        rest[0] += 1
u := [1, 2, 3]
run(double, u)
part(double, u)
through(Two(10), u)
apply(double, u)
print(u)
Pair(5).first(u)
two(u[0 .. 0], u[2 .. 2])
add(u[0 .. 1], u[1 .. 2].copy())
loop(u)
print(u)
s := [5, 3, 9, 1, 7, 3]
sort(s)
print(s)
e: List[i64] = []
double(e)
print(e)
)"),
                R"([80, 8, 12]
[21, 14, 6]
[1, 3, 3, 5, 7, 9]
[]
)");
}

// `f: mut slice List[i64] -> nothing`: `f` may be given a slice; functions saying `slice`, with nothing written, and
// only reading fit, by name, unnamed and handed on.
TEST(aFunctionsTypeTakesASlice) {
    CHECK_EQUAL(outputAtEveryLimit("sliceFunctionType", R"(double(mut xs: slice List[i64]) :=
    for x in mut xs do x *= 2
bump(mut xs) := xs[0] += 1
total(xs: List[i64]) -> i64 :=
    sum := 0
    for x in xs do sum += x
    return sum
part(f: mut slice List[i64] -> nothing, mut u: List[i64]) :=
    f(u[1 .. 2])
    f(u)
    named := mut u[3 ..]
    f(named)
inner(f: mut slice List[i64] -> nothing, mut u: slice List[i64]) := f(u)
handOn(f: mut slice List[i64] -> nothing, mut u: List[i64]) :=
    part(f, u)
    inner(f, u[0 .. 0])
    whole(f, u)
whole(f: mut List[i64] -> nothing, mut u: List[i64]) := f(u)
loose(f, mut u) := part(f, u)
u := [1, 2, 3, 4]
part(double, u)
print(u)
part(bump, u)
print(u)
part(total, u)
part(xs => double(xs), u)
print(u)
part(xs => bump(xs), u)
print(u)
handOn(double, u)
print(u)
handOn(bump, u)
print(u)
loose(double, u)
loose(bump, u)
print(u)
)"),
                R"([2, 8, 12, 16]
[3, 9, 12, 17]
[6, 36, 48, 68]
[7, 37, 48, 69]
[56, 296, 384, 552]
[59, 297, 384, 553]
[119, 1189, 1536, 2213]
)");
}

// Beside other inputs, a kept one too; with a blank; and with what the function gives back changed.
TEST(aFunctionsTypeTakesASliceBesideOthers) {
    CHECK_EQUAL(outputAtEveryLimit("sliceFunctionTypeBeside", R"(fill(mut xs: slice List[i64], n: i64) := xs = n
trade(mut a: slice List[i64], mut b: slice List[i64]) := a, b = b, a
load(mut xs: slice List[i64], keep ys: List[i64]) := xs = ys
swapEnds[T](mut xs: slice List[T]) := xs[0], xs[last] = xs[last], xs[0]
tail(mut xs: slice List[i64]) -> mut slice List[i64] := xs[1 ..]
cell(mut xs: slice List[i64], i: i64) -> mut i64 := xs[i]
row(mut grid: slice List[List[i64]]) -> mut List[i64] := grid[0]
one(f: (mut slice List[i64], i64) -> nothing, mut u: List[i64]) := f(u[0 .. 1], 5)
two(f: (mut slice List[i64], mut slice List[i64]) -> nothing, mut u: List[i64]) := f(u[0 .. 0], u[2 .. 2])
kept(f: (mut slice List[i64], keep List[i64]) -> nothing, mut u: List[i64]) := f(u[1 .. 2], [7, 8])
mixed(f: (mut List[i64], mut slice List[i64]) -> nothing, mut u: List[i64], mut v: List[i64]) := f(u, v[0 .. 0])
moveOver(mut a: List[i64], mut b: slice List[i64]) := a.append(b[0])
call[T](f: mut slice List[T] -> nothing, mut xs: slice List[T]) := f(xs[1 ..])
give(f: mut slice List[i64] -> mut slice List[i64], mut u: List[i64]) := f(u[1 ..])[0] = 90
number(f: (mut slice List[i64], i64) -> mut i64, mut u: List[i64]) := f(u[2 ..], 1) += 1
grown(f: mut slice List[List[i64]] -> mut List[i64], mut g: List[List[i64]]) := f(g[1 ..]).append(6)
u := [1, 2, 3, 4]
one(fill, u)
print(u)
two(trade, u)
print(u)
kept(load, u)
print(u)
v := [30]
mixed(moveOver, u, v)
print(u)
call(swapEnds, u)
print(u)
words := [0.5, 1.5, 2.5]
call(swapEnds, words)
print(words)
give(tail, u)
number(cell, u)
print(u)
grid := [[1], [2]]
grown(row, grid)
print(grid)
)"),
                R"([5, 5, 3, 4]
[3, 5, 5, 4]
[3, 7, 8, 4]
[3, 7, 8, 4, 30]
[3, 30, 8, 4, 7]
[0.5, 2.5, 1.5]
[3, 30, 90, 5, 7]
[[1], [2, 6]]
)");
}

// A slice given to `f`, then used again: `f` can't resize it, so nothing that looks at it is lost. In a method, a
// function calling itself, a loop, picked by an `if`, and beside a function that may grow its list.
TEST(aSliceGivenThroughAFunctionsTypeIsStillThere) {
    CHECK_EQUAL(outputAtEveryLimit("sliceFunctionTypeAgain", R"(Ship := struct
    points: List[i64]
    check points[0] > 0
    call(mut self, f: mut slice List[i64] -> nothing) := f(self.points[1 ..])
bump(mut xs) := xs[last] += 1
sortFrom(f: mut slice List[i64] -> nothing, mut u: slice List[i64], n: i64) -> nothing :=
    if n == 0 then return
    f(u[n ..])
    sortFrom(f, u, n - 1)
pick(f: mut slice List[i64] -> nothing, mut a: List[i64], mut b: List[i64], c: bool) :=
    p := if c then mut a[1 ..] else mut b[0 ..]
    f(p)
    for i in 0 ..< 2 do f(a[i .. i])
both(f: mut List[i64] -> nothing, g: mut slice List[i64] -> nothing, mut u: List[i64]) :=
    f(u)
    g(u[0 .. 0])
untouched(mut u) := both(xs => xs.append(9), bump, u)
ship := Ship([1, 2, 3])
ship.call(bump)
print(ship)
u := [1, 2, 3, 4]
sortFrom(bump, u, 3)
print(u)
v := [5, 6]
pick(bump, u, v, true)
pick(bump, u, v, false)
print(u, v)
untouched(u)
print(u)
sortFrom(xs => bump(xs), u, 2)
print(u)
)"),
                R"(Ship(points = [1, 2, 4])
[1, 2, 3, 7]
[3, 4, 3, 8] [5, 7]
[4, 4, 3, 8, 9]
[4, 4, 3, 8, 11]
)");
}

// `mut xs: slice List[i64]` in an interface's line: methods saying `slice`, with nothing written and only reading
// fit, a kind's and a lent one too; by an interface, a blank and a function with no types, and calling itself.
TEST(anInterfacesLineTakesASlice) {
    CHECK_EQUAL(outputAtEveryLimit("sliceInterface", R"(Painter := interface
    paint(self, mut xs: slice List[i64])
Said := struct
    implements Painter
    n: i64
    paint(self, mut xs: slice List[i64]) := xs[0] = self.n
Unsaid := struct
    implements Painter
    n: i64
    paint(self, mut xs) :=
        for x in mut xs do x += self.n
Reads := struct
    n: i64
    paint(self, xs: List[i64]) := print(xs, self.n)
Kind[T] := struct
    implements Painter
    a: T
    paint(self, mut xs: slice List[i64]) := xs[last] = 0
Holder := struct
    use inner: Said
    m: i64
part(p: Painter, mut u: List[i64]) :=
    p.paint(u[1 .. 2])
    p.paint(u)
    named := mut u[3 ..]
    p.paint(named)
inner(p: Painter, mut u: slice List[i64]) := p.paint(u)
handOn(p: Painter, mut u: List[i64]) :=
    part(p, u)
    inner(p, u[0 .. 0])
loose(p, mut u) := part(p, u)
all[T: Painter](ps: List[T], mut u: List[i64]) :=
    for p in ps do p.paint(u[2 ..])
sortFrom(p: Painter, mut u: slice List[i64], n: i64) -> nothing :=
    if n == 0 then return
    p.paint(u[n ..])
    sortFrom(p, u, n - 1)
pick(p: Painter, mut a: List[i64], mut b: List[i64], c: bool) :=
    q := if c then mut a[1 ..] else mut b[0 ..]
    p.paint(q)
    for i in 0 ..< 2 do p.paint(a[i .. i])
u := [1, 2, 3, 4]
part(Said(9), u)
print(u)
part(Unsaid(1), u)
print(u)
part(Reads(5), u)
part(Kind(0.5), u)
print(u)
part(Holder(Said(6), 1), u)
print(u)
handOn(Unsaid(2), u)
print(u)
loose(Unsaid(3), u)
loose(Said(4), u)
print(u)
all([Unsaid(1), Unsaid(2)], u)
print(u)
sortFrom(Unsaid(1), u, 3)
print(u)
v := [5, 6]
pick(Unsaid(1), u, v, true)
pick(Said(8), u, v, false)
print(u, v)
)"),
                R"([9, 9, 3, 9]
[10, 11, 5, 11]
[11, 5] 5
[10, 11, 5, 11] 5
[11] 5
[10, 11, 0, 0]
[6, 6, 0, 6]
[10, 10, 4, 10]
[4, 4, 10, 4]
[4, 4, 13, 7]
[4, 5, 15, 10]
[8, 8, 16, 11] [8, 6]
)");
}

// Beside other inputs, a kept one too; what is given back changed; a list of `ThisType`; and a type held to two
// interfaces, the second alone asking for `slice`.
TEST(anInterfacesLineTakesASliceBesideOthers) {
    CHECK_EQUAL(outputAtEveryLimit("sliceInterfaceBeside", R"(Tools := interface
    fill(mut self, mut xs: slice List[i64], n: i64)
    trade(self, mut a: slice List[i64], mut b: slice List[i64])
    load(self, mut xs: slice List[i64], keep ys: List[i64])
    move(self, mut a: List[i64], mut b: slice List[i64])
    tail(self, mut xs: slice List[i64]) -> mut slice List[i64]
    cell(self, mut xs: slice List[i64], i: i64) -> mut i64
    row(self, mut grid: slice List[List[i64]]) -> mut List[i64]
Kit := struct
    implements Tools
    used: i64
    log: List[i64]
    check used >= 0
    fill(mut self, mut xs: slice List[i64], n: i64) :=
        xs = n
        self.used += 1
        self.log.append(n)
    trade(self, mut a: slice List[i64], mut b: slice List[i64]) := a, b = b, a
    load(self, mut xs: slice List[i64], keep ys: List[i64]) := xs = ys
    move(self, mut a: List[i64], mut b: slice List[i64]) := a.append(b[0])
    tail(self, mut xs: slice List[i64]) -> mut slice List[i64] := xs[1 ..]
    cell(self, mut xs, i) := xs[i]
    row(self, mut grid) := grid[0]
useAll(mut t: Tools, mut u: List[i64], mut v: List[i64], mut g: List[List[i64]]) :=
    t.fill(u[0 .. 1], 5)
    print(u)
    t.trade(u[0 .. 0], u[2 .. 2])
    print(u)
    t.load(u[1 .. 2], [7, 8])
    t.move(u, v[0 .. 0])
    print(u)
    t.tail(u[1 ..])[0] = 90
    t.cell(u[2 ..], 1) += 1
    print(u)
    t.row(g[1 ..]).append(6)
    print(g)
Joins := interface
    join(self, mut xs: slice List[ThisType])
P := struct
    x: i64
    ys: List[i64]
    join(self, mut xs: slice List[P]) := xs[0].x = self.x
joinAll[T: Joins](a: T, mut xs: List[T]) := a.join(xs[1 ..])
First := interface
    paint(self, mut xs: List[i64])
Second := interface
    paint(self, mut xs: slice List[i64])
Both := struct
    implements First, Second
    n: i64
    paint(self, mut xs: slice List[i64]) := xs[0] = self.n
wantsSecond(p: Second, mut u: List[i64]) := p.paint(u[1 ..])
wantsFirst(p: First, mut u: List[i64]) := p.paint(u)
firstThenSecond[T: First](p: T, mut u: List[i64]) where T: Second :=
    wantsFirst(p, u)
    wantsSecond(p, u)
kit := Kit(0, [])
u := [1, 2, 3, 4]
v := [30]
g := [[1], [2]]
useAll(kit, u, v, g)
print(kit)
ps := [P(1, [1]), P(2, [2])]
joinAll(P(9, []), ps)
print(ps)
firstThenSecond(Both(3), u)
print(u)
)"),
                R"([5, 5, 3, 4]
[3, 5, 5, 4]
[3, 7, 8, 4, 30]
[3, 7, 90, 5, 30]
[[1], [2, 6]]
Kit(used = 1, log = [5])
[P(x = 1, ys = [1]), P(x = 9, ys = [2])]
[3, 3, 90, 5, 30]
)");
}

// Methods handing the slice on, to themselves, through another interface and to a method of a blank's type; an
// interface taking a struct that fits another; and a slice of a list inside a struct with a check.
TEST(aSliceGivenThroughAnInterfaceMeetsTheOldRules) {
    CHECK_EQUAL(outputAtEveryLimit("sliceInterfaceMeets", R"(Painter := interface
    paint(self, mut xs: slice List[i64])
Runner := interface
    run(self, p: Said, mut xs: slice List[i64])
Said := struct
    n: i64
    paint(self, mut xs) :=
        if xs.len() > 1 then self.paint(xs[1 ..])
        xs[0] += self.n
Mixed := struct
    implements Painter, Runner
    n: i64
    said: Said
    paint(self, mut xs) :=
        through(self.said, xs)
        xs[0], xs[last] = xs[last], xs[0]
    run(self, p, mut xs) :=
        through(p, xs)
        through(p, xs[last ..])
Pair[T: Painter] := struct
    implements Painter
    a: T
    b: T
    paint(self, mut xs) :=
        self.a.paint(xs)
        self.b.paint(xs[0 .. 0])
Lends := struct
    implements Painter
    use mixed: Mixed
Counter := struct
    points: List[i64]
    check points[0] > 0
    call(mut self, p: Painter) := p.paint(self.points[1 ..])
through(p: Painter, mut xs: slice List[i64]) := p.paint(xs)
runs(r: Runner, mut xs: List[i64]) := r.run(Said(100), xs[1 ..])
twice[T: Painter](p: T, mut a: slice List[i64], mut b: slice List[i64]) :=
    part := mut a[0 ..]
    p.paint(part)
    p.paint(b)
    part[0] += 1
    given(ys => p.paint(ys), b)
given(f: mut slice List[i64] -> nothing, mut u: slice List[i64]) := f(u)
grid := [[1, 2, 3], [4, 5, 6]]
through(Said(1), grid[1])
print(grid)
mixed := Mixed(1, Said(10))
through(mixed, grid[0])
print(grid)
runs(mixed, grid[1])
print(grid)
through(Pair(Said(1), Said(2)), grid[0])
through(Lends(mixed), grid[0][0 .. 1])
print(grid)
twice(Said(1), grid[0][0 .. 0], grid[0][1 .. 2])
print(grid)
c := Counter([1, 2, 3])
c.call(Said(5))
c.call(Pair(mixed, mixed))
print(c)
)"),
                R"([[1, 2, 3], [5, 6, 7]]
[[13, 12, 11], [5, 6, 7]]
[[13, 12, 11], [5, 106, 207]]
[[23, 26, 12], [5, 106, 207]]
[[25, 28, 14], [5, 106, 207]]
Counter(points = [1, 28, 17])
)");
}

// A written `mut xs: List[i64]` refuses slices, but every whole list fits: a row, a field, one a function gave back or
// an `if` picked, and one handed on with nothing written. With nothing written a slice fits, as does one only read.
// Messages: tests/messages/check/fail_slice_whole_inputs.car.
TEST(aWrittenListInputTakesWholeLists) {
    CHECK_EQUAL(outputAtEveryLimit("wholeInput", R"(Ship := struct
    points: List[i64]
double(mut xs: List[i64]) := xs[0] *= 2
bare(mut xs) := double(xs)
loose(mut xs) := xs[0] += 1
total(xs: List[i64]) := xs[0] + xs[last]
row(mut grid: List[List[i64]], i: i64) := grid[i]
written(mut grid: List[List[i64]], i: i64) -> mut List[i64] := grid[i]
same(mut xs) := xs
firsts(mut grid: slice List[List[i64]]) := double(grid[0])
down(mut xs: List[i64], n: i64) -> nothing :=
    if n == 0 then return
    xs[0] += n
    down(xs, n - 1)
grid := [[1], [2], [3]]
double(row(grid, 0))
double(written(grid, 0))
double(same(grid[1]))
double(grid[1 .. 2][1])
firsts(grid[1 ..])
bare(grid[0])
named := mut grid[2]
double(named)
picked := if grid[0][0] == 8 then mut grid[0] else mut grid[1]
double(picked)
print(grid)
for item in mut grid do double(item)
print(grid)
ship := Ship([5, 6])
double(ship.points)
down(ship.points, 3)
loose(ship.points[1 ..])
print(ship, total(ship.points[1 ..]))
)"),
                R"([[16], [8], [12]]
[[32], [16], [24]]
Ship(points = [16, 7]) 14
)");
}
