#include "test.h"

#include "runtime/allocator.h"
#include "runtime/leak_report.h"

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <new>
#include <string>
#include <utility>
#include <vector>

using runtime::Size;

namespace {

// A stand-in for the system: real memory from the test's own heap, every take and give counted, and a limit past
// which it has none.
struct FakeSystem {
    int takes = 0;
    int gives = 0;
    Size bytesHeld = 0;
    Size limit = Size{1} << 40;
    // Each start's size and alignment, which aligned delete needs back.
    std::map<std::uintptr_t, std::pair<Size, Size>> held;
};

void* fakeTake(void* context, Size bytes, Size alignment) {
    FakeSystem& system = *static_cast<FakeSystem*>(context);
    if (system.bytesHeld + bytes > system.limit) {
        return nullptr;
    }
    void* start = ::operator new(bytes, std::align_val_t{alignment});
    std::memset(start, 0, bytes);
    ++system.takes;
    system.bytesHeld += bytes;
    system.held[reinterpret_cast<std::uintptr_t>(start)] = {bytes, alignment};
    return start;
}

void fakeGive(void* context, void* start, Size bytes) {
    FakeSystem& system = *static_cast<FakeSystem*>(context);
    const auto found = system.held.find(reinterpret_cast<std::uintptr_t>(start));
    CHECK(found != system.held.end() && found->second.first == bytes);
    if (found == system.held.end()) {
        return;
    }
    const Size alignment = found->second.second;
    system.held.erase(found);
    ++system.gives;
    system.bytesHeld -= bytes;
    ::operator delete(start, std::align_val_t{alignment});
}

// What the handlers saw: they return, so the heap goes on and the test can look.
struct Handlers {
    std::vector<Size> outOfMemory;
    std::vector<runtime::HeapProblem> problems;
    std::vector<const void*> problemBlocks;
};

void noteOutOfMemory(void* context, Size bytes) {
    static_cast<Handlers*>(context)->outOfMemory.push_back(bytes);
}

void noteBroken(void* context, runtime::HeapProblem problem, const void* block, Size) {
    Handlers& handlers = *static_cast<Handlers*>(context);
    handlers.problems.push_back(problem);
    handlers.problemBlocks.push_back(block);
}

// A heap on a fake system, given back whole when the test ends.
struct TestHeap {
    FakeSystem system;
    Handlers handlers;
    runtime::PageSource pages = {.take = fakeTake, .give = fakeGive, .context = &system};
    runtime::Heap heap = {};

    TestHeap() {
        runtime::caracalHeapStart(&heap, &pages, noteOutOfMemory, noteBroken, &handlers);
    }
    ~TestHeap() {
        runtime::caracalHeapEnd(&heap);
        CHECK_EQUAL(system.bytesHeld, Size{0});
    }
    TestHeap(const TestHeap&) = delete;
    TestHeap& operator=(const TestHeap&) = delete;

    void* make(Size bytes) {
        return runtime::caracalAllocate(&heap, bytes);
    }
    void drop(void* block, Size bytes) {
        runtime::caracalFree(&heap, block, bytes);
    }
    void* makeChecked(Size bytes, unsigned int place = 0) {
        return runtime::caracalAllocateChecked(&heap, bytes, place);
    }
    void dropChecked(void* block, Size bytes) {
        runtime::caracalFreeChecked(&heap, block, bytes);
    }
};

std::uintptr_t address(const void* block) {
    return reinterpret_cast<std::uintptr_t>(block);
}

// How many blocks of this size one chunk holds after its header.
Size blocksAChunk(Size chunkBytes, Size blockBytes) {
    return (chunkBytes - runtime::chunkHeaderBytes) / blockBytes;
}

} // namespace

TEST(blockSizesGoUpInQuarterSteps) {
    CHECK_EQUAL(runtime::caracalBlockBytes(1), Size{16});
    CHECK_EQUAL(runtime::caracalBlockBytes(16), Size{16});
    CHECK_EQUAL(runtime::caracalBlockBytes(17), Size{32});
    CHECK_EQUAL(runtime::caracalBlockBytes(48), Size{48});
    CHECK_EQUAL(runtime::caracalBlockBytes(64), Size{64});
    CHECK_EQUAL(runtime::caracalBlockBytes(65), Size{80});
    CHECK_EQUAL(runtime::caracalBlockBytes(100), Size{112});
    CHECK_EQUAL(runtime::caracalBlockBytes(129), Size{160});
    // A thousand Vec3s of f64s, room for 1024, gets exactly that.
    CHECK_EQUAL(runtime::caracalBlockBytes(1024 * 24), Size{24576});
    CHECK_EQUAL(runtime::caracalBlockBytes(24577), Size{28672});
    CHECK_EQUAL(runtime::caracalBlockBytes(runtime::middleBlocksUpTo), runtime::middleBlocksUpTo);
    CHECK_EQUAL(runtime::caracalBlockBytes(runtime::middleBlocksUpTo + 1), runtime::middleBlocksUpTo + 64 * 1024);
}

// Each size a quarter step above the last, never more than an eighth of the block wasted.
TEST(everySizeWastesAtMostAnEighth) {
    int wrong = 0;
    unsigned int sizes = 0;
    Size last = 0;
    for (Size bytes = 1; bytes <= runtime::middleBlocksUpTo; ++bytes) {
        const Size block = runtime::caracalBlockBytes(bytes);
        wrong += block >= bytes && (bytes <= 64 || (block - bytes) * 5 < block) ? 0 : 1;
        sizes += block != last ? 1 : 0;
        last = block;
    }
    CHECK_EQUAL(wrong, 0);
    CHECK_EQUAL(sizes, runtime::blockClassCount);
}

TEST(blocksStartOnSixteenAndBigOnesOnSixtyFour) {
    TestHeap test;
    int wrong = 0;
    for (Size bytes = 1; bytes <= 3 * runtime::smallBlocksUpTo; bytes += 7) {
        void* block = test.make(bytes);
        const Size alignment = bytes >= runtime::bigBlockAlignmentFrom ? 64 : 16;
        wrong += address(block) % alignment == 0 ? 0 : 1;
    }
    CHECK_EQUAL(wrong, 0);
}

TEST(aFreedBlockIsHandedOutAgain) {
    TestHeap test;
    void* first = test.make(100);
    REQUIRE(first != nullptr);
    test.drop(first, 100);
    CHECK(test.make(100) == first);
}

TEST(blocksMadeInARowSitSideBySide) {
    TestHeap test;
    void* first = test.make(100);
    void* second = test.make(100);
    CHECK_EQUAL(address(second) - address(first), std::uintptr_t{112});
}

TEST(blocksComeFromOneChunkUntilItIsFull) {
    TestHeap test;
    const Size fit = blocksAChunk(runtime::smallChunkBytes, 64);
    std::vector<void*> blocks;
    for (Size made = 0; made < fit; ++made) {
        blocks.push_back(test.make(64));
    }
    CHECK_EQUAL(test.system.takes, 1);
    // Two sizes never share a chunk.
    test.make(80);
    CHECK_EQUAL(test.system.takes, 2);
    test.make(64);
    CHECK_EQUAL(test.system.takes, 3);
    // A block freed in a full chunk waits until the chunk in use is full.
    test.drop(blocks[10], 64);
    for (Size made = 1; made < fit; ++made) {
        CHECK(test.make(64) != blocks[10]);
    }
    CHECK(test.make(64) == blocks[10]);
    CHECK_EQUAL(test.system.takes, 3);
}

// forces := computeForces(ps), a 120 KB list made each step, reuses one middle chunk's memory.
TEST(aMiddleBlockMadeEachStepReusesItsMemory) {
    TestHeap test;
    const Size bytes = 120 * 1024;
    void* first = test.make(bytes);
    test.drop(first, bytes);
    for (int step = 0; step < 1000; ++step) {
        void* forces = test.make(bytes);
        CHECK(forces == first);
        test.drop(forces, bytes);
    }
    CHECK_EQUAL(test.system.takes, 1);
    CHECK_EQUAL(test.system.held.begin()->second.first, runtime::middleChunkBytes);
}

TEST(aBigBlockIsTheSystemsAndGoesBackWhenFreed) {
    TestHeap test;
    // Not a whole number of steps, so it is rounded up, taken and given back the same.
    const Size bytes = 3 * 1024 * 1024 + 100;
    void* block = test.make(bytes);
    CHECK_EQUAL(test.system.takes, 1);
    CHECK_EQUAL(test.system.bytesHeld, Size{3 * 1024 * 1024 + 64 * 1024});
    CHECK_EQUAL(address(block) % 64, std::uintptr_t{0});
    test.drop(block, bytes);
    CHECK_EQUAL(test.system.gives, 1);
    CHECK_EQUAL(test.system.bytesHeld, Size{0});
}

// Free many chunks' worth and only the spares stay.
TEST(emptyChunksGoBackOnceTheSparesAreKept) {
    TestHeap test;
    const Size bytes = runtime::smallBlocksUpTo;
    const Size chunks = 20;
    std::vector<void*> blocks;
    for (Size made = 0; made < chunks * blocksAChunk(runtime::smallChunkBytes, bytes); ++made) {
        blocks.push_back(test.make(bytes));
    }
    CHECK_EQUAL(test.system.takes, static_cast<int>(chunks));
    for (void* block : blocks) {
        test.drop(block, bytes);
    }
    CHECK_EQUAL(test.system.gives, static_cast<int>(chunks - runtime::spareSmallChunks));
    // A spare is used again, by any size, before the system is asked.
    test.make(16);
    test.make(runtime::smallBlocksUpTo);
    CHECK_EQUAL(test.system.takes, static_cast<int>(chunks));
}

TEST(middleChunksKeepTheirOwnSpares) {
    TestHeap test;
    const Size bytes = runtime::middleBlocksUpTo;
    const Size chunks = 6;
    std::vector<void*> blocks;
    for (Size made = 0; made < chunks * blocksAChunk(runtime::middleChunkBytes, bytes); ++made) {
        blocks.push_back(test.make(bytes));
    }
    for (void* block : blocks) {
        test.drop(block, bytes);
    }
    CHECK_EQUAL(test.system.gives, static_cast<int>(chunks - runtime::spareMiddleChunks));
}

TEST(outOfMemoryCallsItsHandler) {
    TestHeap test;
    test.system.limit = runtime::smallChunkBytes;
    CHECK(test.make(100) != nullptr);
    CHECK(test.make(200) == nullptr);
    CHECK_EQUAL(test.handlers.outOfMemory.size(), std::size_t{1});
    CHECK_EQUAL(test.handlers.outOfMemory.at(0), Size{200});
    CHECK(test.make(5 * 1024 * 1024) == nullptr);
    CHECK_EQUAL(test.handlers.outOfMemory.size(), std::size_t{2});
}

TEST(aTestBuildFindsAWrongSize) {
    TestHeap test;
    void* block = test.makeChecked(100);
    test.dropChecked(block, 104);
    REQUIRE(test.handlers.problems.size() == 1);
    CHECK(test.handlers.problems[0] == runtime::HeapProblem::wrongSize);
    CHECK(test.handlers.problemBlocks[0] == block);
}

TEST(aTestBuildFindsADoubleFree) {
    TestHeap test;
    void* block = test.makeChecked(100);
    test.dropChecked(block, 100);
    CHECK(test.handlers.problems.empty());
    test.dropChecked(block, 100);
    REQUIRE(test.handlers.problems.size() == 1);
    CHECK(test.handlers.problems[0] == runtime::HeapProblem::doubleFree);
}

TEST(aTestBuildFindsAFreeOfWhatItNeverMade) {
    TestHeap test;
    auto* block = static_cast<unsigned char*>(test.makeChecked(100));
    test.dropChecked(block + 16, 100);
    REQUIRE(test.handlers.problems.size() == 1);
    CHECK(test.handlers.problems[0] == runtime::HeapProblem::notABlock);
    test.dropChecked(block, 100);
    CHECK_EQUAL(test.handlers.problems.size(), std::size_t{1});
}

TEST(aTestBuildPoisonsAFreedBlock) {
    TestHeap test;
    // Keeps the chunk in use: an empty one is poisoned whole as a spare.
    test.makeChecked(100);
    auto* block = static_cast<unsigned char*>(test.makeChecked(100));
    test.dropChecked(block, 100);
    CHECK_EQUAL(static_cast<int>(block[99]), static_cast<int>(runtime::poisonByte));
}

TEST(aTestBuildFindsAWriteAfterFree) {
    TestHeap test;
    // Keeps the chunk in use, so the freed block waits in its free list.
    test.makeChecked(100);
    auto* block = static_cast<unsigned char*>(test.makeChecked(100));
    test.dropChecked(block, 100);
    block[40] = 7;
    CHECK(test.makeChecked(100) == block);
    REQUIRE(test.handlers.problems.size() == 1);
    CHECK(test.handlers.problems[0] == runtime::HeapProblem::writtenAfterFree);
    CHECK(test.handlers.problemBlocks[0] == block);
}

// The whole block is checked, up to its last byte, even past the size asked.
TEST(aTestBuildFindsAWriteAtAFreedBlocksEnd) {
    TestHeap test;
    test.makeChecked(100);
    auto* block = static_cast<unsigned char*>(test.makeChecked(100));
    test.dropChecked(block, 100);
    block[runtime::caracalBlockBytes(100) - 1] = 7;
    test.makeChecked(100);
    REQUIRE(test.handlers.problems.size() == 1);
    CHECK(test.handlers.problems[0] == runtime::HeapProblem::writtenAfterFree);
}

// A block written after its chunk emptied is found when the spare chunk is used again, by any size.
TEST(aTestBuildFindsAWriteIntoASpareChunk) {
    TestHeap test;
    auto* block = static_cast<unsigned char*>(test.makeChecked(100));
    test.dropChecked(block, 100);
    block[40] = 7;
    test.makeChecked(1000);
    REQUIRE(test.handlers.problems.size() == 1);
    CHECK(test.handlers.problems[0] == runtime::HeapProblem::writtenAfterFree);
}

// Many blocks made and freed in a mixed order: every record found again as its table grows.
TEST(aTestBuildKeepsTrackOfManyBlocks) {
    TestHeap test;
    std::vector<unsigned char*> blocks;
    for (int made = 0; made < 20000; ++made) {
        blocks.push_back(static_cast<unsigned char*>(test.makeChecked(48)));
        blocks.back()[0] = 1;
    }
    for (std::size_t index = 0; index < blocks.size(); index += 2) {
        test.dropChecked(blocks[index], 48);
    }
    for (std::size_t index = 1; index < blocks.size(); index += 2) {
        test.dropChecked(blocks[index], 48);
    }
    CHECK(test.handlers.problems.empty());
}

// The leak report's counts: each live block under the place that made it, freed ones not at all.
TEST(aTestBuildCountsLiveBlocksByPlace) {
    TestHeap test;
    test.makeChecked(48, 0);
    void* freed = test.makeChecked(48, 0);
    test.makeChecked(48, 0);
    test.makeChecked(100, 2);
    test.makeChecked(300000, 2);
    test.dropChecked(freed, 48);
    std::vector<runtime::LeakCount> counts(3, runtime::LeakCount{});
    runtime::caracalCountLeaks(&test.heap, counts.data(), 3);
    CHECK_EQUAL(counts[0].blocks, Size{2});
    CHECK_EQUAL(counts[0].bytes, Size{96});
    CHECK_EQUAL(counts[1].blocks, Size{0});
    CHECK_EQUAL(counts[2].blocks, Size{2});
    CHECK_EQUAL(counts[2].bytes, Size{300100});
}

TEST(aHeapWithNothingMadeCountsNoLeaks) {
    TestHeap test;
    std::vector<runtime::LeakCount> counts(1, runtime::LeakCount{});
    runtime::caracalCountLeaks(&test.heap, counts.data(), 1);
    CHECK_EQUAL(counts[0].blocks, Size{0});
}

namespace {

// A places table laid out as the compiler writes it, its places in the order given.
struct PlacesTable {
    std::vector<unsigned int> words;

    PlacesTable(const std::vector<std::pair<unsigned int, std::string>>& places) {
        std::string texts;
        words = {static_cast<unsigned int>(places.size()), 0};
        for (const auto& [place, text] : places) {
            words.insert(words.end(),
                         {place, static_cast<unsigned int>(texts.size()), static_cast<unsigned int>(text.size())});
            texts += text;
        }
        words[1] = static_cast<unsigned int>(texts.size());
        texts.resize((texts.size() + 3) / 4 * 4);
        const std::size_t start = words.size();
        words.resize(start + texts.size() / 4);
        std::memcpy(words.data() + start, texts.data(), texts.size());
    }
    const runtime::LeakPlaces* table() const {
        return reinterpret_cast<const runtime::LeakPlaces*>(words.data());
    }
};

std::string reportText;

void writeReport(const char* bytes, unsigned int length) {
    reportText.append(bytes, length);
}

} // namespace

// A line per leaking place in the table's order, which is source order, not the places' numbers; one block said
// alone, many with their count and total, numbers grouped by three as the stack's counts are.
TEST(theLeakReportHasALinePerLeakingPlace) {
    TestHeap test;
    for (int made = 0; made < 1000; ++made) {
        test.makeChecked(32, 1);
    }
    test.makeChecked(64, 0);
    void* freed = test.makeChecked(16, 2);
    test.dropChecked(freed, 16);
    const PlacesTable places({{1, "a List[f64] made at sim.car:3:11"},
                              {2, "a List[i64] made at sim.car:5:7"},
                              {0, "a List[bool] made at sim.car:9:1"}});
    reportText.clear();
    CHECK(runtime::caracalReportLeaks(&test.heap, places.table(), writeReport));
    const std::string many =
        "caracal: never freed: 1,000 blocks, 32,000 bytes in all, each a List[f64] made at sim.car:3:11\n";
    const std::string one = "caracal: never freed: 1 block, 64 bytes, a List[bool] made at sim.car:9:1\n";
    CHECK_EQUAL(reportText, many + one);
}

TEST(nothingLeakedPrintsNothing) {
    TestHeap test;
    void* freed = test.makeChecked(16, 0);
    test.dropChecked(freed, 16);
    const PlacesTable places({{0, "a List[f64] made at sim.car:1:7"}});
    reportText.clear();
    CHECK(!runtime::caracalReportLeaks(&test.heap, places.table(), writeReport));
    CHECK_EQUAL(reportText, "");
}

// The counts' memory goes back to the page source once the report is written.
TEST(theLeakReportGivesItsMemoryBack) {
    TestHeap test;
    test.makeChecked(16, 0);
    const Size held = test.system.bytesHeld;
    const int takes = test.system.takes;
    const PlacesTable places({{0, "a List[f64] made at sim.car:1:7"}});
    reportText.clear();
    runtime::caracalReportLeaks(&test.heap, places.table(), writeReport);
    CHECK_EQUAL(test.system.bytesHeld, held);
    CHECK_EQUAL(test.system.takes, takes + 1);
}

TEST(windowsPagesStartOnTheirAlignment) {
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    REQUIRE(ntdll != nullptr);
    runtime::WindowsMemoryCalls calls = {
        .allocateVirtualMemory = reinterpret_cast<decltype(calls.allocateVirtualMemory)>(
            reinterpret_cast<void*>(GetProcAddress(ntdll, "NtAllocateVirtualMemory"))),
        .freeVirtualMemory = reinterpret_cast<decltype(calls.freeVirtualMemory)>(
            reinterpret_cast<void*>(GetProcAddress(ntdll, "NtFreeVirtualMemory"))),
    };
    REQUIRE(calls.allocateVirtualMemory != nullptr && calls.freeVirtualMemory != nullptr);
    // Several held at once, so none is aligned by luck: Windows starts any reservation on 64 KB only.
    constexpr int held = 8;
    for (Size alignment : {runtime::smallChunkBytes, runtime::middleChunkBytes}) {
        std::vector<unsigned char*> starts;
        for (int taken = 0; taken < held; ++taken) {
            starts.push_back(
                static_cast<unsigned char*>(runtime::caracalWindowsTakePages(&calls, alignment, alignment)));
        }
        for (unsigned char* start : starts) {
            REQUIRE(start != nullptr);
            CHECK_EQUAL(address(start) % alignment, std::uintptr_t{0});
            CHECK_EQUAL(static_cast<int>(start[alignment - 1]), 0);
            start[0] = 1;
            start[alignment - 1] = 1;
            runtime::caracalWindowsGivePages(&calls, start, alignment);
            MEMORY_BASIC_INFORMATION state = {};
            REQUIRE(VirtualQuery(start, &state, sizeof state) != 0);
            CHECK_EQUAL(state.State, static_cast<DWORD>(MEM_FREE));
        }
    }
}
