#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"

// `<`, `<=`, `>` and `>=` on lists and slices of numbers ask their question of every pair; lists of different lengths
// and two empty ones stop the program (the user's rules, docs/design/comparisons.md, "Every part").
// Messages: tests/messages/check/fail_list_order.car.

namespace {

// That the program prints `output`, then stops at that place with that message.
void checkStops(const std::string& testName, const std::string& source, const std::string& output,
                const std::string& message, int line, int column) {
    const ProgramRun run = buildAndRun(testName, source);
    CHECK_EQUAL(run.output, output);
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK_EQUAL(run.errors, runtimeError(message, line, column));
}

} // namespace

TEST(aListIsSmallerWhereEveryElementIs) {
    CHECK_EQUAL(outputAtEveryLimit("listOrder", R"(xs := [1, 5, 3]
ys := [2, 7, 4]
zs := [2, 5, 4]
print(xs < ys, xs < zs, xs <= zs, ys < xs, xs < xs, xs <= xs)
print(ys > xs, zs > xs, zs >= xs, xs > ys, xs > xs, xs >= xs)
print(xs < [2, 6, 3], xs < [2, 6, 4], xs < [1, 6, 4], [0, 4, 2] < xs, [9, 4, 2] >= xs)
print([1, 2] < [2, 3], [1, 2] < [2, 2], [1, 2] <= [2, 2], [5] > [4])
xs[1] = 4
print(xs < zs, not (xs < zs))
)"),
                R"(true false true false false true
true false true false false true
false true false true false
true false true true
true false
)");
}

// Numbers of any two types by true value, and nothing is smaller than, or as small as, nan.
TEST(listsAreOrderedByTrueValue) {
    CHECK_EQUAL(outputAtEveryLimit("listOrderValues", R"(whole := [1, 2]
decimals := [1.5, 2.5]
print(whole < decimals, decimals > whole, decimals <= whole, whole < [1.5, 2])
bytes: List[u8] = [255, 1]
signed: List[i8] = [-1, 0]
print(signed < bytes, bytes < signed, bytes >= signed, bytes < [300, 2], bytes > [-1, -1])
big := [9007199254740993]
print(big > [9007199254740992.0], big <= [9007199254740992.0])
single: List[f32] = [0.1, 0.2]
print(single <= [0.1, 0.2], single < [0.1, 0.3], [0.1, 0.2] >= single)
none := [nan]
print(none < [1.0], none >= [1.0], none <= none, [0.0] <= [-0.0], [0.0] < [-0.0])
)"),
                R"(true true false false
true false true true true
true false
true false true
false false false true false
)");
}

// Nothing is copied: slices, rows and fields are compared where they lie, and lists with no name freed after.
TEST(slicesRowsAndFieldsAreOrderedWhereTheyLie) {
    const ProgramRun run = buildAndRun("listOrderSlices", R"(Path := struct
    points: List[f64]
upTo(n: i64) -> List[i64] :=
    made: List[i64] = []
    for i in 0 ..< n do
        made.append(i)
    return made
xs := [1, 2, 3, 4]
one := 1
print(xs[0 .. 1] < xs[2 .. 3], xs[one .. 2] > xs[0 .. one], xs[0 .. 2] < [2, 3, 3], xs[one ..] < upTo(3))
part := mut xs[2 .. 3]
part[0] = 9
print(part > [8, 3], xs[1 .. 2] < part)
grid := [[1, 2], [3, 4], [3]]
print(grid[0] < grid[1], grid[2] <= grid[2])
row := grid[1]
print(row > grid[0])
path := Path([0.5, 1])
print(path.points < [1, 1.5])
print(upTo(3) <= upTo(3), upTo(2) < [1, 2], upTo(2) > upTo(2))
)");
    CHECK_EQUAL(run.output, R"(true true false false
true false
true true
true
true
true true false
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

TEST(aChainOfListsAsksEachPair) {
    CHECK_EQUAL(outputAtEveryLimit("listOrderChain", R"(told(n: i64) -> List[i64] :=
    print(n)
    return [n, n]
isInside(p, low, high) := low < p < high
low := [0, 0]
high := [10, 5]
print(isInside([3, 4], low, high), isInside([3, 5], low, high), isInside([0, 4], low, high))
print(low <= [0, 5] <= high, high > [1, 1] > low, [1, 1] < [2, 2] < [2, 3])
print(told(1) < told(2) < told(3))
print((told(4) > told(5)) and told(6) > told(7))
)"),
                R"(true false false
true true false
1
2
3
true
4
5
false
)");
}

// Whatever the numbers say (the user's rule): 0 < -1 fails already, yet `high` is looked at.
TEST(aChainOfListsLooksAtEveryLengthFirst) {
    const std::string lists = R"(low := [0, 0]
p := [-1, 5]
high := [9, 9, 9]
none: List[i64] = []
)";
    checkStops("listChainLengths", lists + R"(print(low < p and p < high)
print(low < p < high)
)",
               "false\n", "`p` has 2 elements, but `high` has 3", 6, 15);
    checkStops("listChainEmptySide", lists + "print(low > p >= none)\n", "", "`p` has 2 elements, but `none` has 0", 5,
               15);
    // The first pair is told first, and a later one past two that say false.
    checkStops("listChainFirstPair", lists + "print(low < high < p)\n", "", "`low` has 2 elements, but `high` has 3", 5,
               11);
    checkStops("listChainFourSides", lists + "print(low < p < p < high)\n", "", "`p` has 2 elements, but `high` has 3",
               5, 19);
    const ProgramRun run = buildAndRun("listChainInAFunction", R"(isInside(p, low, high) := low <= p <= high
print(isInside([5, 5], [0, 0], [9, 9]), isInside([-1, 5], [0, 0], [9, 9]))
print(isInside([-1, 5], [0, 0], [9]))
)");
    CHECK_EQUAL(run.output, "true false\n");
    CHECK_EQUAL(run.errors, R"(error at run time: `p` has 2 elements, but `high` has 1
 --> program.car:1:36 in isInside(p: List[i64], low: List[i64], high: List[i64])
called from program.car:3:7
)");
}

// So a call in any side's place always runs, each once and from the left, and its list is freed; `==` asks nothing of
// the lengths first, and still stops at the first pair that differs.
TEST(aChainOfListsWorksOutEverySide) {
    const ProgramRun run = buildAndRun("listChainSides", R"(told(n: i64) -> List[i64] :=
    print(n)
    return [n, n]
zero(mut xs: List[i64]) -> List[i64] :=
    xs[0] = 0
    return [9, 9]
print(told(1) < told(0) < told(3))
print(told(1) < told(2) < told(3) < told(4), told(4) > told(5) > told(3) > told(2))
print(told(1) == told(0) == told(3))
print(false and told(1) < told(2) < told(3))
xs := [5, 5]
print(xs < [6, 6] < zero(xs), [6, 6] < xs < [9, 9], xs)
rounds := 0
while [0, 0] <= xs < told(rounds + 6) do
    xs[1] += 1
    rounds += 1
    if rounds == 2 then break
print(xs, if told(1) < xs < told(2) then 1 else 0)
)");
    CHECK_EQUAL(run.output, R"(1
0
3
false
1
2
3
4
4
5
3
2
true false
1
0
false
false
true false [0, 5]
6
7
1
2
[0, 7] 0
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// In functions made for each type, conditions, loops, an `if`'s pick, and a function calling itself.
TEST(listOrderWorksWhereverABoolDoes) {
    const ProgramRun run = buildAndRun("listOrderPlaces", R"(below(a, b) := a < b
isRising(xs: List[i64], n: i64) -> bool :=
    if n == 1 then
        return true
    return xs[n - 2 ..< n - 1] < xs[n - 1 ..< n] and isRising(xs, n - 1)
print(below([1], [2]), below([1], [0.5]), below(1, 2), below((1, 2), (2, 3)))
print(isRising([1, 2, 5], 3), isRising([1, 5, 2], 3))
speeds := [1, 1]
limits := [4, 3]
steps := 0
while speeds < limits do
    speeds[0] += 1
    speeds[1] += 1
    steps += 1
print(steps, speeds)
for row in [[1, 2], [5, 6]] do
    if row <= limits then print(row) else print(0)
print(len(speeds) == 3 and speeds < [1, 2, 3])
print((if steps == 2 then speeds else limits) < [4, 4])
)");
    CHECK_EQUAL(run.output, R"(true false true true
true false
2 [3, 3]
[1, 2]
0
false
true
)");
    CHECK_EQUAL(run.errors, "");
}

TEST(listsOfDifferentLengthsStopTheProgram) {
    checkStops("listOrderLengths", R"(xs := [1, 2]
ys := [3, 4, 5]
print(xs == ys, len(xs) == len(ys) and xs < ys)
print(xs < ys)
)",
               "false false\n", "`xs` has 2 elements, but `ys` has 3", 4, 10);
    // Whatever the numbers say: 0 >= 1 fails, yet the lengths are asked first.
    checkStops("listOrderLengthsFirst", R"(xs := [0]
ys := [1, 2]
print(xs >= ys)
)",
               "", "`xs` has 1 element, but `ys` has 2", 3, 10);
    checkStops("listOrderLengthsSlice", R"(xs := [1, 2, 3]
n := 3
if xs[0 ..< n] > xs[0 .. 0] then print(1)
)",
               "", "`xs[0 ..< n]` has 3 elements, but `xs[0 .. 0]` has 1", 3, 16);
    checkStops("listOrderLengthsEmpty", R"(xs := [1, 2]
ys := [1, 2]
ys.clear()
print(xs < xs, xs <= ys)
)",
               "", "`xs` has 2 elements, but `ys` has 0", 4, 19);
}

TEST(twoEmptyListsStopTheProgram) {
    checkStops("listOrderEmpty", R"(xs: List[i64] = []
ys: List[f64] = []
print(xs == ys, len(xs) > 0 and xs < ys)
print(xs <= ys)
)",
               "true false\n", "`xs` and `ys` are both empty, so `<=` has nothing to compare", 4, 10);
    checkStops("listOrderEmptyItself", R"(xs: List[i64] = []
print(xs > xs)
)",
               "", "`xs` is empty, so `>` has nothing to compare", 2, 10);
}

// A side too long to show, or written over several lines, is named by where it stands.
TEST(aLongSideIsNamedByItsPlace) {
    checkStops("listOrderLongSide", R"(xs := [1]
first(values: List[i64], count: i64) -> List[i64] := [values[0], count]
print(first([1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12], 5) < xs)
)",
               "", "the list on the left has 2 elements, but `xs` has 1", 3, 57);
    checkStops("listOrderLongSides", R"(xs: List[i64] = []
print(xs < first(
    xs))
first(values: List[i64]) -> List[i64] := values.copy()
)",
               "", "`xs` and the list on the right are both empty, so `<` has nothing to compare", 2, 10);
}

// The compiled code grows with the pairs of types compared and the signs used, not with the comparisons written.
TEST(onePairOfListTypesIsOrderedByOneFunctionASign) {
    const std::unique_ptr<FrontEnd> front = runFrontEnd(R"(xs := [1, 2]
ys := [1.5, 2]
print(xs < xs, xs < [3, 4], xs[0 .. 0] < xs[1 .. 1], xs < ys, xs == xs, xs <= xs)
)");
    REQUIRE_EQUAL(front->collector.errorCount(), 0U);
    std::string comparing;
    for (std::uint32_t index = 0; index < front->program.functions.size(); ++index) {
        const program::Function& function = front->program.functions[program::FunctionId{.value = index}];
        if (!function.written.empty()) {
            comparing += std::string(function.written) + " ";
        }
    }
    CHECK_EQUAL(comparing, "< < == <= ");
}
