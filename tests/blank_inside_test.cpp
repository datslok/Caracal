#include "test.h"

#include "build_helpers.h"

// A `T` inside a parameter's or a field's type, `p: Pair[T]` and `t: (T, T)`, and a parameter that is just `p: Pair`
// (docs/design/structs.md); `blankInside` in every name.

namespace {

const std::string structs = R"(Adds := interface
    (a: ThisType) + (b: ThisType) -> ThisType

Pair[T] := struct
    first: T
    second: T

Entry[K, V] := struct
    key: K
    value: V

Sum[T: Adds] := struct
    left: T
    right: T

)";

} // namespace

TEST(blankInsideATypeIsFoundByMatching) {
    const ProgramRun run =
        buildAndRun("blankInsideMatching", structs + R"(total[T: Adds](p: Pair[T]) := p.first + p.second
ends[T](t: (T, T)) := Pair(t[1], t[0])
deep[K, V](e: (Entry[K, Pair[V]], i64)) -> (V, K) := (e[0].value.second, e[0].key)
half[T](e: Entry[T, f64]) -> Entry[f64, T] := Entry(e.value / 2, e.key)
n := 3
single: f32 = 0.5
print(total(Pair(1, 2)), total(Pair(n, 2.5)), total(Pair(single, 0.25)) / 3)
print(ends((1, 2)), ends((true, false)), ends((n, 0.5)))
print(deep((Entry(true, Pair(1, 2)), 5)), half(Entry(n, 3)))
)");
    CHECK_EQUAL(run.output, R"(3 5.5 0.25
Pair(first = 2, second = 1) Pair(first = false, second = true) Pair(first = 0.5, second = 3.0)
(2, true) Entry(key = 1.5, value = 3)
)");
    CHECK_EQUAL(run.exitCode, 0);
}

// As between two `T`s: a whole number becomes a decimal, in a tuple and in a pair written in place, but a variable's
// pair stays what it is, so the others take its type.
TEST(blankInsideATypeSharesTWithTheOthers) {
    const ProgramRun run = buildAndRun("blankInsideShared", structs + R"(join[T](p: Pair[T], x: T) := (p.first, x)
both[T](t: (T, T), x: T) := (t[0], t[1], x)
n := 3
halves := Pair(0.5, 1.5)
wholes := Pair(1, 2)
single := Pair[f32](1, 2)
mixed := (1, 2.5)
named := (x := 1, y := 2)
print(join(Pair(1, 2), 2.5), join(halves, n), join(wholes, 7), join(x = 1, p = single)[1] / 3)
print(both((1, 2), 2.5), both(mixed, 4), both((n, n), 0.5), both(named, 3))
)");
    CHECK_EQUAL(run.output, R"((1.0, 2.5) (0.5, 3.0) (1, 7) 0.33333334
(1.0, 2.0, 2.5) (1.0, 2.5, 4.0) (3.0, 3.0, 0.5) (1, 2, 3)
)");
}

// `p: Pair` takes a pair of anything, each such parameter its own kind; one whose struct has a condition can do what
// that asks for.
TEST(blankInsideAPlainStructNameIsAnything) {
    const ProgramRun run = buildAndRun("blankInsidePlain", structs + R"(swapped(p: Pair) := Pair(p.second, p.first)
firsts(p: Pair, q: Pair) := (p.first, q.first)
valueOf(e: Entry) := e.value
added(s: Sum) := s.left + s.right
named[T](p: Pair, x: T) -> (T, T) := (x, x)
twice(p: Pair) := swapped(swapped(p))
print(swapped(Pair(1, 2)), swapped(Pair(true, false)), twice(Pair(1, 2.5)))
print(firsts(Pair(1, 2), Pair(0.5, 1)), valueOf(Entry(1, true)), added(Sum(1, 2)), added(Sum(0.5, 2)))
print(named(Pair(true, true), 4), swapped(swapped(Pair(Pair(1, 2), Pair(3, 4)))).first)
)");
    CHECK_EQUAL(run.output,
                R"(Pair(first = 2, second = 1) Pair(first = false, second = true) Pair(first = 1.0, second = 2.5)
(1, 0.5) true 3 2.5
(4, 4) Pair(first = 1, second = 2)
)");
}

// With `mut`, defaults, methods, calls of itself, functions given back and generic functions calling each other.
TEST(blankInsideATypeWorksWithTheRest) {
    const ProgramRun run = buildAndRun("blankInsideRest", structs + R"(flip(mut p: Pair) :=
    old := p.first
    p.first = p.second
    p.second = old
fill[T](mut t: (T, T), x: T) := t = (x, x)
set[T](mut p: Pair[T], x: T) := p.first = x
scaled[T: Adds](p: Pair[T], times: i64 = 2) -> T :=
    if times <= 1 then return p.first
    return p.first + scaled(p, times - 1)
getter[T](p: Pair[T]) := () => p.second
outer[T](p: Pair[T]) := (inner(p), inner(Pair(p, p)).first, getter(p)())
inner[T](q: Pair[T]) := q.second
apply(f: Pair[i64] -> i64, p: Pair[i64]) := f(p)
HasJoin := interface
    join(self, p: Pair[i64]) -> i64
Glue := struct
    implements HasJoin
    strength: i64
    join[T](self, p: Pair[T]) := p.second
    any(self, p: Pair) := p.first
useJoin(j: HasJoin) := j.join(Pair(4, 5))
p := Pair(1, 2)
flip(p)
set(p, 9)
t := (1, 2)
fill(t, 8)
print(p, t, scaled(Pair(5, 0)), scaled(Pair(1.5, 0), 3))
print(outer(Pair(1, 2)), getter(Pair(true, false))(), apply(inner, p))
print(useJoin(Glue(1)), Glue(1).any(Pair(0.5, 1)))
)");
    CHECK_EQUAL(run.output, R"(Pair(first = 9, second = 1) (8, 8) 10 4.5
(2, 1, 2) false 1
5 0.5
)");
}

// A struct's field may hold a `T` inside its type; written in place, such a struct too takes the kind it meets.
TEST(blankInsideAFieldsType) {
    const ProgramRun run = buildAndRun("blankInsideField", R"(Triangle[T] := struct
    sides: (T, T, T)
    count: i64 = 3

Nested[T] := struct
    inner: Pair[T]
    more: Entry[T, i64]

Entry[K, V] := struct
    key: K
    value: V

Pair[T] := struct
    first: T
    second: T

t := Triangle((1, 2, 2.5))
wholes := Pair(1, 2)
print(t, t.sides[0] / 2, Triangle((1, 2, 3)) == Triangle((1.0, 2.0, 3.0)))
print(Nested(wholes, Entry(3, 4)), Nested(Pair(1, 2), Entry(0.5, 4)).inner)
single: Triangle[f32] = Triangle((1, 2, 3))
nested: Nested[f64] = Nested(Pair(1, 2), Entry(3, 4))
print(single.sides[0] / 3, nested, keyOf(nested))
later(n: i64) :=
    if n > 0 then return Nested(Pair(1, 2), Entry(3, 4))
    return Nested(Pair(0.5, 2), Entry(3, 4))
print(later(1).inner, largest(Triangle((7, 8, 9))))

keyOf[T](n: Nested[T]) -> T := n.more.key
largest(t: Triangle) := t.sides[2]
)");
    CHECK_EQUAL(run.output, R"(Triangle(sides = (1.0, 2.0, 2.5), count = 3) 0.5 true
Nested(inner = Pair(first = 1, second = 2), more = Entry(key = 3, value = 4)) Pair(first = 1.0, second = 2.0)
0.33333334 Nested(inner = Pair(first = 1.0, second = 2.0), more = Entry(key = 3.0, value = 4)) 3.0
Pair(first = 1.0, second = 2.0) 9
)");
}
