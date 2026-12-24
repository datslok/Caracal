#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"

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

// Inside a struct's own `==` and its check, a loop over rows, an unnamed function, a default, and a list a function
// may change.
TEST(listsAreComparedInsideOtherCode) {
    const ProgramRun run = buildAndRun("listEqualityInside", R"(Path := struct
    points: List[f64]
    check points != [9.0]
(a: Path) == (b: Path) := a.points == b.points
p := Path([1, 2])
print(p == Path([1, 2]), p != Path([1, 3]), p == Path([1, 2.5]))
grid := [[1, 2], [3], [1, 2]]
found := 0
for row in grid do
    if row == [1, 2] then
        found += 1
print(found)
starts := xs => xs == [1, 2]
print(starts(grid[0]), starts(grid[1]))
grew(mut xs: List[i64]) -> bool :=
    before := xs.copy()
    xs.append(7)
    return xs != before
mine := [1]
print(grew(mine), mine == [1, 7])
isThree(xs: List[i64], isSame: bool = [1] == [1]) := isSame and xs == [3]
print(isThree([3]), isThree([3], false))
Path([9])
)");
    CHECK_EQUAL(run.output, R"(true true false
2
true false
true true
true false
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK(run.errors.starts_with(
        "error at run time: check failed: points != [9.0]\n --> program.car:3:11 in Path.check"));
}

// The compiled code grows with the pairs of types compared, not with the comparisons written.
TEST(onePairOfListTypesIsComparedByOneFunction) {
    const std::unique_ptr<FrontEnd> front = runFrontEnd(R"(xs := [1, 2]
ys := [1.5]
print(xs == xs, xs != [3], xs[0 .. 0] == xs, xs == ys, xs != ys)
)");
    REQUIRE_EQUAL(front->collector.errorCount(), 0U);
    int comparing = 0;
    for (std::uint32_t index = 0; index < front->program.functions.size(); ++index) {
        comparing += front->program.functions[program::FunctionId{.value = index}].written == "==" ? 1 : 0;
    }
    CHECK_EQUAL(comparing, 2);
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

// Lists of one number type are compared a block at a time, so every length and every place a difference can stand is
// tried past two of the longest block, 64 elements, in slices starting off a block's edge, with what lies after the
// end different.
TEST(aDifferenceIsFoundAtEveryPlaceInABlock) {
    const ProgramRun run = buildAndRun("listEqualityBlocks", R"(wrongAnswers(values) :=
    one, other := values[0], values[1]
    xs := [one]
    ys := [one]
    for i in 1 .. 135 do
        xs.append(one)
        ys.append(one)
    wrong := 0
    for n in 0 .. 130 do
        ys[n + 1] = other
        if xs[1 ..< n + 1] != ys[1 ..< n + 1] then
            wrong += 1
        ys[n + 1] = one
        for i in 1 .. n do
            ys[i] = other
            if xs[1 ..< n + 1] == ys[1 ..< n + 1] then
                wrong += 1
            ys[i] = one
    return wrong
i8s: List[i8] = [-128, 0]
u8s: List[u8] = [128, 0]
i16s: List[i16] = [-32768, 0]
u16s: List[u16] = [256, 0]
i32s: List[i32] = [65536, 0]
u32s: List[u32] = [2147483648, 0]
i64s := [4294967296, 0]
u64s: List[u64] = [9223372036854775808, 0]
f32s: List[f32] = [1e-40, 0]
f64s := [5e-324, 0.0]
print(wrongAnswers([true, false]), wrongAnswers(i8s), wrongAnswers(u8s))
print(wrongAnswers(i16s), wrongAnswers(u16s), wrongAnswers(i32s), wrongAnswers(u32s))
print(wrongAnswers(i64s), wrongAnswers(u64s), wrongAnswers(f32s), wrongAnswers(f64s))
)");
    CHECK_EQUAL(run.output, "0 0 0\n0 0 0 0\n0 0 0 0\n");
    CHECK_EQUAL(run.errors, "");
}

// Never as bytes: in a block too, nan is not itself and 0.0 is -0.0.
TEST(decimalsInABlockCompareByValue) {
    const ProgramRun run = buildAndRun("listEqualityBlockDecimals", R"(filled[T](value: T) -> List[T] :=
    made: List[T] = []
    for i in 0 ..< 40 do
        made.append(value)
    return made
zeros := filled(0.0)
print(zeros == filled(-0.0), zeros != filled(-0.0))
zeros[35] = nan
print(zeros == zeros, zeros != zeros)
single: f32 = 0
singles := filled(single)
print(singles == filled(-single))
singles[3] = nan
print(singles == singles)
)");
    CHECK_EQUAL(run.output, "true false\nfalse true\ntrue\nfalse\n");
}

// Only pairs of two number types, and structs, tuples and lists, are compared one element at a time.
TEST(listsOfOneNumberTypeAreComparedWithoutALoopOfTheirOwn) {
    const auto comparesOneByOne = [](const std::string& lists) {
        const std::unique_ptr<FrontEnd> front = runFrontEnd(lists + "print(xs == ys)\n");
        CHECK_EQUAL(front->collector.errorCount(), 0U);
        bool loops = false;
        for (std::uint32_t index = 0; index < front->program.functions.size(); ++index) {
            const program::Function& function = front->program.functions[program::FunctionId{.value = index}];
            for (std::uint32_t at = 0; function.written == "==" && at < function.instructions.size(); ++at) {
                const program::InstructionId id{.value = at};
                loops = loops || function.instructions[id].op == program::Op::loopStart;
            }
        }
        return loops;
    };
    CHECK(!comparesOneByOne("xs := [1, 2]\nys := [1, 3]\n"));
    CHECK(!comparesOneByOne("xs := [1.5]\nys := [2.5]\n"));
    CHECK(!comparesOneByOne("xs := [true]\nys := [false]\n"));
    CHECK(comparesOneByOne("xs := [1, 2]\nys := [1.5]\n"));
    CHECK(comparesOneByOne("xs := [(1, 2)]\nys := [(1, 3)]\n"));
}
