#include "test.h"

#include "build_helpers.h"

// A struct passes where a tuple with exactly its fields is expected (docs/design/struct-as-tuple.md).
// What doesn't pass: tests/messages/check/fail_struct_as_tuple.car.

namespace {

const std::string shapes = R"(Vec2 := struct
    x: f64
    y: f64

Cell := struct
    y: i64
    x: i64

Pair[T] := struct
    x: T
    y: T

at(center: (x: f64, y: f64), r: f64) := center.x + 10 * center.y + r

)";

} // namespace

TEST(aStructPassesAsATupleToACall) {
    CHECK_EQUAL(outputAtEveryLimit("structAsTupleCall", shapes + R"(show(p) := at(p, 0)
shifted(d: f64, p: (x: f64, y: f64) = Vec2(5, 6)) := p.x + d
change(p: (x: f64, y: f64), mut v: Vec2) :=
    v.x = 50
    return p.x

through(f: ((x: f64, y: f64), f64) -> f64, v: Vec2) := f(v, 3)
made(f: f64 -> (x: f64, y: f64)) := f(3)

v := Vec2(1, 2)
print(at(v, 0.5), at(Vec2(3, 4), 0), at(r = 1, center = v), show(v))
print(shifted(1), shifted(1, v))
print(through((p, k) => p.x - p.y * k, v), made(k => Vec2(k, 2 * k)))
print(change(v, v), v)
)"),
                R"(21.5 43.0 22.0 21.0
6.0 2.0
-5.0 (x := 3.0, y := 6.0)
1.0 Vec2(x = 50.0, y = 2.0)
)");
}

// By name, never by place, and a whole number becomes a decimal as a tuple's part does.
TEST(aStructPassesAsATupleByItsFieldsNames) {
    CHECK_EQUAL(outputAtEveryLimit("structAsTupleNames", shapes + R"(c := Cell(y = 7, x = 8)
print(at(c, 0), at(Pair(1, 2), 0), at(Pair(0.5, 2), 0))
q: (x: f64, y: f64) = c
w: (y: i64, x: i64) = c
u: (x: i64, y: i64) = c
print(q, w, u)
)"),
                R"(78.0 21.0 20.5
(x := 8.0, y := 7.0) (y := 7, x := 8) (x := 8, y := 7)
)");
}

// Everywhere the type is expected; the tuple is a copy, so the struct changing later leaves it.
TEST(aStructPassesAsATupleWhereverOneIsExpected) {
    CHECK_EQUAL(outputAtEveryLimit("structAsTuplePlaces", shapes + R"(Circle := struct
    center: (x: f64, y: f64)
    r: f64

origin(p: Vec2) -> (x: f64, y: f64) := p
early(p: Vec2, far: bool) -> (x: f64, y: f64) :=
    if far then
        return (9, 9)
    return p

v := Vec2(1, 2)
q: (x: f64, y: f64) = v
v.x = 100
print(q, v)
q = Vec2(7, 8)
n := 0
print(q)
q, n = v, 3
print(q, n)
print(origin(v), early(v, true), early(v, false))
trail: List[(x: f64, y: f64)] = []
for i in 0 ..< 3 do
    trail.append(Vec2(i, i))
trail[0] = Cell(1, 2)
trail[1 .. 2] = Vec2(5, 5)
print(trail)
waits := []
waits.append((x := 0.5, y := 1.5))
waits.append(v)
print(waits)
print(Circle(v, 2), Circle(center = Vec2(1, 1), r = 3))
)"),
                R"((x := 1.0, y := 2.0) Vec2(x = 100.0, y = 2.0)
(x := 7.0, y := 8.0)
(x := 100.0, y := 2.0) 3
(x := 100.0, y := 2.0) (x := 9.0, y := 9.0) (x := 100.0, y := 2.0)
[(x := 2.0, y := 1.0), (x := 5.0, y := 5.0), (x := 5.0, y := 5.0)]
[(x := 0.5, y := 1.5), (x := 100.0, y := 2.0)]
Circle(center = (x := 100.0, y := 2.0), r = 2.0) Circle(center = (x := 1.0, y := 1.0), r = 3.0)
)");
}

// All the way in: a struct in a struct, and one in a tuple, written or not.
TEST(aStructInsideAnotherPassesAsATuple) {
    CHECK_EQUAL(outputAtEveryLimit("structAsTupleInside", shapes + R"(Body := struct
    mass: f64
    at: Vec2

weigh(b: (at: (x: f64, y: f64), mass: f64)) := b.at.x + b.at.y * b.mass

v := Vec2(1, 2)
t := (at := v, mass := 5)
print(weigh(Body(3, v)), weigh((at := v, mass := 4)), weigh(t))
b := Body(3, v)
print(at(b.at, 0))
)"),
                R"(7.0 9.0 11.0
21.0
)");
}

// The tuple's list is only looked at, or moved with `keep`: freed once either way, and still there after the call.
TEST(aStructBesideAListInATuplePassesAsATuple) {
    CHECK_EQUAL(outputAtEveryLimit("structAsTupleBesideAList", shapes + R"(Track := struct
    name: i64
    points: (at: Vec2, xs: List[f64])

sum(t: (at: (x: f64, y: f64), xs: List[f64])) := t.at.y + t.xs[last]
inside(t: (n: f64, inner: (at: (x: f64, y: f64), xs: List[f64]))) := t.n + t.inner.xs[0]
points(t: (at: (x: f64, y: f64), xs: List[f64])) := t.xs
stored(keep t: (at: (x: f64, y: f64), xs: List[f64])) := t
fresh() := (at := Vec2(3, 4), xs := [6.0])

t := (at := Vec2(1, 2), xs := [1.0, 5.0])
print(sum(t), sum(t), sum(fresh()), points(t))
t.xs.append(8)
print(sum(t), t)
ts := [(at := Vec2(1, 2), xs := [7.0])]
print(sum(ts[0]), ts)
track := Track(1, (at := Vec2(0, 1), xs := [2.0]))
print(sum(track.points), track.points.xs)
print(inside((n := 1, inner := (at := Vec2(1, 2), xs := [3.0]))))
print(stored(t))
u := (at := Vec2(1, 2), xs := [9.0])
print(sum(u))
)"),
                R"(7.0 7.0 10.0 [1.0, 5.0]
10.0 (at := Vec2(x = 1.0, y = 2.0), xs := [1.0, 5.0, 8.0])
9.0 [(at := Vec2(x = 1.0, y = 2.0), xs := [7.0])]
3.0 [2.0]
4.0
(at := (x := 1.0, y := 2.0), xs := [1.0, 5.0, 8.0])
11.0
)");
}

TEST(aStructsFieldsSayATuplesBlanks) {
    CHECK_EQUAL(outputAtEveryLimit("structAsTupleBlanks", shapes + R"(Adds := interface
    (a: ThisType) + (b: ThisType) -> ThisType

Mixed := struct
    y: bool
    x: i64

total[T: Adds](p: (x: T, y: T), more: T) := p.x + p.y + more
swapped[A, B](p: (x: A, y: B)) := (p.y, p.x)

print(total(Vec2(1, 2), 3), total(Cell(1, 2), 3), total(Cell(1, 2), 0.5), total(Pair(1, 2), 3))
print(swapped(Mixed(true, 4)))
)"),
                R"(6.0 6 3.5 6
(true, 4)
)");
}

// The version taking the struct as it is comes first, also where a whole number becomes a decimal beside it.
TEST(anOperatorTakesAStructAsATupleOnlyIfNoneTakesItAsItIs) {
    CHECK_EQUAL(outputAtEveryLimit("structAsTupleOperators", shapes + R"((a: Vec2) + (b: Vec2) := 1
(a: Vec2) + (b: (x: f64, y: f64)) := 2
(a: Vec2) - (b: (x: f64, y: f64)) := a.x - b.x
(a: Vec2) * (b: (at: (x: f64, y: f64), n: f64)) := 1
(a: Vec2) * (b: (at: Vec2, n: f64)) := 2
(p: (x: f64, y: f64)) / (v: Vec2) := p.x / v.x

v := Vec2(1, 2)
print(v + v, v + Cell(1, 2), v + (x := 4.0, y := 0.0))
print(v - v, v - Cell(1, 2), v - (x := 4.0, y := 0.0))
n := 3
print(v * (at := v, n := n), v * (at := Cell(1, 2), n := n))
print(Cell(1, 6) / Vec2(2, 1), v / v)
)"),
                R"(1 2 2
0.0 -1.0 -3.0
2 1
3.0 1.0
)");
}

TEST(aConstTupleTakesAStruct) {
    CHECK_EQUAL(
        outputAtEveryLimit("structAsTupleConst", shapes + R"(Ball := struct
    x: f64
    y: f64 = 4

const start: (x: f64, y: f64) = Vec2(3, 5)
const cell := Cell(y = 1, x = 2)
const again: (x: f64, y: f64) = cell
const left: (x: f64, y: f64) = Ball(1)
const both: (at: (x: f64, y: f64), n: f64) = (at := Cell(6, 7), n := 1)
print(start, start.y, again, left, both)
print(at(cell, 0), at(start, 0))
)"),
        R"((x := 3.0, y := 5.0) 5.0 (x := 2.0, y := 1.0) (x := 1.0, y := 4.0) (at := (x := 7.0, y := 6.0), n := 1.0)
12.0 53.0
)");
}

// Its checks run as for any struct, before it is a tuple.
TEST(aStructPassedAsATupleHasItsChecksRun) {
    const ProgramRun run = buildAndRun("structAsTupleChecks", shapes + R"(Low := struct
    x: f64
    y: f64
    check x < y

n := 5.0
print(at(Low(1, n), 0))
print(at(Low(6, n), 0))
)");
    CHECK_EQUAL(run.output, "51.0\n");
    CHECK_EQUAL(run.exitCode, 101);
}

// A part of a tuple, a field, a loop's element and a `mut` tuple each take one, as `=` to a variable does.
TEST(aPartHoldingATupleIsGivenAStruct) {
    CHECK_EQUAL(outputAtEveryLimit("structAsTupleParts", shapes + R"(Ball := struct
    at: (x: f64, y: f64)
    r: f64

put(mut t: (y: f64, x: f64), v: Vec2) := t = v

v := Vec2(1, 2)
b := Ball((0, 0), 3)
b.at = v
v.y = 8
print(b)
t := (at := (x := 0.0, y := 0.0), id := 3)
t.at = v
t.at.x += 5
print(t, v)
ts := [(x := 0.0, y := 0.0), (x := 5.0, y := 5.0)]
for one in mut ts do
    one = Vec2(one.x + 1, 2)
print(ts)
turned := (y := 0.0, x := 0.0)
put(turned, v)
print(turned)
)"),
                R"(Ball(at = (x := 1.0, y := 2.0), r = 3.0)
(at := (x := 6.0, y := 8.0), id := 3) Vec2(x = 1.0, y = 8.0)
[(x := 1.0, y := 2.0), (x := 6.0, y := 2.0)]
(y := 8.0, x := 1.0)
)");
}

// Made once, however many fields are read; a part that is a `Vec2` stays one; and the tuple has no check of its own.
TEST(aStructIsMadeOnceAndOnlyWhereATupleIsExpectedIsOne) {
    CHECK_EQUAL(outputAtEveryLimit("structAsTupleOnce", shapes + R"(Bounds := struct
    low: f64
    high: f64
    check low <= high

Ball := struct
    at: Vec2
    id: i64

made() :=
    print(42)
    return Vec2(1, 2)

difference(p: (y: f64, x: f64)) := p[0] - p[1]
used(f: Vec2 -> f64) := f(Vec2(1, 5))

print(at(made(), 0))
t: (id: i64, at: Vec2) = Ball(Vec2(1, 2), 3)
print(t)
q: ((y: f64, x: f64), i64) = (Vec2(1, 2), 3)
print(q)
ends: (high: f64, low: f64) = Bounds(0, 1)
ends.low = 7
print(ends)
print(used(difference))
)"),
                R"(42
21.0
(id := 3, at := Vec2(x = 1.0, y = 2.0))
((y := 2.0, x := 1.0), 3)
(high := 1.0, low := 7.0)
4.0
)");
}
