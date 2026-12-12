#pragma once

/*
 * The leak report a test build prints when the program ends (docs/design/memory.md): one line per place that made
 * blocks never freed, with their count and bytes, in source order, and with leakStacks a line per place and stack
 * (leak_stacks.h). The compiler writes the places' table (src/lower/heap.cpp), every field 32 bits:
 *
 *   LeakPlaces, then its places in source order, then their texts.
 *
 * A place's text is what follows "each" in the report, the type and where it was made: "a List[f64] made at
 * sim.car:3:11".
 */

#include "runtime/allocator.h"
#include "runtime/stack_table.h"

namespace runtime {

struct LeakPlaces {
    unsigned int placeCount;
    unsigned int textBytes;
};

// One place: its number, as the compiler handed it to caracalAllocateChecked, and its text.
struct LeakPlace {
    unsigned int place;
    unsigned int text;
    unsigned int textLength;
};

inline const LeakPlace* leakPlaceList(const LeakPlaces* places) {
    return reinterpret_cast<const LeakPlace*>(places + 1);
}

inline const char* leakPlaceTexts(const LeakPlaces* places) {
    return reinterpret_cast<const char*>(leakPlaceList(places) + places->placeCount);
}

// What the report's lines start with.
inline constexpr const char* leakLineStart = "caracal: never freed: ";

// The report's last line without the leakStacks setting: how to see the calls that made the blocks.
inline constexpr const char* leakStacksHint =
    "caracal: run again with --set leakStacks=true to see the calls that made them\n";

extern "C" {

// Writes a line for each place whose blocks are still live, in the table's order, then how to see their stacks; or,
// when the heap traces stacks, a line for each place and stack, with the stack's lines (leak_stacks.h). Says whether
// anything leaked. The counts' memory comes from the heap's page source and goes back to it; none left calls its
// out-of-memory handler.
bool caracalReportLeaks(Heap* heap, const LeakPlaces* places, WriteError write);
}

} // namespace runtime
