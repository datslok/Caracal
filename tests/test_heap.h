#pragma once

#include "test.h"

#include "runtime/allocator.h"
#include "runtime/leak_report.h"

#include <cstdint>
#include <cstring>
#include <map>
#include <new>
#include <string>
#include <utility>
#include <vector>

// A heap on a stand-in for the system, and a leak report's places table, for the allocator's tests
// (allocator_test.cpp, leak_stacks_test.cpp).

using runtime::Size;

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

inline void* fakeTake(void* context, Size bytes, Size alignment) {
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

inline void fakeGive(void* context, void* start, Size bytes) {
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
    std::vector<runtime::ListNeed> outOfMemoryLists;
    std::vector<runtime::HeapProblem> problems;
    std::vector<const void*> problemBlocks;
};

inline void noteOutOfMemory(void* context, Size bytes, const runtime::ListNote* list, Size elements) {
    Handlers& handlers = *static_cast<Handlers*>(context);
    handlers.outOfMemory.push_back(bytes);
    handlers.outOfMemoryLists.push_back({.list = list, .elements = elements});
}

// A list's note as the compiler writes one, for elements of this size.
inline runtime::ListNote listNote(Size elementBytes) {
    return {
        .elementBytes = elementBytes, .type = "f64", .typeLength = 3, .place = "program.car:1:1", .placeLength = 15};
}

inline void noteBroken(void* context, runtime::HeapProblem problem, const void* block, Size) {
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

inline std::string reportText;

inline void writeReport(const char* bytes, unsigned int length) {
    reportText.append(bytes, length);
}
