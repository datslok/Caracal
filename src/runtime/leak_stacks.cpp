#include "runtime/leak_stacks.h"

#include "runtime/stack_lines.h"

// No standard headers here: the target has no C library.

namespace runtime {

namespace {

// The first store's slots: 512 stacks in 64 KB, one chunk's worth of pages.
constexpr Size firstStackSlots = 1024;

constexpr Size roundUp(Size bytes, Size step) {
    return (bytes + step - 1) / step * step;
}

bool sameStack(const LeakStack& first, const LeakStack& second) {
    if (first.place != second.place || first.callCount != second.callCount) {
        return false;
    }
    for (unsigned int call = 0; call < first.callCount; ++call) {
        if (first.calls[call] != second.calls[call]) {
            return false;
        }
    }
    return true;
}

// Fibonacci hashing over the place and the addresses, the high bits folded in, as the slots take the low ones.
Size hashOf(const LeakStack& stack) {
    constexpr Size golden = 0x9E3779B97F4A7C15ull;
    Size hash = (stack.place + Size{1}) * golden;
    for (unsigned int call = 0; call < stack.callCount; ++call) {
        hash = (hash ^ stack.calls[call]) * golden;
    }
    return hash ^ (hash >> 32);
}

// The slot holding this stack's number, or the empty one where it would go.
unsigned int* slotFor(LeakStackStore* store, const LeakStack& stack) {
    unsigned int* slots = leakStackSlots(store);
    const Size mask = store->capacity - 1;
    Size index = hashOf(stack) & mask;
    while (slots[index] != 0 && !sameStack(storedLeakStacks(store)[slots[index] - 1], stack)) {
        index = (index + 1) & mask;
    }
    return &slots[index];
}

LeakStackStore* newStore(Heap* heap, Size capacity) {
    const Size bytes = roundUp(
        sizeof(LeakStackStore) + capacity * sizeof(unsigned int) + capacity / 2 * sizeof(LeakStack), smallChunkBytes);
    auto* store = static_cast<LeakStackStore*>(heap->pages.take(heap->pages.context, bytes, smallChunkBytes));
    if (store != nullptr) {
        store->capacity = capacity;
        store->bytes = bytes;
    }
    return store;
}

// Room for one more stack, the store doubled once its stacks fill half its slots, as linear probing slows past that;
// false when the source has no pages for it.
bool roomForStack(Heap* heap) {
    LeakStackStore* old = heap->tracing.store;
    if (old != nullptr && old->count < old->capacity / 2) {
        return true;
    }
    LeakStackStore* grown = newStore(heap, old == nullptr ? firstStackSlots : old->capacity * 2);
    if (grown == nullptr) {
        return false;
    }
    if (old != nullptr) {
        __builtin_memcpy(storedLeakStacks(grown), storedLeakStacks(old), old->count * sizeof(LeakStack));
        grown->count = old->count;
        for (Size number = 0; number < old->count; ++number) {
            *slotFor(grown, storedLeakStacks(grown)[number]) = static_cast<unsigned int>(number + 1);
        }
        heap->pages.give(heap->pages.context, old, old->bytes);
    }
    heap->tracing.store = grown;
    return true;
}

// The program's own return addresses on the stack, innermost first, past the runtime's and Windows' frames: one more
// than is shown, if there is one. The context is captured here, in the function that stays running while the walk
// reads the frames above it.
LeakStack captured(const StackTracing& tracing, unsigned int place) {
    alignas(contextAlignment) unsigned char context[contextBytes];
    tracing.walking.captureContext(context);
    ReturnAddresses addresses(tracing.walking, context, false);
    LeakStack stack = {.place = place, .callCount = 0, .calls = {}};
    for (unsigned long long address = addresses.next(); address != 0 && stack.callCount <= leakStackCalls;
         address = addresses.next()) {
        if (frameAt(tracing.table, tracing.imageBase, address, false) != noFrame) {
            stack.calls[stack.callCount++] = address;
        }
    }
    return stack;
}

} // namespace

unsigned int leakStackNumber(Heap* heap, unsigned int place) {
    const LeakStack stack = captured(heap->tracing, place);
    if (LeakStackStore* store = heap->tracing.store) {
        if (const unsigned int number = *slotFor(store, stack); number != 0) {
            return number;
        }
    }
    if (!roomForStack(heap)) {
        return 0;
    }
    LeakStackStore* store = heap->tracing.store;
    storedLeakStacks(store)[store->count] = stack;
    ++store->count;
    const auto number = static_cast<unsigned int>(store->count);
    *slotFor(store, stack) = number;
    return number;
}

void giveLeakStacksBack(Heap* heap) {
    if (LeakStackStore* store = heap->tracing.store) {
        heap->pages.give(heap->pages.context, store, store->bytes);
        heap->tracing.store = nullptr;
    }
}

extern "C" void caracalHeapTraceStacks(Heap* heap, const StackWalking* walking, const StackTable* table,
                                       unsigned long long imageBase) {
    heap->tracing.walking = *walking;
    heap->tracing.table = table;
    heap->tracing.imageBase = imageBase;
}

} // namespace runtime
