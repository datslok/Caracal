#include "test.h"

#include "build_helpers.h"
#include "test_heap.h"

#include "runtime/print_aligned.h"

#include <format>
#include <string>
#include <vector>

// `print(grid, aligned = true)`: a row a line, its numbers pushed right to their column's width
// (docs/design/list-printing.md). Messages: tests/messages/check/fail_print_options.car.

namespace {

std::string printed(const std::string& testName, const std::string& source) {
    const ProgramRun run = buildAndRun(testName, source);
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
    return run.output;
}

} // namespace

TEST(anAlignedGridLinesUpItsColumns) {
    CHECK_EQUAL(printed("alignedGrid", R"(grid := [[5, 120, 7, 1500], [12, 8, 1430, 2], [-100, 0, 3, 44]]
print(grid, aligned = true)
print(grid)
)"),
                R"([
    [   5, 120,    7, 1500],
    [  12,   8, 1430,    2],
    [-100,   0,    3,   44]
]
[[5, 120, 7, 1500], [12, 8, 1430, 2], [-100, 0, 3, 44]]
)");
}

TEST(anAlignedGridOfEachKindLinesUp) {
    CHECK_EQUAL(printed("alignedKinds", R"(decimals := [[0.5, 100.0], [12.25, 1e20]]
print(decimals, aligned = true)
print(decimals, aligned = true, decimals = 1)
print([[true, false], [false, true]], aligned = true)
thin: List[List[f32]] = [[0.1, 2.5], [10.25, 3]]
print(thin, aligned = true)
small: List[List[u8]] = [[1, 255], [20, 3]]
print(small, aligned = true)
)"),
                R"([
    [  0.5, 100.0],
    [12.25,  1e20]
]
[
    [ 0.5,                   100.0],
    [12.2, 100000000000000000000.0]
]
[
    [ true, false],
    [false,  true]
]
[
    [  0.1, 2.5],
    [10.25, 3.0]
]
[
    [ 1, 255],
    [20,   3]
]
)");
}

// A short row ends earlier; an empty one is still a row.
TEST(alignedRowsMayDifferInLength) {
    CHECK_EQUAL(printed("alignedRagged", R"(print([[1], [200, 3, 4], [], [5, 60]], aligned = true)
none: List[List[i64]] = []
print(none, aligned = true)
empty := [[1]]
empty[0].clear()
print(empty, aligned = true)
)"),
                R"([
    [  1],
    [200,  3, 4],
    [],
    [  5, 60]
]
[]
[
    []
]
)");
}

// Known only when running, off, and beside other values, which print as ever.
TEST(alignedTakesAnyBool) {
    CHECK_EQUAL(printed("alignedBool", R"(grid := [[1, 20], [300, 4]]
yes := grid.len() > 1
print(grid, aligned = yes)
print(grid, aligned = not yes)
print(7, grid, [8, 900], aligned = true)
)"),
                R"([
    [  1, 20],
    [300,  4]
]
[[1, 20], [300, 4]]
7 [
    [  1, 20],
    [300,  4]
] [8, 900]
)");
}

// Only the rows and numbers shown count for a column's width, so a hidden long one leaves no gap. The last numbers
// of a cut row line up with other cut rows' only.
TEST(aLongAlignedGridIsStillASummary) {
    std::string sevens;
    for (int count = 1; count < 50; ++count) {
        sevens += ", 7";
    }
    CHECK_EQUAL(printed("alignedSummary", R"(grid := []
for i in 0 ..< 60 do
    grid.append([i, 1])
grid[30][1] = 1234567
print(grid, aligned = true)
wide := []
for row in 0 ..< 2 do
    numbers := []
    for i in 0 ..< 1001 do
        numbers.append(i * (row + 1))
    numbers[500] = 1234567
    wide.append(numbers)
print(wide, aligned = true)
narrower := [[0], [7]]
for i in 1 ..< 51 do
    narrower[0].append(i)
    if i < 50 then
        narrower[1].append(7)
print(narrower, aligned = true)
)"),
                R"([
    [ 0, 1],
    [ 1, 1],
    [ 2, 1],
    ...,
    [57, 1],
    [58, 1],
    [59, 1]
] (60 elements)
[
    [0, 1, 2, ...,  998,  999, 1000] (1,001 elements),
    [0, 2, 4, ..., 1996, 1998, 2000] (1,001 elements)
]
[
    [0, 1, 2, ..., 48, 49, 50] (51 elements),
    [7)" + sevens + R"(]
]
)");
}

namespace {

std::string written;

void keepWritten(const char* bytes, unsigned int length) {
    written.append(bytes, length);
}

void gatherWholeRow(const void* row, int /*decimals*/, runtime::ListText* text) {
    const auto& parts = *static_cast<const runtime::ListParts*>(row);
    const auto gatherNumber = [](const void* number, int /*decimals*/, runtime::ListText* to) {
        runtime::caracalGatherSigned(to, *static_cast<const long long*>(number));
    };
    runtime::caracalGatherList(text, parts.elements, parts.length, sizeof(long long), gatherNumber, 0);
}

} // namespace

// Only a row longer than a summary needs pages for its widths, given back once printed; with none left the heap's
// handler is called and nothing is printed.
TEST(theWidthsOfAlignedColumnsTakePagesOnlyWhenMany) {
    TestHeap test;
    std::vector<long long> numbers(1001, 7);
    runtime::ListParts row = {.elements = numbers.data(), .length = 1000, .room = 1001};
    const auto print = [&] {
        written.clear();
        runtime::caracalPrintAligned(&row, 1, gatherWholeRow, 0, true, true, 0, keepWritten, &test.heap);
        return written.size();
    };
    const int before = test.system.takes;
    const std::size_t numbersOf1000 = print();
    CHECK_EQUAL(test.system.takes, before);
    row.length = 1001;
    CHECK_EQUAL(print(), numbersOf1000 + 3);
    CHECK_EQUAL(test.system.takes, before + 1);
    CHECK_EQUAL(test.system.gives, 1);
    test.system.limit = 0;
    CHECK_EQUAL(print(), std::size_t{0});
    CHECK_EQUAL(test.handlers.outOfMemory.size(), std::size_t{1});
}

// More columns than a summary would show, and more text than one buffer.
TEST(everyColumnOfAWideGridLinesUp) {
    std::string expected = "[\n";
    for (int row = 0; row < 2; ++row) {
        expected += "    [";
        for (int column = 0; column < 3000; ++column) {
            const int width = static_cast<int>(std::to_string(column * 10).size());
            expected += std::format("{}{:>{}}", column == 0 ? "" : ", ", row == 0 ? column : column * 10, width);
        }
        expected += row == 0 ? "],\n" : "]\n";
    }
    CHECK_EQUAL(printed("alignedWide", R"(grid := []
for row in 0 ..< 2 do
    numbers := []
    for i in 0 ..< 3000 do
        numbers.append(if row == 1 then (i * 10) else i)
    grid.append(numbers)
print(grid, aligned = true, all = true)
)"),
                expected + "]\n");
}

// Nothing has said what the list holds yet, so it may be a grid.
TEST(alignedMayComeBeforeTheFirstRow) {
    CHECK_EQUAL(printed("alignedWaiting", R"(table := []
print(table, aligned = true)
table.append([1.5, 10.0])
print(table, aligned = true)
)"),
                R"([]
[
    [1.5, 10.0]
]
)");
}
