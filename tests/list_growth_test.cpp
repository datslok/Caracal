#include "test.h"

#include "test_heap.h"

#include "runtime/lists.h"
#include "runtime/runtime.h"

#include <vector>

// A full list's room doubled (docs/design/lists.md): a new block, the elements copied, the old block freed; in a test
// build the new block keeps the place that made the list, or an empty list's own (docs/design/heap.md).

namespace {

// A list of f64s holding 0, 1, 2 … up to its room, its block from the test heap as `checked` says.
runtime::ListParts fullList(TestHeap& test, Size room, bool checked, unsigned int place = 0) {
    const Size bytes = room * sizeof(double);
    void* block = checked ? test.makeChecked(bytes, place) : test.make(bytes);
    auto* elements = static_cast<double*>(block);
    for (Size index = 0; index < room; ++index) {
        elements[index] = static_cast<double>(index);
    }
    return {.elements = block, .length = room, .room = room};
}

bool holdsItsNumbers(const runtime::ListParts& list) {
    const auto* elements = static_cast<const double*>(list.elements);
    for (Size index = 0; index < list.length; ++index) {
        if (elements[index] != static_cast<double>(index)) {
            return false;
        }
    }
    return true;
}

std::vector<runtime::LeakCount> leaksByPlace(TestHeap& test, unsigned int placeCount) {
    std::vector<runtime::LeakCount> counts(placeCount, runtime::LeakCount{});
    runtime::caracalCountLeaks(&test.heap, counts.data(), placeCount);
    return counts;
}

} // namespace

// The room doubles, the elements and the length stay; the old block is freed, so only the new one is left.
TEST(aFullListDoublesItsRoom) {
    TestHeap test;
    runtime::ListParts list = fullList(test, 8, true);
    void* old = list.elements;
    runtime::caracalListGrowChecked(&test.heap, &list, sizeof(double));
    CHECK_EQUAL(list.room, Size{16});
    CHECK_EQUAL(list.length, Size{8});
    CHECK(list.elements != old);
    CHECK(holdsItsNumbers(list));
    const std::vector<runtime::LeakCount> live = leaksByPlace(test, 1);
    CHECK_EQUAL(live[0].blocks, Size{1});
    CHECK_EQUAL(live[0].bytes, Size{16 * sizeof(double)});
    test.dropChecked(list.elements, list.room * sizeof(double));
    CHECK(test.handlers.problems.empty());
}

// The plain heap grows a list the same way.
TEST(aPlainHeapGrowsAListToo) {
    TestHeap test;
    runtime::ListParts list = fullList(test, 8, false);
    for (int doubling = 0; doubling < 10; ++doubling) {
        runtime::caracalListGrow(&test.heap, &list, sizeof(double));
    }
    CHECK_EQUAL(list.room, Size{8 << 10});
    CHECK(holdsItsNumbers(list));
    test.drop(list.elements, list.room * sizeof(double));
}

// The room is all the block the heap gives anyway: 3-byte elements in a 64-byte block fit 21, doubled to 42, whose
// 126 bytes get a 128-byte block, room for 42 still.
TEST(aListsRoomFillsItsBlock) {
    CHECK_EQUAL(runtime::listRoomFor(1, 3), Size{21});
    CHECK_EQUAL(runtime::listRoomFor(42, 3), Size{42});
    CHECK_EQUAL(runtime::listRoomFor(9, 8), Size{10});
    CHECK_EQUAL(runtime::listRoomFor(1, 2048), Size{1});
}

// An empty list has no block; its first is one cache line's worth, at least one element, made at the place the list
// holds in its unused pointer.
TEST(anEmptyListGetsItsFirstRoom) {
    TestHeap test;
    runtime::ListParts empty = {.elements = runtime::emptyListPlace(2), .length = 0, .room = 0};
    runtime::caracalListGrowChecked(&test.heap, &empty, sizeof(double));
    CHECK_EQUAL(empty.room, Size{runtime::firstListRoomBytes / sizeof(double)});
    CHECK_EQUAL(empty.length, Size{0});
    const std::vector<runtime::LeakCount> live = leaksByPlace(test, 3);
    CHECK_EQUAL(live[2].blocks, Size{1});
    CHECK_EQUAL(live[0].blocks + live[1].blocks, Size{0});
    test.dropChecked(empty.elements, empty.room * sizeof(double));

    runtime::ListParts big = {.elements = runtime::emptyListPlace(0), .length = 0, .room = 0};
    runtime::caracalListGrow(&test.heap, &big, 3000);
    CHECK_EQUAL(big.room, Size{1});
    test.drop(big.elements, 3000);
}

// A grown list is reported where the list was made, whatever made its newest block (the user's choice,
// docs/design/heap.md).
TEST(aGrownListKeepsThePlaceThatMadeIt) {
    TestHeap test;
    runtime::ListParts list = fullList(test, 8, true, 1);
    test.makeChecked(64, 0);
    runtime::caracalListGrowChecked(&test.heap, &list, sizeof(double));
    runtime::caracalListGrowChecked(&test.heap, &list, sizeof(double));
    const std::vector<runtime::LeakCount> live = leaksByPlace(test, 2);
    CHECK_EQUAL(live[1].blocks, Size{1});
    CHECK_EQUAL(live[1].bytes, Size{32 * sizeof(double)});
    CHECK_EQUAL(live[0].blocks, Size{1});
}

// A room past what memory can hold calls the out-of-memory handler with what was needed, the list left as it was.
TEST(aListTooBigToGrowRunsOutOfMemory) {
    TestHeap test;
    test.system.limit = Size{1} << 20;
    runtime::ListParts list = fullList(test, 8, false);
    list.room = Size{1} << 61;
    list.length = list.room;
    const runtime::ListParts before = list;
    runtime::caracalListGrow(&test.heap, &list, sizeof(double));
    REQUIRE_EQUAL(test.handlers.outOfMemory.size(), std::size_t{1});
    CHECK_EQUAL(test.handlers.outOfMemory[0], ~Size{0});
    CHECK(list.elements == before.elements && list.room == before.room);

    runtime::ListParts big = fullList(test, 8, false);
    big.room = Size{1} << 30;
    runtime::caracalListGrow(&test.heap, &big, sizeof(double));
    REQUIRE_EQUAL(test.handlers.outOfMemory.size(), std::size_t{2});
    CHECK_EQUAL(test.handlers.outOfMemory[1], (Size{1} << 31) * sizeof(double));
    CHECK_EQUAL(big.room, Size{1} << 30);
    big.room = 8;
    test.drop(list.elements, 8 * sizeof(double));
    test.drop(big.elements, 8 * sizeof(double));
}
