#include "runtime/leak_report.h"

#include "runtime/leak_stacks.h"
#include "runtime/stack_lines.h"
#include "runtime/write_text.h"

// No standard headers here: the target has no C library.

namespace runtime {

namespace {

void writeLiteral(WriteError write, const char* text) {
    unsigned int length = 0;
    while (text[length] != '\0') {
        ++length;
    }
    write(text, length);
}

void writeCount(WriteError write, Size count) {
    char digits[groupedDigitsMost];
    write(digits, static_cast<unsigned int>(writeGroupedDigits(count, digits)));
}

// "1 block, 64 bytes, a List[bool] made at …", or "1,000 blocks, 32,000 bytes in all, each a List[f64] made at …",
// without the line's end.
void writeLineStart(WriteError write, const LeakCount& count, const char* text, unsigned int textLength) {
    writeLiteral(write, leakLineStart);
    writeCount(write, count.blocks);
    const bool many = count.blocks > 1;
    writeLiteral(write, many ? " blocks, " : " block, ");
    writeCount(write, count.bytes);
    writeLiteral(write, many ? " bytes in all, each " : " bytes, ");
    write(text, textLength);
}

Size roundUp(Size bytes, Size step) {
    return (bytes + step - 1) / step * step;
}

// Memory for the report's own use, from the heap's page source and given back to it; none left calls the heap's
// out-of-memory handler. The page source gives zeroed pages, so every count starts at nothing.
class Scratch {
public:
    Scratch(Heap* heap, Size bytes) : heap(heap), bytes(roundUp(bytes, smallChunkBytes)) {
        start = static_cast<unsigned char*>(heap->pages.take(heap->pages.context, this->bytes, smallChunkBytes));
        if (start == nullptr) {
            heap->outOfMemory(heap->handlerContext, this->bytes, nullptr, 0);
        }
    }
    ~Scratch() {
        if (start != nullptr) {
            heap->pages.give(heap->pages.context, start, bytes);
        }
    }
    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;

    // The next `count` items of the type, or null without memory; items of 16 bytes or more first.
    template <typename Item>
    Item* take(Size count) {
        if (start == nullptr) {
            return nullptr;
        }
        auto* items = reinterpret_cast<Item*>(start + used);
        used += count * sizeof(Item);
        return items;
    }

private:
    Heap* heap;
    Size bytes;
    unsigned char* start = nullptr;
    Size used = 0;
};

bool reportPlaces(Heap* heap, const LeakPlaces* places, WriteError write) {
    Scratch scratch(heap, places->placeCount * sizeof(LeakCount));
    auto* counts = scratch.take<LeakCount>(places->placeCount);
    if (counts == nullptr) {
        return false;
    }
    caracalCountLeaks(heap, counts, places->placeCount);
    bool leaked = false;
    for (unsigned int index = 0; index < places->placeCount; ++index) {
        const LeakPlace& place = leakPlaceList(places)[index];
        if (counts[place.place].blocks == 0) {
            continue;
        }
        leaked = true;
        writeLineStart(write, counts[place.place], leakPlaceTexts(places) + place.text, place.textLength);
        writeLiteral(write, "\n");
    }
    if (leaked) {
        writeLiteral(write, leakStacksHint);
    }
    return leaked;
}

// A stored stack's addresses for StackLines: those shown, not the one kept to tell whether calls went further out.
class StoredCalls {
public:
    explicit StoredCalls(const LeakStack& stack) : stack(stack) {}

    unsigned long long next() {
        const unsigned int shown = stack.callCount < leakStackCalls ? stack.callCount : leakStackCalls;
        return index < shown ? stack.calls[index++] : 0;
    }
    bool wasFault() const {
        return false;
    }

private:
    const LeakStack& stack;
    unsigned int index = 0;
};

bool callsCut(const LeakStack& stack) {
    return stack.callCount > leakStackCalls;
}

int compareNumbers(unsigned long long first, unsigned long long second) {
    return first < second ? -1 : (first > second ? 1 : 0);
}

int compareTexts(const StackTable* table, unsigned int first, unsigned int firstLength, unsigned int second,
                 unsigned int secondLength) {
    const char* texts = stackTexts(table);
    for (unsigned int index = 0; index < firstLength && index < secondLength; ++index) {
        const auto a = static_cast<unsigned char>(texts[first + index]);
        const auto b = static_cast<unsigned char>(texts[second + index]);
        if (a != b) {
            return a < b ? -1 : 1;
        }
    }
    return compareNumbers(firstLength, secondLength);
}

// Source order: by file, line, column, then the function's name.
int compareFrames(const StackTable* table, unsigned int first, unsigned int second) {
    const StackFrame& a = stackFrames(table)[first];
    const StackFrame& b = stackFrames(table)[second];
    if (const int files = compareTexts(table, a.file, a.fileLength, b.file, b.fileLength); files != 0) {
        return files;
    }
    if (a.line != b.line) {
        return compareNumbers(a.line, b.line);
    }
    if (a.column != b.column) {
        return compareNumbers(a.column, b.column);
    }
    return compareTexts(table, a.name, a.nameLength, b.name, b.nameLength);
}

// The report's stacks: in the places' order, then a place's stacks in source order line by line (the user's choice,
// docs/design/heap.md). Stacks that print alike compare equal, so they make one line.
class StackOrder {
public:
    StackOrder(const LeakStackStore* store, const StackTracing& tracing, const unsigned int* placeOrder)
        : stacks(storedLeakStacks(store)), table(tracing.table), imageBase(tracing.imageBase), placeOrder(placeOrder) {}

    int compare(unsigned int first, unsigned int second) const {
        const LeakStack& a = stacks[first];
        const LeakStack& b = stacks[second];
        if (placeOrder[a.place] != placeOrder[b.place]) {
            return compareNumbers(placeOrder[a.place], placeOrder[b.place]);
        }
        StackLines<StoredCalls> linesA(table, imageBase, StoredCalls(a));
        StackLines<StoredCalls> linesB(table, imageBase, StoredCalls(b));
        for (;;) {
            const unsigned int frameA = linesA.next();
            const unsigned int frameB = linesB.next();
            if (frameA == noFrame || frameB == noFrame) {
                if (frameA != frameB) {
                    return frameA == noFrame ? -1 : 1;
                }
                return compareNumbers(callsCut(a), callsCut(b));
            }
            if (const int frames = compareFrames(table, frameA, frameB); frames != 0) {
                return frames;
            }
        }
    }

private:
    const LeakStack* stacks;
    const StackTable* table;
    unsigned long long imageBase;
    const unsigned int* placeOrder;
};

// Heapsort, in place: no C library's qsort here, and its time n log n whatever the order.
void siftDown(unsigned int* items, Size root, Size count, const StackOrder& order) {
    for (Size child = 2 * root + 1; child < count; child = 2 * root + 1) {
        if (child + 1 < count && order.compare(items[child], items[child + 1]) < 0) {
            ++child;
        }
        if (order.compare(items[root], items[child]) >= 0) {
            return;
        }
        const unsigned int held = items[root];
        items[root] = items[child];
        items[child] = held;
        root = child;
    }
}

void sortStacks(unsigned int* items, Size count, const StackOrder& order) {
    for (Size root = count / 2; root > 0; --root) {
        siftDown(items, root - 1, count, order);
    }
    for (Size end = count; end > 1; --end) {
        const unsigned int largest = items[0];
        items[0] = items[end - 1];
        items[end - 1] = largest;
        siftDown(items, 0, end - 1, order);
    }
}

// The place's line, named with the function it is in, then a "called from" line for each call out.
void writeStack(WriteError write, const LeakCount& count, const LeakPlace& place, const LeakPlaces* places,
                const LeakStack& stack, const StackTracing& tracing) {
    ErrorText out(write);
    writeLineStart(write, count, leakPlaceTexts(places) + place.text, place.textLength);
    StackLines<StoredCalls> lines(tracing.table, tracing.imageBase, StoredCalls(stack));
    if (const unsigned int frame = lines.next(); frame != noFrame) {
        out.functionName(tracing.table, frame);
    }
    out.literal("\n");
    for (unsigned int frame = lines.next(); frame != noFrame; frame = lines.next()) {
        out.literal("called from ");
        out.frame(tracing.table, frame);
        out.literal("\n");
    }
    if (callsCut(stack)) {
        out.literal("\U00002026 calls further out not kept \U00002026\n");
    }
}

bool reportStacks(Heap* heap, const LeakPlaces* places, WriteError write) {
    const LeakStackStore* store = heap->tracing.store;
    if (store == nullptr) {
        return false;
    }
    const auto stackCount = static_cast<unsigned int>(store->count);
    Scratch scratch(heap, stackCount * (sizeof(LeakCount) + sizeof(unsigned int)) +
                              places->placeCount * (sizeof(unsigned int) + sizeof(LeakPlace*)));
    auto* counts = scratch.take<LeakCount>(stackCount);
    auto* placeOf = scratch.take<const LeakPlace*>(places->placeCount);
    auto* leaked = scratch.take<unsigned int>(stackCount);
    auto* placeOrder = scratch.take<unsigned int>(places->placeCount);
    if (counts == nullptr) {
        return false;
    }
    for (unsigned int index = 0; index < places->placeCount; ++index) {
        const LeakPlace& place = leakPlaceList(places)[index];
        placeOrder[place.place] = index;
        placeOf[place.place] = &place;
    }
    caracalCountLeakStacks(heap, counts, stackCount);
    Size leakedCount = 0;
    for (unsigned int number = 0; number < stackCount; ++number) {
        if (counts[number].blocks > 0 && storedLeakStacks(store)[number].place < places->placeCount) {
            leaked[leakedCount++] = number;
        }
    }
    const StackOrder order(store, heap->tracing, placeOrder);
    sortStacks(leaked, leakedCount, order);
    for (Size first = 0; first < leakedCount;) {
        LeakCount total = counts[leaked[first]];
        Size next = first + 1;
        for (; next < leakedCount && order.compare(leaked[first], leaked[next]) == 0; ++next) {
            total.blocks += counts[leaked[next]].blocks;
            total.bytes += counts[leaked[next]].bytes;
        }
        const LeakStack& stack = storedLeakStacks(store)[leaked[first]];
        writeStack(write, total, *placeOf[stack.place], places, stack, heap->tracing);
        first = next;
    }
    return leakedCount > 0;
}

} // namespace

extern "C" bool caracalReportLeaks(Heap* heap, const LeakPlaces* places, WriteError write) {
    if (places->placeCount == 0) {
        return false;
    }
    if (heap->tracing.walking.captureContext != nullptr) {
        return reportStacks(heap, places, write);
    }
    return reportPlaces(heap, places, write);
}

} // namespace runtime
