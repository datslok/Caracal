#include "test.h"

#include "build_helpers.h"

// `Pair[T] := struct` (docs/design/structs.md): one definition, a type for each thing it holds; `structBlank` in every
// name.

namespace {

const std::string pair = R"(Pair[T] := struct
    first: T
    second: T

)";

} // namespace

// `T` comes from the fields, as from a call's arguments: a whole number meeting a decimal becomes it.
TEST(structBlankIsFoundFromTheFields) {
    const ProgramRun run = buildAndRun("structBlankFound", pair + R"(n := 3
single: f32 = 0.1
print(Pair(1, 2), Pair(1, 2.5), Pair(second = n, first = 0.5))
print(Pair(single, 0.1), Pair(true, false), Pair((1, true), (2, false)))
print(Pair(Pair(1, 2), Pair(3, 4)))
p := Pair(1, 2)
p.first = 7
q := p
q.second += 10
print(p.first, p.second, q.second, p.first / 2)
)");
    CHECK_EQUAL(run.output,
                R"(Pair(first = 1, second = 2) Pair(first = 1.0, second = 2.5) Pair(first = 0.5, second = 3.0)
Pair(first = 0.1, second = 0.1) Pair(first = true, second = false) Pair(first = (1, true), second = (2, false))
Pair(first = Pair(first = 1, second = 2), second = Pair(first = 3, second = 4))
7 2 12 3.5
)");
    CHECK_EQUAL(run.exitCode, 0);
}

// 1 / 3 tells an f32 from an f64.
TEST(structBlankIsWrittenInSquareBrackets) {
    const ProgramRun run = buildAndRun("structBlankWritten", pair + R"(a := Pair[f32](1, 0.5)
b: Pair[f64] = Pair(1.0, 2.0)
c: Pair[Pair[u8]] = Pair(Pair[u8](1, 2), Pair[u8](3, 4))
d := Pair[(f64, i64)]((1, 2), (3, 4))
print(a.first / 3, b.first / 3, c.second.first, d)
print(half(Pair(3.0, 4.0)), both(1, 2).second / 3, inside(d))

half(p: Pair[f64]) := p.first / 2
both(x: f32, y: f32) -> Pair[f32] := Pair(x, y)
inside(p: Pair[(f64, i64)]) -> (Pair[i64], bool) := (Pair(p.first[1], p.second[1]), true)
)");
    CHECK_EQUAL(run.output, R"(0.33333334 0.3333333333333333 3 Pair(first = (1.0, 2), second = (3.0, 4))
1.5 0.6666667 (Pair(first = 2, second = 4), true)
)");
}

TEST(structBlanksCompareFieldByField) {
    const ProgramRun run =
        buildAndRun("structBlankEqual", pair + R"(print(Pair(1, 2) == Pair(1, 2), Pair(1, 2) != Pair(1, 3))
print(Pair(1, 2.0) == Pair[f64](1, 2), Pair(nan, 1.0) == Pair(nan, 1.0))
print(Pair(Pair(1, 2), Pair(3, 4)) == Pair(Pair(1, 2), Pair(3, 5)))
)");
    CHECK_EQUAL(run.output, "true true\ntrue false\nfalse\n");
}

// Two blanks, fields with none, and defaults, one of which names `T`.
TEST(structBlanksStandBesideOtherFields) {
    const ProgramRun run =
        buildAndRun("structBlankSeveral", R"(world := World(Entry(1, 2.5), Entry[u8, bool](7, true, 3))
print(world)
print(Entry(key = true, value = Entry(1, 2)), Entry(0.5, 2).next)
print(Counted(5).doubled, Counted(2.5).size, Counted[f32](1).size)

World := struct
    start: Entry[i64, f64]
    other: Entry[u8, bool]

Entry[K, V] := struct
    key: K
    value: V
    count: i64 = 1
    next: i64 = count + 1

Counted[T] := struct
    value: T
    size: i64 = sizeOf(Box[T](value))
    doubled: i64 = 2 * size

Box[T] := struct
    inside: T

sizeOf(b) := 21
)");
    CHECK_EQUAL(
        run.output,
        R"(World(start = Entry(key = 1, value = 2.5, count = 1, next = 2), other = Entry(key = 7, value = true, count = 3, next = 4))
Entry(key = true, value = Entry(key = 1, value = 2, count = 1, next = 2), count = 1, next = 2) 2
42 21 21
)");
}

// In functions: untyped, with a blank of their own, and one that makes a bigger pair of what it gets.
TEST(structBlanksGoThroughFunctions) {
    const ProgramRun run = buildAndRun("structBlankFunctions", pair + R"(swapped(p) := Pair(p.second, p.first)
twice[T](x: T) -> Pair[T] := Pair(x, x)
nested[T](x: T) := twice(twice(x))
kept[T](x: T) :=
    box: Pair[T] = Pair[T](x, x)
    return (box, () => box.first)
print(swapped(Pair(1, 2)), swapped(Pair(true, false)))
print(twice(1.5), nested(2), nested(true).first.second)
box, f := kept(4)
print(box.second, f())
)");
    CHECK_EQUAL(run.output, R"(Pair(first = 2, second = 1) Pair(first = false, second = true)
Pair(first = 1.5, second = 1.5) Pair(first = Pair(first = 2, second = 2), second = Pair(first = 2, second = 2)) true
4 4
)");
}

// What may go in the blank: a condition, met by numbers and by a struct whose `+` says no type, and is written after
// the first function that needs it.
TEST(structBlankTakesWhatItsConditionAsks) {
    const ProgramRun run = buildAndRun("structBlankCondition", R"(early() := Sum(Vec2(5, 6), Vec2(7, 8)).right.x

Adds := interface
    (a: ThisType) + (b: ThisType) -> ThisType

Vec2 := struct
    x: f64
    y: f64

(a: Vec2) + (b: Vec2) := Vec2(a.x + b.x, a.y + b.y)

Sum[T: Adds] := struct
    left: T
    right: T

s := Sum(Vec2(1, 2), Vec2(3, 4))
t: Sum[f64] = Sum[f64](1, 2)
print(s.left + s.right, t.left + t.right, added(Sum(1, 2)), wrapped(2.5).left, early())

added(s: Sum[i64]) := s.left + s.right
wrapped[T: Adds](x: T) -> Sum[T] := Sum(x, x + x)
)");
    CHECK_EQUAL(run.output, "Vec2(x = 4.0, y = 6.0) 3.0 3 2.5 7.0\n");
}

// An operator for one kind of pair, and an interface fitted by its fields.
TEST(structBlankTypesHaveOperatorsAndFitInterfaces) {
    const ProgramRun run = buildAndRun("structBlankOperators", pair + R"(HasFirst := interface
    first: f64

(a: Pair[f64]) + (b: Pair[f64]) := Pair(a.first + b.first, a.second + b.second)
(a: Pair[i64]) + (b: Pair[i64]) := Pair(a.first - b.first, a.second - b.second)
firstOf(h: HasFirst) := h.first
print(Pair(1.0, 2.0) + Pair(0.5, 0.5), Pair(1, 2) + Pair(1, 1), firstOf(Pair(0.5, 2)))
)");
    CHECK_EQUAL(run.output, "Pair(first = 1.5, second = 2.5) Pair(first = 0, second = 1) 0.5\n");
}

// Written in place, a pair takes the kind it meets, as if that were written: in a variable, a call, a field, a tuple,
// another pair, beside `==` and in an operator of its own.
TEST(structBlankWrittenInPlaceTakesTheKindItMeets) {
    const ProgramRun run = buildAndRun("structBlankInPlace", pair + R"(n := 3
p: Pair[f64] = Pair(1, n)
print(p, p == Pair(1, 3), Pair(1, 2) == p, Pair(1, 2) != Pair(1.0, 2.5))
p = Pair(second = n, first = 2)
single: Pair[f32] = Pair(1, 0.1)
huge: Pair[u64] = Pair(1, 18446744073709551615)
print(p, single.first / 3, huge.second, half(Pair(5, n)))
nested: Pair[Pair[f64]] = Pair(Pair(1, 2), Pair(n, n))
tuple: (Pair[f64], i64) = (Pair(1, 2), 3)
inTuple: Pair[(f64, f64)] = Pair((1, 2), (n, n))
wholes := (4, 5)
fromTuple: Pair[(f64, f64)] = Pair(wholes, wholes)
print(nested.second, tuple[0].first, inTuple.second, fromTuple.first, Holder(Pair(7, 8)))
print(Pair(1, 2) + p, p + Pair(1, 2), both(p, Pair(1, 2)), Pair(p, Pair(1, 2)).second)

Holder := struct
    inside: Pair[f64]

(a: Pair[f64]) + (b: Pair[f64]) := Pair(a.first + b.first, a.second + b.second)
half(p: Pair[f64]) := p.first / 2
both[T](a: T, b: T) := b
)");
    CHECK_EQUAL(run.output, R"(Pair(first = 1.0, second = 3.0) true false true
Pair(first = 2.0, second = 3.0) 0.33333334 18446744073709551615 2.5
Pair(first = 3.0, second = 3.0) 1.0 (3.0, 3.0) (4.0, 5.0) Holder(inside = Pair(first = 7.0, second = 8.0))
Pair(first = 3.0, second = 5.0) Pair(first = 3.0, second = 5.0) Pair(first = 1.0, second = 2.0) Pair(first = 1.0, second = 2.0)
)");
}

// The same in what a function returns, whichever `return` comes first, and around an `if` and `else`.
TEST(structBlankWrittenInPlaceIsReturnedAsTheKindItMeets) {
    const ProgramRun run = buildAndRun("structBlankReturned", pair + R"(told(n: i64) -> Pair[f64] := Pair(n, 2)
later(n: i64) :=
    if n > 0 then return Pair(1, 2)
    if n == 0 then return Pair(1, 2.5)
    return Pair(3, 4)
typed(n: i64, x: f32) :=
    if n > 0 then return Pair(1, 2)
    return Pair(x, x)
mixed(n: i64) :=
    if n > 0 then return Pair(n, 2.5)
    return Pair(1, 2)
print(told(1), later(1), later(0), later(-1))
print(typed(1, 0.5).first / 3, mixed(4), mixed(0))
yes := true
p := if yes then Pair(1, 2) else Pair(0.5, 1)
print(p, if yes then Pair(1, 2.5) else Pair(0.5, 1))
)");
    CHECK_EQUAL(
        run.output,
        R"(Pair(first = 1.0, second = 2.0) Pair(first = 1.0, second = 2.0) Pair(first = 1.0, second = 2.5) Pair(first = 3.0, second = 4.0)
0.33333334 Pair(first = 4.0, second = 2.5) Pair(first = 1.0, second = 2.0)
Pair(first = 1.0, second = 2.0) Pair(first = 1.0, second = 2.5)
)");
}

// With a default left out, which then sees the fields as that kind's; built once, even where nothing takes it.
TEST(structBlankWrittenInPlaceLeavesDefaultsOut) {
    const ProgramRun run = buildAndRun("structBlankInPlaceDefaults", R"(Counted[T] := struct
    value: T
    size: f64 = 2
    count: i64 = whichKind(value)

whichKind(x) := floor(thirdOf(x) * 1000000000)
thirdOf(x) := (x / 3) -> f64
later(n: i64) :=
    if n > 0 then return Counted(1)
    return Counted(2.5, count = n)
c: Counted[f32] = Counted(1)
d: Counted[f64] = Counted(1, count = 7)
print(c, d, Counted(1) == c)
print(later(1), later(0))

Loud[T] := struct
    value: T
    told: i64 = tell(value)

tell(x) :=
    print(x)
    return 1

Loud(5)
loud: Loud[f64] = Loud(6)
)");
    CHECK_EQUAL(run.output,
                R"(Counted(value = 1.0, size = 2.0, count = 333333343) Counted(value = 1.0, size = 2.0, count = 7) true
Counted(value = 1.0, size = 2.0, count = 333333333) Counted(value = 2.5, size = 2.0, count = 0)
5
6.0
)");
}
