#include "test.h"

#include "test_heap.h"

#include "runtime/lists.h"
#include "runtime/runtime.h"

#include <string>
#include <vector>

// A full list's room doubled (docs/design/lists.md): a new block, the elements copied, the old block freed; in a test
// build the new block keeps the place that made the list, or an empty list's own (docs/design/heap.md). `reserve`
// and `shrinkToFit` move it to the block asked for the same way; running out of memory tells the list's note.

namespace {

const runtime::ListNote f64Note = listNote(sizeof(double));

// A list of f64s holding 0, 1, 2 … up to its length, with room for `room`, its block from the test heap as `checked`
// says.
runtime::ListParts partFullList(TestHeap& test, Size length, Size room, bool checked, unsigned int place = 0) {
    const Size bytes = room * sizeof(double);
    void* block = checked ? test.makeChecked(bytes, place) : test.make(bytes);
    auto* elements = static_cast<double*>(block);
    for (Size index = 0; index < length; ++index) {
        elements[index] = static_cast<double>(index);
    }
    return {.elements = block, .length = length, .room = room};
}

runtime::ListParts fullList(TestHeap& test, Size room, bool checked, unsigned int place = 0) {
    return partFullList(test, room, room, checked, place);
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
    runtime::caracalListGrowChecked(&test.heap, &list, &f64Note);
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
        runtime::caracalListGrow(&test.heap, &list, &f64Note);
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
    runtime::caracalListGrowChecked(&test.heap, &empty, &f64Note);
    CHECK_EQUAL(empty.room, Size{runtime::firstListRoomBytes / sizeof(double)});
    CHECK_EQUAL(empty.length, Size{0});
    const std::vector<runtime::LeakCount> live = leaksByPlace(test, 3);
    CHECK_EQUAL(live[2].blocks, Size{1});
    CHECK_EQUAL(live[0].blocks + live[1].blocks, Size{0});
    test.dropChecked(empty.elements, empty.room * sizeof(double));

    runtime::ListParts big = {.elements = runtime::emptyListPlace(0), .length = 0, .room = 0};
    const runtime::ListNote bigNote = listNote(3000);
    runtime::caracalListGrow(&test.heap, &big, &bigNote);
    CHECK_EQUAL(big.room, Size{1});
    test.drop(big.elements, 3000);
}

// A grown list is reported where the list was made, whatever made its newest block (the user's choice,
// docs/design/heap.md).
TEST(aGrownListKeepsThePlaceThatMadeIt) {
    TestHeap test;
    runtime::ListParts list = fullList(test, 8, true, 1);
    test.makeChecked(64, 0);
    runtime::caracalListGrowChecked(&test.heap, &list, &f64Note);
    runtime::caracalListGrowChecked(&test.heap, &list, &f64Note);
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
    runtime::caracalListGrow(&test.heap, &list, &f64Note);
    REQUIRE_EQUAL(test.handlers.outOfMemory.size(), std::size_t{1});
    CHECK_EQUAL(test.handlers.outOfMemory[0], ~Size{0});
    CHECK(test.handlers.outOfMemoryLists[0].list == &f64Note);
    CHECK_EQUAL(test.handlers.outOfMemoryLists[0].elements, Size{1} << 62);
    CHECK(list.elements == before.elements && list.room == before.room);

    runtime::ListParts big = fullList(test, 8, false);
    big.room = Size{1} << 30;
    runtime::caracalListGrow(&test.heap, &big, &f64Note);
    REQUIRE_EQUAL(test.handlers.outOfMemory.size(), std::size_t{2});
    CHECK_EQUAL(test.handlers.outOfMemory[1], (Size{1} << 31) * sizeof(double));
    CHECK_EQUAL(test.handlers.outOfMemoryLists[1].elements, Size{1} << 31);
    CHECK(test.heap.making.list == nullptr);
    CHECK_EQUAL(big.room, Size{1} << 30);
    big.room = 8;
    test.drop(list.elements, 8 * sizeof(double));
    test.drop(big.elements, 8 * sizeof(double));
}

// `reserve` gives room for the total asked for, as much as its block holds: 100 f64s are 800 bytes, a 896-byte block,
// room for 112; then 120 are 960 bytes, a 1024-byte block, 128, never a doubled 224 (the user's choice).
TEST(reserveGivesTheRoomAskedFor) {
    TestHeap test;
    runtime::ListParts list = fullList(test, 8, true);
    runtime::caracalListReserveChecked(&test.heap, &list, 100, &f64Note);
    CHECK_EQUAL(list.room, Size{112});
    CHECK_EQUAL(list.length, Size{8});
    CHECK(holdsItsNumbers(list));
    runtime::caracalListReserveChecked(&test.heap, &list, 120, &f64Note);
    CHECK_EQUAL(list.room, Size{128});
    CHECK(holdsItsNumbers(list));
    const std::vector<runtime::LeakCount> live = leaksByPlace(test, 1);
    CHECK_EQUAL(live[0].blocks, Size{1});
    CHECK_EQUAL(live[0].bytes, Size{128 * sizeof(double)});
    test.dropChecked(list.elements, list.room * sizeof(double));
    CHECK(test.handlers.problems.empty());
}

// Asking for less room than a list has does nothing, on an empty list too.
TEST(reservingLessThanTheRoomDoesNothing) {
    TestHeap test;
    runtime::ListParts list = fullList(test, 16, false);
    void* block = list.elements;
    runtime::caracalListReserve(&test.heap, &list, 10, &f64Note);
    CHECK(list.elements == block);
    CHECK_EQUAL(list.room, Size{16});
    test.drop(list.elements, list.room * sizeof(double));

    runtime::ListParts empty = {.elements = runtime::emptyListPlace(1), .length = 0, .room = 0};
    runtime::caracalListReserveChecked(&test.heap, &empty, 0, &f64Note);
    CHECK(empty.elements == runtime::emptyListPlace(1));
    CHECK_EQUAL(empty.room, Size{0});
}

// An empty list's reserved block is made at the place it holds, as its first grown one is; 10 f64s fill 80 bytes.
TEST(reservingAnEmptyListKeepsItsPlace) {
    TestHeap test;
    runtime::ListParts empty = {.elements = runtime::emptyListPlace(2), .length = 0, .room = 0};
    runtime::caracalListReserveChecked(&test.heap, &empty, 10, &f64Note);
    CHECK_EQUAL(empty.room, Size{10});
    const std::vector<runtime::LeakCount> live = leaksByPlace(test, 3);
    CHECK_EQUAL(live[2].blocks, Size{1});
    test.dropChecked(empty.elements, empty.room * sizeof(double));
}

// A room past what memory holds calls the handler with the list's note and the elements it needed, the list as it was
// and the heap no longer told it is making one.
TEST(reservingTooMuchRunsOutOfMemory) {
    TestHeap test;
    test.system.limit = Size{1} << 20;
    runtime::ListParts list = fullList(test, 8, false);
    const runtime::ListParts before = list;
    runtime::caracalListReserve(&test.heap, &list, Size{1} << 62, &f64Note);
    REQUIRE_EQUAL(test.handlers.outOfMemory.size(), std::size_t{1});
    CHECK_EQUAL(test.handlers.outOfMemory[0], ~Size{0});
    CHECK(test.handlers.outOfMemoryLists[0].list == &f64Note);
    CHECK_EQUAL(test.handlers.outOfMemoryLists[0].elements, Size{1} << 62);
    runtime::caracalListReserve(&test.heap, &list, Size{1} << 30, &f64Note);
    REQUIRE_EQUAL(test.handlers.outOfMemory.size(), std::size_t{2});
    CHECK_EQUAL(test.handlers.outOfMemory[1], (Size{1} << 30) * sizeof(double));
    CHECK_EQUAL(test.handlers.outOfMemoryLists[1].elements, Size{1} << 30);
    CHECK(list.elements == before.elements && list.room == before.room);
    CHECK(test.heap.making.list == nullptr);
    test.drop(list.elements, list.room * sizeof(double));
}

// `shrinkToFit` moves the elements into the smallest block holding them: 10 f64s, 80 bytes, room for 10, made where
// the list was.
TEST(shrinkingFitsTheElements) {
    TestHeap test;
    runtime::ListParts list = partFullList(test, 10, 64, true, 1);
    runtime::caracalListShrinkChecked(&test.heap, &list, &f64Note);
    CHECK_EQUAL(list.room, Size{10});
    CHECK_EQUAL(list.length, Size{10});
    CHECK(holdsItsNumbers(list));
    const std::vector<runtime::LeakCount> live = leaksByPlace(test, 2);
    CHECK_EQUAL(live[1].blocks, Size{1});
    CHECK_EQUAL(live[1].bytes, Size{80});
    void* block = list.elements;
    runtime::caracalListShrinkChecked(&test.heap, &list, &f64Note);
    CHECK(list.elements == block);
    test.dropChecked(list.elements, list.room * sizeof(double));
    CHECK(test.handlers.problems.empty());
}

// An empty list gives its block back, as `[]` has none; a test build's keeps its place for its next block.
TEST(shrinkingAnEmptyListGivesItsBlockBack) {
    TestHeap test;
    runtime::ListParts checked = partFullList(test, 0, 8, true, 3);
    runtime::caracalListShrinkChecked(&test.heap, &checked, &f64Note);
    CHECK_EQUAL(checked.room, Size{0});
    CHECK(checked.elements == runtime::emptyListPlace(3));
    CHECK_EQUAL(leaksByPlace(test, 4)[3].blocks, Size{0});

    runtime::ListParts plain = partFullList(test, 0, 8, false);
    runtime::caracalListShrink(&test.heap, &plain, &f64Note);
    CHECK_EQUAL(plain.room, Size{0});
    CHECK(plain.elements == nullptr);
    runtime::caracalListShrink(&test.heap, &plain, &f64Note);
    CHECK(plain.elements == nullptr);
    CHECK(test.handlers.problems.empty());
}

// `xs.copy()` gives the list in hand a block of its own, its room as a written list of that length has; the list it
// was copied from keeps its own block. A test build's is made at the copy's own place.
TEST(aCopiedListHasItsOwnBlock) {
    TestHeap test;
    const runtime::ListParts first = partFullList(test, 10, 64, true, 1);
    runtime::ListParts copy = first;
    runtime::caracalListCopyChecked(&test.heap, &copy, 2, &f64Note);
    CHECK(copy.elements != first.elements);
    CHECK_EQUAL(copy.length, Size{10});
    CHECK_EQUAL(copy.room, runtime::listRoomFor(10, sizeof(double)));
    CHECK(holdsItsNumbers(copy));
    CHECK(holdsItsNumbers(first));
    const std::vector<runtime::LeakCount> live = leaksByPlace(test, 3);
    CHECK_EQUAL(live[1].blocks, Size{1});
    CHECK_EQUAL(live[2].blocks, Size{1});
    test.dropChecked(copy.elements, copy.room * sizeof(double));
    test.dropChecked(first.elements, first.room * sizeof(double));

    const runtime::ListParts plain = partFullList(test, 3, 8, false);
    runtime::ListParts plainCopy = plain;
    runtime::caracalListCopy(&test.heap, &plainCopy, &f64Note);
    CHECK(plainCopy.elements != plain.elements);
    CHECK_EQUAL(plainCopy.room, Size{8});
    CHECK(holdsItsNumbers(plainCopy));
    test.drop(plainCopy.elements, plainCopy.room * sizeof(double));
    test.drop(plain.elements, plain.room * sizeof(double));
    CHECK(test.handlers.problems.empty());
}

// A copy of a list with no elements has no block, whatever room that one had; a test build's keeps the copy's place.
TEST(aCopyOfAnEmptyListHasNoBlock) {
    TestHeap test;
    const runtime::ListParts checked = partFullList(test, 0, 8, true, 1);
    runtime::ListParts copy = checked;
    runtime::caracalListCopyChecked(&test.heap, &copy, 2, &f64Note);
    CHECK_EQUAL(copy.room, Size{0});
    CHECK(copy.elements == runtime::emptyListPlace(2));
    test.dropChecked(checked.elements, checked.room * sizeof(double));

    const runtime::ListParts plain = partFullList(test, 0, 8, false);
    runtime::ListParts plainCopy = plain;
    runtime::caracalListCopy(&test.heap, &plainCopy, &f64Note);
    CHECK(plainCopy.elements == nullptr);
    CHECK_EQUAL(plainCopy.room, Size{0});
    test.drop(plain.elements, plain.room * sizeof(double));
    CHECK(test.handlers.problems.empty());
}

namespace {

std::string sizeText(double bytes) {
    char text[runtime::sizeTextBytes];
    return {text, runtime::caracalSizeText(bytes, text)};
}

} // namespace

// Sizes in a message: whole bytes below 1000, then one decimal in KB to EB, a KB 1000 bytes; a rounding that reaches
// 1000 goes to the next unit.
TEST(aSizeIsWrittenWithItsUnit) {
    CHECK_EQUAL(sizeText(0), "0 bytes");
    CHECK_EQUAL(sizeText(1), "1 byte");
    CHECK_EQUAL(sizeText(999), "999 bytes");
    CHECK_EQUAL(sizeText(1000), "1.0 KB");
    CHECK_EQUAL(sizeText(1600000000), "1.6 GB");
    CHECK_EQUAL(sizeText(999950), "1.0 MB");
    CHECK_EQUAL(sizeText(73786976294838206464.0), "73.8 EB");
    CHECK_EQUAL(sizeText(2e25), "20000000.0 EB");
}
