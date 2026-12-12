#include "test.h"

#include "fake_stack.h"
#include "process_helpers.h"
#include "test_heap.h"

#include "runtime/leak_stacks.h"
#include "runtime/lists.h"

#include <string>
#include <vector>

// The leak report with `leakStacks` (docs/design/heap.md): each block keeps the calls that made it, each stack
// stored once, and the report gives a line per place and stack, the stacks in source order. Made-up stacks walked by
// stand-ins for Windows' calls, named from a hand-made table (fake_stack.h).

namespace {

using fake::returnInto;

// What every block here is: a List[f64] made in grow, at game.car:12:7, the fake table's first frame.
const PlacesTable growPlace({{0, "a List[f64] made at game.car:12:7"}});

// A heap tracing its blocks' stacks, named from the table given.
struct TracingHeap : TestHeap {
    explicit TracingHeap(const std::vector<unsigned int>& table = fake::table) {
        runtime::caracalHeapTraceStacks(&heap, &fake::walking, fake::tableOf(table), fake::imageBase);
    }

    // A block made with this stack, the capturing function's own address first, as a real capture starts.
    void* makeFrom(std::vector<unsigned long long> returnAddresses, Size bytes, unsigned int place = 0) {
        fake::stack = {fake::outsideTheProgram};
        fake::stack.insert(fake::stack.end(), returnAddresses.begin(), returnAddresses.end());
        fake::stack.push_back(fake::outsideTheProgram);
        return makeChecked(bytes, place);
    }

    std::string report(const PlacesTable& places = growPlace) {
        reportText.clear();
        runtime::caracalReportLeaks(&heap, places.table(), writeReport);
        return reportText;
    }
};

// A table of that many functions, each its own frame: f0 at line 1, f1 at line 2 and so on.
std::vector<unsigned int> distinctTable(unsigned int count) {
    std::vector<unsigned int> functionFrames;
    std::vector<fake::Frame> frames;
    for (unsigned int index = 0; index < count; ++index) {
        functionFrames.push_back(index);
        frames.push_back({.name = "f" + std::to_string(index), .line = index + 1, .column = 1});
    }
    return fake::tableWords(functionFrames, frames);
}

} // namespace

// The place's line names the function it is in, then a "called from" line for each call out, as an error's stack;
// frames outside the table, Windows' and the runtime's, are left out.
TEST(aLeakedBlockShowsTheCallsThatMadeIt) {
    TracingHeap test;
    test.makeFrom({returnInto(0), fake::outsideTheProgram, returnInto(1), returnInto(2)}, 64);
    CHECK_EQUAL(test.report(),
                textLines({"caracal: never freed: 1 block, 64 bytes, a List[f64] made at game.car:12:7 in grow",
                           "called from game.car:30:5 in update", "called from game.car:41:1"}));
}

// A list grown from elsewhere keeps the calls that made it, not the ones that grew it (docs/design/heap.md).
TEST(aGrownListKeepsTheCallsThatMadeIt) {
    TracingHeap test;
    void* block = test.makeFrom({returnInto(0), returnInto(1), returnInto(2)}, 64);
    runtime::ListParts list = {.elements = block, .length = 8, .room = 8};
    fake::stack = {fake::outsideTheProgram, returnInto(2), fake::outsideTheProgram};
    const runtime::ListNote note = listNote(8);
    runtime::caracalListGrowChecked(&test.heap, &list, &note);
    CHECK_EQUAL(test.report(),
                textLines({"caracal: never freed: 1 block, 128 bytes, a List[f64] made at game.car:12:7 in grow",
                           "called from game.car:30:5 in update", "called from game.car:41:1"}));
}

// grow inlined into update: one return address, two lines.
TEST(anInlinedCallIsALineOfTheLeakStack) {
    TracingHeap test;
    test.makeFrom({returnInto(4), returnInto(2)}, 64);
    CHECK_EQUAL(test.report(),
                textLines({"caracal: never freed: 1 block, 64 bytes, a List[f64] made at game.car:12:7 in grow",
                           "called from game.car:30:5 in update", "called from game.car:41:1"}));
}

// One place reached two ways: a line for each, in source order (the user's choice), not the order they were made.
TEST(aPlacesStacksAreInSourceOrder) {
    TracingHeap test;
    for (int made = 0; made < 3; ++made) {
        test.makeFrom({returnInto(0), returnInto(2)}, 32);
    }
    test.makeFrom({returnInto(0), returnInto(1), returnInto(2)}, 32);
    test.makeFrom({returnInto(0), returnInto(1), returnInto(2)}, 32);
    CHECK_EQUAL(
        test.report(),
        textLines({"caracal: never freed: 2 blocks, 64 bytes in all, each a List[f64] made at game.car:12:7 in " "grow",
                   "called from game.car:30:5 in update", "called from game.car:41:1",
                   "caracal: never freed: 3 blocks, 96 bytes in all, each a List[f64] made at game.car:12:7 in " "grow",
                   "called from game.car:41:1"}));
}

// Places stay in the table's order, which here is neither their numbers' nor their stacks', each with its own stacks; a
// freed block's stack isn't reported.
TEST(eachPlaceHasItsOwnStacks) {
    TracingHeap test;
    test.makeFrom({returnInto(3), returnInto(2)}, 16, 0);
    test.makeFrom({returnInto(0), returnInto(2)}, 16, 1);
    void* freed = test.makeFrom({returnInto(0), returnInto(1), returnInto(2)}, 16, 1);
    test.dropChecked(freed, 16);
    const PlacesTable places({{1, "a List[f64] made at game.car:12:7"}, {0, "a List[i64] made at game.car:5:12"}});
    CHECK_EQUAL(test.report(places),
                textLines({"caracal: never freed: 1 block, 16 bytes, a List[f64] made at game.car:12:7 in grow",
                           "called from game.car:41:1",
                           "caracal: never freed: 1 block, 16 bytes, a List[i64] made at game.car:5:12 in fib",
                           "called from game.car:41:1"}));
}

// Two return addresses that name the same lines print the same stack: one line, their blocks counted together.
TEST(stacksThatReadAlikeAreOneLine) {
    TracingHeap test;
    test.makeFrom({returnInto(0), returnInto(2)}, 16);
    test.makeFrom({returnInto(0) + 4, returnInto(2) + 8}, 16);
    CHECK_EQUAL(
        test.report(),
        textLines({"caracal: never freed: 2 blocks, 32 bytes in all, each a List[f64] made at game.car:12:7 in " "grow",
                   "called from game.car:41:1"}));
}

// A block keeps leakStackCalls return addresses; when the program's calls go further out, a line says so.
TEST(aLeakStackKeepsItsFirstCalls) {
    const std::vector<unsigned int> table = distinctTable(runtime::leakStackCalls + 2);
    const PlacesTable place({{0, "a List[f64] made at game.car:1:1"}});
    std::vector<unsigned long long> exactly;
    for (unsigned int call = 0; call < runtime::leakStackCalls; ++call) {
        exactly.push_back(returnInto(call));
    }
    std::vector<unsigned long long> deeper = exactly;
    deeper.push_back(returnInto(runtime::leakStackCalls));
    deeper.push_back(returnInto(runtime::leakStackCalls + 1));

    TracingHeap whole(table);
    whole.makeFrom(exactly, 16);
    const std::string kept = whole.report(place);
    CHECK(kept.ends_with("called from game.car:6:1 in f5\n"));

    TracingHeap cut(table);
    cut.makeFrom(deeper, 16);
    CHECK_EQUAL(cut.report(place), kept + "\U00002026 calls further out not kept \U00002026\n");
}

// Each stack is stored once, so the memory a run holds grows with its different stacks, not with its blocks.
TEST(manyBlocksFromOneStackKeepOneStack) {
    auto extraFor = [](int blocks) {
        TestHeap plain;
        TracingHeap tracing;
        for (int made = 0; made < blocks; ++made) {
            plain.makeChecked(16);
            tracing.makeFrom({returnInto(0), returnInto(2)}, 16);
        }
        return tracing.system.bytesHeld - plain.system.bytesHeld;
    };
    CHECK_EQUAL(extraFor(20000), extraFor(10));
}

// The stacks' memory comes from the page source too: none left is the out-of-memory handler's, as for a block.
TEST(noMemoryForAStackIsOutOfMemory) {
    TestHeap test;
    void* first = test.makeChecked(16);
    test.dropChecked(first, 16);
    test.system.limit = test.system.bytesHeld;
    runtime::caracalHeapTraceStacks(&test.heap, &fake::walking, fake::tableOf(fake::table), fake::imageBase);
    fake::stack = {fake::outsideTheProgram, returnInto(0)};
    CHECK(test.makeChecked(16) == nullptr);
    CHECK_EQUAL(test.handlers.outOfMemory.size(), std::size_t{1});
}

// Without the setting, the report ends by saying how to see the stacks.
TEST(aReportWithoutStacksSaysHowToSeeThem) {
    TestHeap test;
    test.makeChecked(64);
    reportText.clear();
    runtime::caracalReportLeaks(&test.heap, growPlace.table(), writeReport);
    CHECK(reportText.ends_with("caracal: run again with --set leakStacks=true to see the calls that made them\n"));
}

TEST(nothingLeakedPrintsNoStacks) {
    TracingHeap test;
    void* freed = test.makeFrom({returnInto(0)}, 16);
    test.dropChecked(freed, 16);
    CHECK_EQUAL(test.report(), "");
}
