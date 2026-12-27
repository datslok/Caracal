#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"

// `==` and `!=` on lists of lists, tuples and structs, and on lists inside structs and tuples
// (docs/design/comparisons.md, "Whole lists"). Messages: tests/messages/check/fail_list_equality_inside.car.

namespace {

const std::string path = R"(Path := struct
    points: List[f64]
    id: i64
)";

const std::string equals = R"(Equals := interface
    (a: ThisType) == (b: ThisType) -> bool
)";

} // namespace

TEST(listsOfListsAreComparedToTheBottom) {
    const ProgramRun run = buildAndRun("listEqualityRows", R"(grid := [[1, 2], [3]]
print(grid == [[1, 2], [3]], grid == [[1, 2], [4]], grid != [[1, 2], [3, 3]])
print(grid == [[1, 2]], grid == [], grid == [[], [3]], [[1, 2], [3]] == grid)
other: List[List[f64]] = [[1, 2], [3]]
print(grid == other, other != grid)
empty: List[List[i64]] = [[]]
print(empty == [[]], [[]] == empty, empty == [], empty == [[], []])
deep := [[[1]], [[2, 3], []]]
print(deep == [[[1]], [[2, 3], []]], deep == [[[1]], [[2, 3], [0]]], deep[1] == [[2, 3], []])
print(grid[0 .. 0] == [[1, 2]], [[nan]] == [[nan]])
)");
    CHECK_EQUAL(run.output, R"(true false true
false false false true
true false
true true false false
true false true
true false
)");
    // The lists with no name are freed, so a checked run has nothing to report.
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

TEST(listsOfTuplesAreComparedPartByPart) {
    const ProgramRun run = buildAndRun("listEqualityTuples", R"(ps := [(1, 0.5), (2, 1.5)]
print(ps == [(1, 0.5), (2, 1.5)], ps == [(1, 0.5), (2, 2.5)], ps != [(1, 0.5), (3, 1.5)])
print(ps == [(1.0, 0.5), (2.0, 1.5)], ps == [(1, 0.5)])
named := [(x := 1, y := 0.5), (x := 2, y := 1.5)]
print(named == ps, named == [(x := 1, y := 0.5), (x := 2, y := 1.5)])
flags := [((true, 1), 2)]
print(flags == [((true, 1), 2)], flags == [((false, 1), 2)])
)");
    CHECK_EQUAL(run.output, R"(true false true
true false
true true
true false
)");
}

// Field by field, or by an `==` written by hand, here on the number alone.
TEST(listsOfStructsAreComparedAsTheStructsAre) {
    const ProgramRun run = buildAndRun("listEqualityStructs", R"(Account := struct
    number: i64
    balance: f64
(a: Account) == (b: Account) := a.number == b.number
Ship := struct
    id: i64
    fuel: f64
fleet := [Ship(1, 2), Ship(2, 3)]
print(fleet == [Ship(1, 2), Ship(2, 3)], fleet == [Ship(1, 2), Ship(2, 4)], fleet != fleet)
bank := [Account(1, 10), Account(2, 20)]
print(bank == [Account(1, 0), Account(2, 0)], bank == [Account(1, 10), Account(3, 20)])
print([bank.copy()] == [[Account(1, 0), Account(2, 0)]], (bank, 1) == ([Account(1, 5), Account(2, 5)], 1))
)");
    CHECK_EQUAL(run.output, R"(true false false
true false
true true
)");
    CHECK_EQUAL(run.errors, "");
}

TEST(listsInsideStructsAndTuplesAreCompared) {
    const ProgramRun run = buildAndRun("listEqualityFields", path + R"(p := Path([1, 2], 7)
q := Path([1, 2], 7)
print(p == q, p != q, p == Path([1, 2], 8), p == Path([1], 7), Path([1, 2], 7) == Path([1, 2], 7))
q.points.append(3)
print(p == q, q == Path([1, 2, 3], 7))
paths := [p.copy(), q.copy()]
print(paths == [Path([1, 2], 7), Path([1, 2, 3], 7)], paths == [Path([1, 2], 7), Path([1, 2, 4], 7)])
print(paths[0] == p, paths[0] == paths[1], paths[1].points == q.points)
t := ([1, 2], 3)
print(t == ([1, 2], 3), t == ([1, 2], 4), t != ([1], 3), t == ([1.0, 2.0], 3))
made() := ([1, 2], 3)
print(made() == made(), made() == t, made() != ([1, 2], 3))
nested := ((3, [[1], [2]]), true)
print(nested == ((3, [[1], [2]]), true), nested == ((3, [[1], [3]]), true))
)");
    CHECK_EQUAL(run.output, R"(true false false false true
false true
true false
true false true
true false true true
true true false
true false
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// Each written number is read as the number in its place, however deep, and one that can't be leaves the others.
TEST(writtenNumbersInsideMeetTheTypeInTheirPlace) {
    const ProgramRun run = buildAndRun("listEqualityInsideWritten", R"(rows: List[List[f32]] = [[0.1], [0.2, 0.3]]
print(rows == [[0.1], [0.2, 0.3]], [[0.1], [0.2, 0.3]] == rows, rows != [[0.1], [0.2, 0.3]])
tenth := 0.1
print(rows == [[tenth], [0.2, 0.3]])
pairs: List[(f32, u8)] = [(0.1, 1), (0.2, 2)]
print(pairs == [(0.1, 1), (0.2, 2)], pairs == [(0.1, 1), (0.2, 300)])
print(pairs == [(0.1, 1.0), (0.2, 2.0)], pairs == [(0.1, 1), (0.2, 2.5)])
x: f32 = 0.5
print(pairs != [(x, 1), (0.2, 2)], pairs[1 .. 1] == [(0.2, 2)])
t: (List[f32], f32) = ([0.1], 0.2)
print(t == ([0.1], 0.2), ([0.1], 0.2) == t, t == ([tenth], 0.2))
wide := ([0.1], 0.2)
print(t == ([0.1], 0.2) == wide, t == wide)
print(rows == [[0.1], [0.2, 0.3]] == [[0.1], [0.2, 0.3]])
u: (List[(f32, i64)], i64) = ([(0.1, 1)], 2)
print(u == ([(0.1, 1)], 2), ([(0.1, 1)], 2) != u, u == ([(0.1, 2)], 2))
)");
    CHECK_EQUAL(run.output, R"(true true false
false
true false
true false
true true
true true false
true false
true
true false false
)");
    CHECK_EQUAL(run.errors, "");
}

// Inside functions, loops, a struct's own `==`, an `if`'s pick and slices, with the lists of a call freed.
TEST(insideListsAreComparedWhereverABoolGoes) {
    const ProgramRun run = buildAndRun("listEqualityInsidePlaces", path + R"(Fleet := struct
    paths: List[Path]
    name: i64
(a: Fleet) == (b: Fleet) := a.paths == b.paths
same(a, b) := a == b
rows(n: i64) -> List[List[i64]] :=
    made: List[List[i64]] = []
    for i in 1 .. n do
        made.append([i, i * i])
    return made
isStart(xs: List[List[i64]], n: i64) -> bool :=
    if n == 0 then
        return true
    return xs[0 ..< n] == rows(n) and isStart(xs, n - 1)
print(same([[1]], [[1]]), same(Path([1], 2), Path([1], 3)), same(([1], 2), ([1], 2)))
print(rows(2) == rows(2), rows(2) == rows(3), isStart(rows(4), 4))
f := Fleet([Path([1], 2), Path([3], 4)], 5)
print(f == Fleet([Path([1], 2), Path([3], 4)], 6), f != Fleet([Path([1], 2)], 5))
found := 0
for p in f.paths do
    if p == Path([3], 4) then
        found += 1
print(found)
for p in mut f.paths do
    if p == Path([3], 4) then
        p.points.append(9)
print(f.paths[1] == Path([3, 9], 4))
print((if found == 1 then f.paths else [Path([5], 0)]) == f.paths[0 .. 1])
grid := rows(2)
while grid != rows(5) do
    n := grid.len() + 1
    grid.append([n, n * n])
print(grid.len(), grid == rows(5) == rows(5), false and grid == rows(5))
first := f.paths[0]
print(first == f.paths[0], first == f.paths[1])
)");
    CHECK_EQUAL(run.output, R"(true false true
true false true
true true
1
true
true
5 true false
true false
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// An interface asking for `==` takes whatever `==` compares, lists among them, as does a function for any such type.
TEST(anInterfaceAskingForEqualityTakesLists) {
    const ProgramRun run = buildAndRun("listEqualityInterface", equals + path + R"(Pair[T] := struct
    first: T
    second: T
same[T: Equals](a: T, b: T) := a == b
inLists[T: Equals](a: T, b: T) := [a.copy()] == [b.copy()]
[T: Equals](a: Pair[T]) == (b: Pair[T]) := a.first == b.first
print(same([1, 2], [1, 2]), same([[1]], [[2]]), same(([1], 2), ([1], 2)))
print(same(Path([1], 2), Path([1], 2)), same([Path([1], 2)], [Path([1], 3)]))
print(inLists(Path([1], 2), Path([1], 2)), inLists([1], [2]))
print([Pair(1, 2)] == [Pair(1, 3)], Pair([1], [2]) == Pair([1], [3]), [Pair([1], [2])] == [Pair([2], [2])])
tenths: List[Pair[f32]] = [Pair(0.1, 0.2)]
print(tenths == [Pair(0.1, 0.2)], tenths == [Pair(0.2, 0.2)])
)");
    CHECK_EQUAL(run.output, R"(true false true
true false
true false
true true false
true false
)");
    CHECK_EQUAL(run.errors, "");
}

// `<` by hand on a struct holding a list: `<=` is "`<` or `==`", the `==` its own, list and all.
TEST(orEqualComparesTheListsOfAStruct) {
    const ProgramRun run =
        buildAndRun("listEqualityOrder",
                    path + R"((a: Path) < (b: Path) := a.id < b.id or (a.id == b.id and a.points.len() < b.points.len())
print(Path([1], 2) <= Path([1], 2), Path([1], 2) <= Path([9], 2), Path([1], 2) <= Path([9], 3))
)");
    CHECK_EQUAL(run.output, "true false true\n");
    CHECK_EQUAL(run.errors, "");
}

// The compiled code grows with the pairs of types compared: here the list of rows, and a row.
TEST(aListOfListsAddsOneFunctionADepth) {
    const std::unique_ptr<FrontEnd> front = runFrontEnd(R"(grid := [[1, 2]]
print(grid == grid, grid != [[3]], grid[0] == grid[0], (grid[0].copy(), 1) == ([1], 1))
)");
    REQUIRE_EQUAL(front->collector.errorCount(), 0U);
    int comparing = 0;
    for (std::uint32_t index = 0; index < front->program.functions.size(); ++index) {
        comparing += front->program.functions[program::FunctionId{.value = index}].written == "==" ? 1 : 0;
    }
    CHECK_EQUAL(comparing, 2);
}

// An `==` by hand comparing lists of ever bigger types is told, not made without end.
TEST(anEqualityAskingForEverBiggerListsIsTold) {
    const std::unique_ptr<FrontEnd> front = runFrontEnd(equals + R"(Pair[T] := struct
    first: T
    second: T
[T: Equals](a: Pair[T]) == (b: Pair[T]) := [Pair(a, a)] == [Pair(b, b)]
print(Pair(1, 2) == Pair(1, 2))
)");
    CHECK(front->collector.errorCount() > 0);
}
