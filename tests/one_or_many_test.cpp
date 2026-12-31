#include "test.h"

#include "build_helpers.h"

// `f64*`: none, one or a list, for a function's input, what it gives back, and what a function given gives
// (docs/design/one-or-many.md).

TEST(oneOrManyTakesNoneOneAndAList) {
    const ProgramRun run = buildAndRun("oneOrManyTakes", R"(total(xs: f64*) :=
    result := 0.0
    for x in xs do result += x
    return result
a := 2.0
n := 3
xs := [a, 4.0]
print(total([]), total(a), total(1), total(n), total(a * 2), total([a, 4]), total(xs), total(xs[1]), total(xs[0 .. 0]))
print(xs, a)
)");
    CHECK_EQUAL(run.output, R"(0.0 2.0 1.0 3.0 4.0 6.0 6.0 4.0 2.0
[2.0, 4.0] 2.0
)");
}

// Inside, one thing is a list as any other: its length, its places, a slice of it, handed on.
TEST(oneOrManyIsAListInside) {
    const ProgramRun run = buildAndRun("oneOrManyInside", R"(count(xs: i64*) := xs.len()
ends(xs: i64*) := (xs[0], xs[last], count(xs), count(xs[1 ..]))
print(ends(7), ends([7, 8, 9]))
for i in 1 .. 3 do print(count(i), count([i, i]))
)");
    CHECK_EQUAL(run.output, R"((7, 7, 1, 0) (7, 9, 3, 2)
1 2
1 2
1 2
)");
}

// A tuple and a struct are one thing with parts, also by name, beside other inputs and as a default.
TEST(oneOrManyOfTuplesAndStructs) {
    const ProgramRun run = buildAndRun("oneOrManyParts", R"(Ball := struct
    height: f64
    heaviest(self, others: Ball*) := others.len()
farthest(points: (x: f64, y: f64)*, start: f64 = 0.0) :=
    result := start
    for p in points do
        if p.x > result then result = p.x
    return result
highest(balls: Ball*) :=
    result := 0.0
    for b in balls do result += b.height
    return result
halves(xs: f64* = 0.5) := xs.len()
ball := Ball(2)
print(farthest((1, 2)), farthest([(1, 2), (3.5, 4)]), farthest(start = 9.0, points = (1, 2)))
print(highest(ball), highest(Ball(3)), highest([ball, Ball(1)]), ball.heaviest(ball), ball.heaviest([]))
print(halves(), halves([1, 2]), halves(xs = 3))
)");
    CHECK_EQUAL(run.output, R"(1.0 3.5 9.0
2.0 3.0 3.0 1 0
1 2 1
)");
}

// A `T` is what one of them is, whether one or a list is given.
TEST(oneOrManyOfAnyType) {
    const ProgramRun run = buildAndRun("oneOrManyAnyType", R"(count[T](xs: T*) := xs.len()
firstOr[T](xs: T*, other: T) -> T := if xs.len() > 0 then xs[0] else other
print(count(3), count(2.5), count((1, 2)), count([1, 2]), count([[1, 2], [3]]), count(true))
print(firstOr(4, 5), firstOr([], 5), firstOr([2.5, 1], 5))
)");
    CHECK_EQUAL(run.output, R"(1 1 1 2 2 1
4 5 2.5
)");
}

// The user's `roots`: each `return` gives none, one or a list, and the caller always has a list.
TEST(oneOrManyGivenBack) {
    const ProgramRun run = buildAndRun("oneOrManyGivenBack", R"(roots(a) -> f64* :=
    if a < 0 then return []
    if a == 0 then return 0.0
    return [-sqrt(a), sqrt(a)]
print(roots(-1.0), roots(0.0), roots(4.0), roots(4).len())
found := roots(0.0)
found.append(1)
print(found)
one(n: i64) -> f64* := n
choice(n: i64) -> i64* := if n > 0 then n else -n
print(one(3), choice(-4))
)");
    CHECK_EQUAL(run.output, R"([] [0.0] [-2.0, 2.0] 2
[0.0, 1.0]
[3.0] [4]
)");
}

// One thing holding a list of its own is handed over whole, from a variable, a loop or a new one, and freed once.
TEST(oneOrManyGivenBackHoldingLists) {
    const ProgramRun run = buildAndRun("oneOrManyGivenBackHolding", R"(Shape := struct
    points: List[f64]
shapes(n: i64) -> Shape* :=
    if n == 0 then return []
    one := Shape([1, 2])
    for i in 1 .. 3 do
        if i == n then return one
    if n == 4 then return Shape([4, 4, 4])
    return [one, Shape([5])]
size(xs: List[Shape]) :=
    total := 0
    for x in xs do total += x.points.len()
    return total
print(size(shapes(0)), size(shapes(2)), size(shapes(4)), size(shapes(9)))
)");
    CHECK_EQUAL(run.output, R"(0 2 3 3
)");
}

// `keep` takes one thing over; one made in the call is handed over whole.
TEST(oneOrManyKept) {
    const ProgramRun run = buildAndRun("oneOrManyKept", R"(Shape := struct
    points: List[f64]
Drawing := struct
    shapes: List[Shape]
drawing(keep shapes: Shape*) := Drawing(shapes)
count(shapes: Shape*) := shapes.len()
s := Shape([1, 2])
d := drawing(s)
e := drawing(Shape([1]))
f := drawing([Shape([1]), Shape([2])])
print(d.shapes.len(), e.shapes.len(), f.shapes.len(), count(Shape([3])), count(d.shapes))
)");
    CHECK_EQUAL(run.output, R"(1 1 2 1 1
)");
}

// What a function given gives: one or a list, whatever its first line says; the one taking it always sees a list.
TEST(oneOrManyFromAFunctionGiven) {
    const ProgramRun run = buildAndRun("oneOrManyFunctionGiven", R"(count(f: f64 -> f64*, x: f64) := f(x).len()
sums(f: i64 -> f64*) :=
    total := 0.0
    for i in 0 .. 2 do
        for y in f(i) do total += y
    return total
one(x: f64) := x
two(x: f64) := [x, x]
none(x: f64) -> List[f64] := []
some(x) -> f64* :=
    if x > 1 then return x
    return [x, x, x]
passedOn(g: f64 -> f64*) := count(g, 1.0)
typed(g: f64 -> f64) := count(g, 1.0)
listed(g: f64 -> List[f64]) := count(g, 1.0)
print(count(one, 1), count(two, 1), count(none, 1), count(some, 1), count(some, 2))
print(count(x => x, 1), count(x => [x, 1, 2, 3], 1), count(sqrt, 4))
print(sums(i => i), sums(i => [i, 0.5]), sums(i => i / 2))
print(passedOn(one), passedOn(two), typed(one), listed(two), passedOn(x => x))
)");
    CHECK_EQUAL(run.output, R"(1 2 0 3 1
1 4 1
3.0 4.5 1.5
1 2 1 2 1
)");
}

// The `T` a function given gives is what one of them is.
TEST(oneOrManyFromAFunctionGivenOfAnyType) {
    const ProgramRun run = buildAndRun("oneOrManyFunctionAnyType", R"(gathered[T, U](xs: List[T], f: T -> U*) :=
    all: List[U] = []
    for x in xs do
        for y in f(x) do all.append(y)
    return all
twice(n: i64) := [n, n]
print(gathered([1, 2], n => n * 2), gathered([1, 2], twice), gathered([1, 2], n => n / 2))
)");
    CHECK_EQUAL(run.output, R"([2, 4] [1, 1, 2, 2] [0.5, 1.0]
)");
}

// A function taking `f64*` fits where one number, or a list, is given.
TEST(oneOrManyTakerGivenAsAFunction) {
    const ProgramRun run = buildAndRun("oneOrManyTakerGiven", R"(total(xs: f64*) :=
    result := 0.0
    for x in xs do result += x
    return result
onOne(f: f64 -> f64) := f(2)
onList(f: List[f64] -> f64) := f([2, 3])
untyped(f) := f(4.0) + f([4.0, 1.0])
print(onOne(total), onList(total), untyped(total))
)");
    CHECK_EQUAL(run.output, R"(2.0 5.0 9.0
)");
}

// Beside the older rules: a choice, a list filled later, a function calling itself, one of an interface, a `const`.
TEST(oneOrManyBesideTheOlderRules) {
    const ProgramRun run = buildAndRun("oneOrManyOlderRules", R"(HasArea := interface
    area(self) -> f64
Square := struct
    side: f64
    area(self) := self.side^2
biggest[T: HasArea](xs: T*) :=
    best := 0.0
    for x in xs do
        if x.area() > best then best = x.area()
    return best
total(xs: f64*) :=
    result := 0.0
    for x in xs do result += x
    return result
down(n: i64) -> i64* :=
    if n == 0 then return 0
    xs := down(n - 1)
    xs.append(n)
    return xs
const g := 9.5
a := 2
print(biggest(Square(2)), biggest([Square(2), Square(3)]), total(g), total(if a > 1 then a else 0.5), down(3))
xs := []
print(total(xs))
xs.append(2.5)
print(total(xs), total(total(total([1, 2]))))
)");
    CHECK_EQUAL(run.output, R"(4.0 9.0 9.5 2.0 [0, 1, 2, 3]
0.0
2.5 3.0
)");
}

// Forms a reader of the rule alone thought of: a method, a call's answer handed straight on, rows, tuples, defaults.
TEST(oneOrManyInTheFormsOfABlindReader) {
    const ProgramRun run = buildAndRun("oneOrManyReader", R"(Ball := struct
    height: f64
    heights(self) -> f64* :=
        if self.height < 0 then return []
        return self.height
one(x: f64) -> f64* := x
show(xs: f64*) := print(xs)
down(n: i64) -> i64* :=
    if n == 0 then return 7
    return down(n - 1)
point(a: f64) -> (f64, f64)* :=
    if a < 0 then return []
    return (a, 2 * a)
rowCount(rows: List[f64]*) := rows.len()
both(xs: i64*, ys: i64*) := print(xs, ys)
none(xs: f64* = []) := xs.len()
earlier(a: f64, xs: f64* = a) := print(a, xs)
print(Ball(3).heights(), Ball(-1).heights(), down(3), point(1), point(-1))
show(one(2))
print(rowCount([]), rowCount([[]]), none(), none(4))
both(1, 2)
both([1, 2], 3)
both(1, [])
earlier(2)
earlier(2, [])
ns := [1, 2]
show(ns)
for x in one(5) do print(x)
)");
    CHECK_EQUAL(run.output, R"([3.0] [] [7] [(1.0, 2.0)] []
[2.0]
0 1 0 1
[1] [2]
[1, 2] [3]
[1] []
2.0 [2.0]
2.0 []
[1.0, 2.0]
5.0
)");
}
