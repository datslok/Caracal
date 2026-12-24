#include "test.h"

#include "build_helpers.h"

// `==` and `!=` on whole lists of numbers and bools, one true or false (docs/design/comparisons.md, "Whole lists").
// Messages: tests/messages/check/fail_list_equality.car.

TEST(listsAreEqualWhenEveryElementIs) {
    const ProgramRun run = buildAndRun("listEquality", R"(xs := [1, 2, 3]
ys := [1, 5, 3]
print(xs == ys, xs != ys)
print(xs == xs, xs != xs)
print(xs == [1, 2, 3], [1, 2, 4] == xs, [0, 2, 3] == xs)
print([1, 2] == [1, 2, 3], [1, 2, 3] == [1, 2], [1, 2] != [1, 2, 3])
flags := [true, false]
print(flags == [true, false], flags == [true, true], flags != [false, false])
ys[1] = 2
print(xs == ys)
ys.append(4)
print(xs == ys)
)");
    CHECK_EQUAL(run.output, R"(false true
true false
true false false
false false true
true false true
true
false
)");
    // The lists with no name are freed, so a checked run has nothing to report.
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// Numbers of any two types compare by true value, as they do alone; nan is not itself, and 0.0 is -0.0.
TEST(listsOfTwoNumberTypesCompareByTrueValue) {
    const ProgramRun run = buildAndRun("listEqualityTypes", R"(whole := [1, 2]
decimals := [1.0, 2.0]
print(whole == decimals, decimals == whole, decimals != whole)
print([1, 2] == [1.0, 2.0], whole == [1, 2.5])
bytes: List[u8] = [255, 1]
signed: List[i8] = [-1, 1]
print(bytes == signed, bytes == [255, 1], bytes == [-1, 1], bytes == [300, 1])
big := [9007199254740993]
print(big == [9007199254740992.0], big == [9007199254740993])
rounded := [9007199254740992.0]
print(rounded == [9007199254740993], rounded == [9007199254740992])
none := [nan]
print(none == none, none != none, [0.0] == [-0.0])
)");
    CHECK_EQUAL(run.output, R"(true true false
true false
false true false false
false true
false true
false true true
)");
}

// A written list's numbers are read as the other list's type, as one written number is, so an f32's 0.1 is itself; a
// variable's f64 keeps its own value.
TEST(aWrittenListMeetsTheOtherSidesType) {
    const ProgramRun run = buildAndRun("listEqualityWritten", R"(xs: List[f32] = [0.1, 0.2]
print(xs == [0.1, 0.2], [0.1, 0.2] == xs, xs != [0.1, 0.2])
tenth := [0.1, 0.2]
print(xs == tenth, tenth == [0.1, 0.2])
print([0.1, 0.2] == xs == [0.1, 0.2])
print(tenth == [0.1, 0.2] == xs)
halves: List[f32] = [1, 0.5]
print(halves == [1, 0.5])
print(xs == [0.1, 1e300])
)");
    CHECK_EQUAL(run.output, R"(true true false
false true
true
true
true
false
)");
}

TEST(anEmptyListTakesTheOtherSidesType) {
    const ProgramRun run = buildAndRun("listEqualityEmpty", R"(xs := [1, 2]
print(xs == [], [] == xs, xs != [])
xs.clear()
print(xs == [], [] != xs, xs == [1])
none: List[f64] = []
print(none == xs)
print(xs == [] == none)
)");
    CHECK_EQUAL(run.output, R"(false false true
true false false
true
true
)");
}

// Nothing is copied: slices, rows and fields are compared where they lie.
TEST(slicesRowsAndFieldsAreComparedWhereTheyLie) {
    const ProgramRun run = buildAndRun("listEqualitySlices", R"(Path := struct
    points: List[f64]
xs := [1, 2, 1, 2, 3]
one := 1
print(xs[0 .. 1] == xs[2 .. 3], xs[0 .. 1] == xs[3 .. 4], xs[1 ..< one] == [])
part := mut xs[2 .. 3]
part[0] = 9
print(part == [9, 2], xs == [1, 2, 9, 2, 3])
grid := [[1, 2], [1, 2], [3]]
print(grid[0] == grid[1], grid[1] == grid[2], grid[2] != [3])
row := grid[0]
print(row == grid[1])
path := Path([0.5, 1])
print(path.points == [0.5, 1])
)");
    CHECK_EQUAL(run.output, R"(true false true
true true
true false false
true
true
)");
    CHECK_EQUAL(run.errors, "");
}

// In functions, conditions, loops, an `if`'s pick, with `and` and `not`, and of lists a call gives back, each freed.
TEST(listEqualityWorksWhereverABoolDoes) {
    const ProgramRun run = buildAndRun("listEqualityPlaces", R"(same(a, b) := a == b
upTo(n: i64) -> List[i64] :=
    made: List[i64] = []
    for i in 0 ..< n do
        made.append(i)
    return made
isStart(xs: List[i64], n: i64) -> bool :=
    if n == 0 then
        return xs[0 ..< n] == upTo(0)
    return xs[0 ..< n] == upTo(n) and isStart(xs, n - 1)
print(same([1], [1]), same([1], [1.5]), same([true], [false]), same(2, 2))
print(upTo(3) == upTo(3), upTo(3) == upTo(4))
print(isStart([0, 1, 2], 3), isStart([0, 5, 2], 3))
count := 0
xs := upTo(0)
while xs != [0, 1, 2] do
    xs.append(count)
    count += 1
print(count)
if xs == upTo(3) and not (xs == []) then
    print(1)
print((if count == 3 then xs else [7]) == [0, 1, 2])
print(false and xs == upTo(3), xs == upTo(3) == upTo(3), xs == upTo(2) == upTo(2))
)");
    CHECK_EQUAL(run.output, R"(true false false true
true false
true false
3
1
true
false true false
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// Written whole numbers waiting for a type are read, so they are i64s from there on.
TEST(comparingAListReadsItsWrittenNumbers) {
    const ProgramRun run = buildAndRun("listEqualityWaiting", R"(xs := [0, 1]
print(xs == [0.0, 1.0])
xs.append(2)
print(xs)
)");
    CHECK_EQUAL(run.output, "true\n[0, 1, 2]\n");
}
