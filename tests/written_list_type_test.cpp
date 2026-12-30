#include "test.h"

#include "build_helpers.h"

// A list written in place takes the type it is given, element by element (docs/design/written-lists.md).
// What it doesn't take: tests/messages/check/fail_written_list_types.car.

namespace {

const std::string shapes = R"(Vec2 := struct
    x: f64
    y: f64

total(ns: List[f64]) := ns[0] + 10 * ns[last]
places(ps: List[(x: f64, y: f64)]) := ps[0].x + 10 * ps[last].y

n := 3
v := Vec2(1, 2)
t := (x := 5.0, y := 6.0)
)";

} // namespace

TEST(aWrittenListTakesItsTypeElementByElement) {
    CHECK_EQUAL(outputAtEveryLimit("writtenListTypes", shapes + R"(ns: List[f64] = [n, n + 1]
small: List[f32] = [n, 0.5]
ts: List[(x: f64, y: f64)] = [v, Vec2(3, 4)]
print(ns, small)
print(ts)
print(total([n, n]), total(ns = [n + 1, n]), places([v, v]))
ns = [n]
print(ns, n, v)
)"),
                R"([3.0, 4.0] [3.0, 0.5]
[(x := 1.0, y := 2.0), (x := 3.0, y := 4.0)]
33.0 34.0 21.0
[3.0] 3 Vec2(x = 1.0, y = 2.0)
)");
}

// Elements sharing no type of their own each fit the one given.
TEST(aWrittenListsElementsNeedNoSharedType) {
    CHECK_EQUAL(outputAtEveryLimit("writtenListMixed", shapes + R"(a: u8 = 7
ts: List[(x: f64, y: f64)] = [v, t, (x := 8, y := n)]
print(ts)
xs: List[f64] = [a, n, 300]
print(xs, places([t, v]))
rows: List[List[(x: f64, y: f64)]] = [[v, t], [], [t]]
print(rows[0][0].x, rows[0][1].x, rows[1].len(), rows[2][0].y)
)"),
                R"([(x := 1.0, y := 2.0), (x := 5.0, y := 6.0), (x := 8.0, y := 3.0)]
[7.0, 3.0, 300.0] 25.0
1.0 5.0 0 6.0
)");
}

TEST(aWrittenListTakesItsTypeInsideAnother) {
    CHECK_EQUAL(outputAtEveryLimit("writtenListInside", shapes + R"(Path := struct
    n: i64
    xs: List[f64] = [n, n]

g: List[List[f64]] = [[n], [n, 1]]
g.append([n + 1])
g[0] = [n, n]
print(g)
q: (List[f64], i64) = ([n], n)
r: (xs: List[f64], n: f64) = (xs := [n], n := 1)
print(q, r)
print(Path(n), Path(1, [n]))
g[1][0 ..] = [n + 2, n]
print(g[1])
)"),
                R"([[3.0, 3.0], [3.0, 1.0], [4.0]]
([3.0], 3) (xs := [3.0], n := 1.0)
Path(n = 3, xs = [3.0, 3.0]) Path(n = 1, xs = [3.0])
[5.0, 3.0]
)");
}

// The blind reader's cases: a default, a method, a function as a value, a field given anew, several at once.
TEST(aWrittenListTakesItsTypeWhereverItIsGiven) {
    CHECK_EQUAL(outputAtEveryLimit("writtenListPlaces", shapes + R"(Run := struct
    marks: List[f64]
    ends(self, ns: List[f64]) := self.marks[0] * (ns[0] + ns[last])

Pair[T] := struct
    first: T
    second: T

ends(k: i64, ns: List[f64] = [k, k + 1]) := ns[0] + ns[last]
on(f: List[f64] -> f64, k: i64) := f([k, k])
r := Run([2])
print(r.ends([n, n]), ends(3), on(total, 3))
r.marks = [n, n]
xs := [0.5]
ys := [1.5]
xs, ys = [n, n], [n]
print(r, xs, ys)
p: Pair[List[f64]] = Pair([n, n], [n])
ps: List[Pair[f64]] = [Pair(n, n), Pair(0.5, n)]
print(p.first, p.second, ps[0].first, ps[1].second)
whole := (n, n)
pairs: List[(f64, f64)] = [whole, (0.5, n)]
picked: List[f64] = ([if n > 2 then n else 0, (n)])
masses: List[(at: (x: f64, y: f64), kg: f64)] = [(at := v, kg := n)]
print(pairs, picked, masses[0].at.y, masses[0].kg)
)"),
                R"(12.0 7.0 33.0
Run(marks = [3.0, 3.0]) [3.0, 3.0] [3.0]
[3.0, 3.0] [3.0] 3.0 3.0
[(3.0, 3.0), (0.5, 3.0)] [3.0, 3.0] 2.0 3.0
)");
}

TEST(aWrittenListTakesAReturnsAndAChoicesType) {
    CHECK_EQUAL(outputAtEveryLimit("writtenListReturned", shapes + R"(both(k: i64) -> List[f64] := [k, k]
early(k: i64) -> List[f64] :=
    if k > 1 then
        return [k]
    return [0.5]

path(p: Vec2) -> List[(x: f64, y: f64)] := [p, p]

print(both(2), early(2), early(1), path(v)[1].y)
c := n > 1
xs: List[f64] = if c then [n] else [0.5]
ys: List[f64] = if c then [0.5] else [n]
print(xs, ys)
)"),
                R"([2.0, 2.0] [2.0] [0.5] 2.0
[3.0] [0.5]
)");
}

// Rows written beside each other share a type as numbers do.
TEST(aWrittenRowTakesTheOthersType) {
    CHECK_EQUAL(outputAtEveryLimit("writtenListRows", shapes + R"(print([[n], [0.5]], [[n, 0], [0.5]])
a := [0.5]
g := [[n], a]
print(g)
rows := [[0.5]]
rows.append([n])
print(rows)
waits := []
waits.append([0.5])
waits.append([n])
print(waits)
)"),
                R"([[3.0], [0.5]] [[3.0, 0.0], [0.5]]
[[3.0], [0.5]]
[[0.5], [3.0]]
[[0.5], [3.0]]
)");
}

TEST(aWrittenListTakesABlanksType) {
    CHECK_EQUAL(outputAtEveryLimit("writtenListBlank", shapes + R"(Stack[T] := struct
    items: List[T] = []

Pair[T] := struct
    x: T
    y: T

late(k: i64) :=
    if k > 0 then return Stack([1])
    return Stack()

s: Stack[f64] = Stack([n])
print(s, late(1), late(0))
ends[T](xs: List[T], y: T) := (xs[0], y)
firstOf[T](ps: List[(x: T, y: T)]) := ps[0].x
print(ends([n], 0.5), ends([n], n), firstOf([v, v]), firstOf([v, t]), firstOf([Pair(1, 2)]))
)"),
                R"(Stack(items = [3.0]) Stack(items = [1]) Stack(items = [])
(3.0, 0.5) (3, 3) 1.0 1.0 1
)");
}

// Each element is worked out once, in order, and a variable read where the list is written.
TEST(aWrittenListsElementsAreWorkedOutOnce) {
    CHECK_EQUAL(outputAtEveryLimit("writtenListOnce", shapes + R"(next(mut c: i64) :=
    c += 1
    return c

pick(ns: List[f64], k: i64) := ns[0] + 10 * ns[1] + 100 * k
c := 0
ns: List[f64] = [next(c), next(c)]
print(ns, c)
print(pick([next(c), next(c)], next(c)), c)
a := [0.5]
g: List[List[f64]] = [a, [n]]
print(g)
xs: List[f64] = [c, next(c), c]
print(xs)
print(pick([c, c], next(c)))
b := [[0.5], [3]]
print(b == [[0.5].copy(), [n]] == b, [b[0].copy(), [n]] == b, [b[0].copy()] == [[0.5]] == [b[0].copy()])
)"),
                R"([1.0, 2.0] 2
543.0 5
[[0.5], [3.0]]
[5.0, 6.0, 6.0]
766.0
true true true
)");
}

// Alone it has the type of its elements, as before.
TEST(aWrittenListAloneKeepsItsElementsType) {
    CHECK_EQUAL(outputAtEveryLimit("writtenListAlone", shapes + R"(xs := [n, 0]
print(xs, [n, 4][1], [n, n].len(), [n] == [3.0])
for x in [n, 0] do print(x)
a := [1, n]
b := [a, [n]]
b[0].append(n)
print(b)
)"),
                R"([3, 0] 4 2 true
3
0
[[1, 3, 3], [3]]
)");
}
