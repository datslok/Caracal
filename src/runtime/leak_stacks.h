#pragma once

/*
 * The leak report's stacks, with the `leakStacks` setting (docs/design/memory.md): each block a checked heap makes
 * keeps the calls that made it, up to leakStackCalls return addresses of the program's own code, and each different
 * stack is stored once, the block keeping its number, so their memory grows with the stacks, not the blocks. The
 * report then gives a line per place and stack (leak_report.cpp).
 */

#include "runtime/allocator.h"
#include "runtime/stack_table.h"

namespace runtime {

// Return addresses kept for a block, Zig's six (docs/research/LEAK_STACKS.md): a capture costs about 43 ns a frame.
inline constexpr unsigned int leakStackCalls = 6;

// One stored stack: the place that made its blocks, and its return addresses, innermost first. One more address than
// is shown is kept, so the report can tell whether the program's calls went further out.
struct LeakStack {
    unsigned int place;
    unsigned int callCount;
    unsigned long long calls[leakStackCalls + 1];
};

// Where the stacks are kept, in pages from the heap's source: this record, then `capacity` slots, each a stack's
// number plus one or 0 for none, found by the stack's hash; then the stacks, up to half as many as the slots, in the
// order they were first seen. Full, it moves to pages twice its size.
struct LeakStackStore {
    Size capacity; // a power of two
    Size count;
    Size bytes;
    Size unused;
};

inline unsigned int* leakStackSlots(LeakStackStore* store) {
    return reinterpret_cast<unsigned int*>(store + 1);
}

inline LeakStack* storedLeakStacks(LeakStackStore* store) {
    return reinterpret_cast<LeakStack*>(leakStackSlots(store) + store->capacity);
}

inline const LeakStack* storedLeakStacks(const LeakStackStore* store) {
    return storedLeakStacks(const_cast<LeakStackStore*>(store));
}

// The number, plus one, of the stack running now, the caller's, stored if new; 0 when the source has no pages for it.
unsigned int leakStackNumber(Heap* heap, unsigned int place);

// Gives the stacks' pages back, for caracalHeapEnd.
void giveLeakStacksBack(Heap* heap);

extern "C" {

// From now on each block the checked heap makes keeps its stack: walked with Windows' calls, and only the addresses
// the program's table names kept. The stacks' memory comes from the heap's page source, when the first is stored.
void caracalHeapTraceStacks(Heap* heap, const StackWalking* walking, const StackTable* table,
                            unsigned long long imageBase);
}

} // namespace runtime
