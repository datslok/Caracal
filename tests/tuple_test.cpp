#include "test.h"

#include "build_helpers.h"

// Tuples as values (docs/design/tuples.md): made, kept, printed, and read by a part's name or written number.

TEST(aTuplePrintsItsPartsInBrackets) {
    const ProgramRun run = buildAndRun("tuplePrints", R"(print((1, 2.5))
pair := (-3, 4)
print(pair)
print((1, (2.5, 3)))
)");
    CHECK_EQUAL(run.output, "(1, 2.5)\n(-3, 4)\n(1, (2.5, 3))\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// Names are written and printed with `:=`, so what is printed can be pasted back.
TEST(aNamedTuplePrintsItsNames) {
    const ProgramRun run = buildAndRun("tupleNames", R"(r := (low := 2.0, high := 9.5)
print(r)
print((x := 1, y := (a := 2, b := 3)))
)");
    CHECK_EQUAL(run.output, "(low := 2.0, high := 9.5)\n(x := 1, y := (a := 2, b := 3))\n");
}

TEST(aTuplesPartIsReadByItsNameOrItsWrittenNumber) {
    const ProgramRun run = buildAndRun("tupleParts", R"(r := (low := 2.0, high := 9.5)
print(r.high - r.low)
print(r[0])
pair := (7, (8, 9.5))
print(pair[1][1])
print(pair[0] + pair[1][0])
const second := 1
print(pair[second][0])
)");
    CHECK_EQUAL(run.output, "7.5\n2.0\n9.5\n15\n8\n");
}

// Every part keeps its own type: an f32's digits, a u8's range, true or false from a comparison.
TEST(aTuplesPartsKeepTheirTypes) {
    const ProgramRun run = buildAndRun("tupleTypes", R"(small: u8 = 255
third: f32 = 1 / 3
t := (small, third, 1 < 2, 0 .. 3)
print(t[0])
print(t[1])
if t[2] then
    print(1)
for i in t[3] do
    print(i)
)");
    CHECK_EQUAL(run.output, "255\n0.33333334\n1\n0\n1\n2\n3\n");
}

// A variable holding a tuple takes another of the same shape; each part's value is its own.
TEST(aTupleVariableChangesWhole) {
    const ProgramRun run = buildAndRun("tupleChanges", R"(r := (1, 2.5)
r = (3, 4.5)
print(r)
s := r
r = (5, 6.5)
print(s)
total := 0
for i in 0 ..< 3 do
    p := (i, i * 2)
    total += p[0] + p[1]
print(total)
)");
    CHECK_EQUAL(run.output, "(3, 4.5)\n(3, 4.5)\n9\n");
}

// Unpacking gives each part a name by position, nested in brackets; `_` keeps nothing; each name is a variable of
// its own, holding a copy.
TEST(unpackingNamesEachPart) {
    const ProgramRun run = buildAndRun("tupleUnpacking", R"(r := (low := 2.0, high := 9.5)
low, high := r
print(high - low)
pair := (7, (8, 9.5))
x, (y, z) := pair
print(x + y)
print(z)
_, (_, w) := pair
print(w)
(p, q), s := ((1, 2), 3)
print(p + q + s)
x = 0
print(pair[0])
small: u8 = 250
n, _ := (small, 0)
n += 5
print(n)
)");
    CHECK_EQUAL(run.output, "7.5\n15\n9.5\n9.5\n6\n7\n255\n");
}

TEST(unpackingWorksInFunctionsAndLoops) {
    const ProgramRun run = buildAndRun("tupleUnpackingInBodies", R"(sum(n: i64) -> i64 :=
    a, b := (n, n * 2)
    return a + b
print(sum(3))
total := 0
for i in 0 ..< 3 do
    p, q := (i, i * 10)
    total += p + q
print(total)
)");
    CHECK_EQUAL(run.output, "9\n33\n");
}

// Several names take a right side without brackets (the user's rule): `x, v := 0.0, 1.0`, nested brackets still
// taking a tuple.
TEST(severalNamesTakeARightSideWithoutBrackets) {
    const ProgramRun run = buildAndRun("tupleBareRightSide", R"(x, v := 0.5, 2
print(x + v)
a, (b, c) := 1, (2, 3)
print(a + b + c)
_, d := 4, 5
print(d)
)");
    CHECK_EQUAL(run.output, "2.5\n6\n5\n");
}

// `=` changes several variables at once, the whole right side worked out before any changes (the user's rule): a
// swap swaps, and a simultaneous update takes the old values. Written numbers take each variable's type.
TEST(severalVariablesChangeAtOnce) {
    const ProgramRun run = buildAndRun("tupleSeveralChange", R"(a, b := 1, 2
a, b = b, a
print(a)
print(b)
x, v := 1.0, 0.0
x, v = x + v, v - x
print(x)
print(v)
h: f32 = 1.0
n: u8 = 1
h, n = 1 / 3, 200
print(h)
print(n)
pair := (7, (8, 9))
a, (b, _) = pair
print(a + b)
a, (_, b) = 0, (a, a)
print(a + b)
)");
    CHECK_EQUAL(run.output, "2\n1\n1.0\n-1.0\n0.33333334\n200\n15\n7\n");
}

TEST(severalVariablesChangeInLoopsAndFunctions) {
    const ProgramRun run = buildAndRun("tupleSeveralChangeInBodies", R"(fib(n: i64) -> i64 :=
    a, b := 0, 1
    for i in 0 ..< n do
        a, b = b, a + b
    return a
print(fib(10))
)");
    CHECK_EQUAL(run.output, "55\n");
}

// A part of a tuple in a variable changes like the variable (the user's rule), by name or written number, nested too,
// with `+=` and the rest; a copy made before keeps its own value.
TEST(aTuplesPartChangesInPlace) {
    const ProgramRun run = buildAndRun("tuplePartChanges", R"(r := (low := 2.0, high := 9.5)
s := r
r.low = 1
r[1] += 0.5
print(r)
print(s)
pair := (7, (8, 9.5))
pair[1][0] = 5
pair[1][1] *= 2
print(pair)
counts := (evens := 0, odds := 0)
for i in 0 ..< 5 do
    if i % 2 == 0 then
        counts.evens += i
    else
        counts.odds += i
print(counts)
)");
    CHECK_EQUAL(run.output,
                "(low := 1.0, high := 10.0)\n(low := 2.0, high := 9.5)\n(7, (5, 19.0))\n(evens := 6, odds := 4)\n");
}

// A tuple's type is written in brackets, its parts' names with `:` (the user's rule). Written numbers take each part's
// type; an unnamed tuple takes a named type's names, and a named one fits an unnamed type, its names dropped.
TEST(aTuplesTypeIsWrittenInBrackets) {
    const ProgramRun run = buildAndRun("tupleTypesWritten", R"(r: (low: f64, high: f64) = (1, 2.5)
print(r)
p: (f64, f64) = r
print(p)
r = p
print(r.high)
p = (3, 4)
print(p)
nested: ((i64, f64), u8) = ((1, 2), 3)
print(nested)
small: (u8, f32) = (255, 1 / 3)
print(small)
point := (x := 1.0, y := 2.0)
named: (x: f64, y: f64) = point
print(named.y)
)");
    CHECK_EQUAL(run.output,
                "(low := 1.0, high := 2.5)\n(1.0, 2.5)\n2.5\n(3.0, 4.0)\n((1, 2.0), 3)\n(255, 0.33333334)\n2.0\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// `==` and `!=` compare part by part, numbers by true value (the user's rule), nested tuples too; a tuple without names
// compares with a named one; comparisons chain.
TEST(tuplesCompareEqualPartByPart) {
    const ProgramRun run = buildAndRun("tupleEquality", R"(a := (low := 1, high := 2)
if a == (1, 2) then
    print(1)
if a != (low := 1, high := 3) then
    print(2)
if (1, (2, 3.5)) == (1.0, (2, 3.5)) then
    print(3)
u: u8 = 255
if (u, -1) == (255, -1) then
    print(4)
if (nan, 1) != (nan, 1) then
    print(5)
if a == (1, 2) == (1.0, 2.0) then
    print(6)
if a == (1, 3) then
    print(0)
if a != (1, 2) then
    print(0)
b: (x: f64, y: f64) = (1, 2)
if (b[0], b[1]) == (a[0], a[1]) then
    print(7)
)");
    CHECK_EQUAL(run.output, "1\n2\n3\n4\n5\n6\n7\n");
}

// A part written in place meets the other side's part as it would alone (docs/design/tuples.md): an f32's 0.1, a u64's
// largest, in a tuple inside one, on either side, in a chain, read from a struct, and picked by an `if`.
TEST(writtenPartsAreComparedAsTheyWouldBeAlone) {
    const ProgramRun run = buildAndRun("writtenPartsMeet", R"(x: f32 = 0.1
print((x, 1) == (0.1, 1), (0.1, 1) == (x, 1), (x, 1) != (0.1, 1))
print(((x, 2), 1) == ((0.1, 2), 1), (1, (2, x)) != (1, (2, 0.1)))
print((x, 1) == (0.1, 1) == (x, 1), ((x, 1), 2) == ((0.1, 1), 2) == ((x, 1), 2))
print((x, 1) == (0.2, 1), (x, 1) == (0.1, 2), (x, 1) == (0.1, 1) == (x, 2))
t := (x, 1)
print(t == (0.1, 1), t == (low := 0.1, high := 1))
big: u64 = 18446744073709551615
print((big, 1) == (18446744073709551615, 1), (big, 1) == (18446744073709551614, 1))
Spot := struct
    at: (f32, i64)
spot := Spot((0.1, 2))
print(spot.at == (0.1, 2), spot.at != (0.1, 2))
yes := x > 0
print((x, 1) == ((if yes then 0.1 else 0.2), 1), (x, 1) == ((if yes then 0.2 else 0.1), 1))
Pair[T] := struct
    a: T
    b: T
pair := Pair(1.0, 2.0)
print((pair, 1) == (Pair(1, 2), 1), (Pair(1, 3), 1) == (pair, 1))
)");
    const std::string first = "true true false\ntrue false\ntrue true\nfalse false false\ntrue true\n";
    CHECK_EQUAL(run.output, first + "true false\ntrue false\ntrue false\ntrue false\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// Each part is worked out once, before the first pair is compared, whichever pair settles the answer; a list held in
// one is freed once.
TEST(writtenPartsAreWorkedOutOnceAndAlways) {
    const ProgramRun run = buildAndRun("writtenPartsOnce", R"(told(n: i64) -> i64 :=
    print(n)
    return n
print((1, told(2)) == (3, told(4)))
print((told(5), 0.5) == (5, 0.5) == (told(6), 0.5))
Bag := struct
    xs: List[i64]
    size: i64
(a: Bag) == (b: Bag) := a.size == b.size
bag := Bag([1, 2], 3)
print((Bag([4], 3), 1) == (Bag([5], 3), 1) == (Bag([6], 3), 1))
print((bag, 1) == (Bag([5], 4), 1))
for i in 0 ..< 3 do
    mine := Bag([i, i], i)
    print((mine, 1) == (Bag([1], 1), 1), i > 0 and (Bag([i], i), 2) == (Bag([2], 2), 2))
a := Bag([1], 1)
b := Bag([2], 2)
print((if told(7) == 7 then a else b, 1) == (Bag([1], 1), 1))
c := Bag([7], 7)
print(((c, 1), 2) == ((Bag([], 7), 1), 2) == ((Bag([7], 7), 1), 2))
)");
    const std::string first = "2\n4\nfalse\n5\n6\nfalse\ntrue\nfalse\n";
    CHECK_EQUAL(run.output, first + "false false\ntrue false\nfalse true\n7\ntrue\ntrue\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// A tuple is passed as any value is (docs/design/tuples.md): a written one takes the parameter's types, a named one
// fits a type without names and an unnamed one a named type; a parameter without a type takes the tuple as it is.
TEST(tuplesArePassedToFunctions) {
    const ProgramRun run = buildAndRun("tuplesPassed", R"(area(box: (f64, f64)) -> f64 := box[0] * box[1]
print(area((2, 3)))
middle(r: (low: f64, high: f64)) := (r.low + r.high) / 2
print(middle((1.0, 4.0)))
point := (x := 1.0, y := 5.0)
print(area(point))
first(p) := p[0]
print(first((7, 2.5)))
print(first((x := 1.5, y := 2)))
print(first(((1, 2), 3)))
total(n: u8, pair: (u8, i64)) := n + pair[0]
print(total(1, (254, 0)))
)");
    CHECK_EQUAL(run.output, "6.0\n2.5\n5.0\n7\n1.5\n(1, 2)\n255\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// A tuple is returned as any value is; written numbers in a returned tuple wait for the type the other returns give,
// as a returned written number does, and the returns' names join (the user's choice, docs/design/tuples.md).
TEST(tuplesAreReturnedFromFunctions) {
    const ProgramRun run = buildAndRun("tuplesReturned", R"(bounds(a: f64, b: f64) -> (low: f64, high: f64) := (a, b)
r := bounds(1, 2)
print(r.high)
swap(p) := (p[1], p[0])
print(swap((1, 2.5)))
solve(d: f64) :=
    if d < 0 then return (nan, nan)
    return (low := -d, high := d)
print(solve(4))
print(solve(-1).low)
sentinel(x: f64) :=
    if x < 0 then return (0, 0)
    return (x, 2 * x)
print(sentinel(-1))
named(x: f64) :=
    if x < 0 then return (low := 0, high := 0)
    return (x, x)
print(named(-1))
both(x) :=
    if x < 0 then return (0, 1)
    return (0.5, 1)
print(both(-1))
)");
    CHECK_EQUAL(run.output,
                "2.0\n(2.5, 1)\n(low := -4.0, high := 4.0)\nnan\n(0.0, 0.0)\n(low := 0.0, high := 0.0)\n" "(0.0, 1)\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// A written tuple returned above a call of itself settles the type, names and all, as a written number does.
TEST(aReturnedTupleSettlesRecursion) {
    const ProgramRun run = buildAndRun("tupleRecursion", R"(fibPair(n) :=
    if n == 0 then return (0, 1)
    a, b := fibPair(n - 1)
    return (b, a + b)
print(fibPair(10))
steps(n) :=
    if n == 0 then return (now := 0, next := 1)
    p := steps(n - 1)
    return (p.next, p.now + p.next)
print(steps(10).now)
)");
    CHECK_EQUAL(run.output, "(55, 89)\n55\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// One copy per tuple type, each named in the call stack by its parameters' types.
TEST(eachTupleTypeGetsItsOwnCopy) {
    const ProgramRun run = buildAndRun("tupleCopies", R"(first(p) := p[0]
print(first((1, 2)))
print(first((1.5, 2)))
ratio(p) := p[0] // p[1]
print(ratio((7, 2)))
print(ratio((1, 0)))
)");
    CHECK_EQUAL(run.output, "1\n1.5\n3\n");
    CHECK_EQUAL(run.errors,
                textLines({"error at run time: division by zero", " --> program.car:4:18 in ratio(p: (i64, i64))",
                           "called from program.car:6:7"}));
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
}
