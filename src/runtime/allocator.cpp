#include "runtime/allocator.h"
#include "runtime/leak_stacks.h"

// How it works: docs/architecture/allocator.md. No standard headers here: the target has no C library.

namespace runtime {

using Byte = unsigned char;
using Address = unsigned long long;

// A chunk's own record, at its start. Offsets, not pointers, so it fits in chunkHeaderBytes.
struct Chunk {
    Byte* freeList;  // the first freed block, each linked to the next through its first word
    Chunk* next;     // in its size's queue, or the spares
    Chunk* previous; // in its size's queue
    Chunk* allNext;  // every chunk the heap holds, for caracalHeapEnd
    Chunk* allPrevious;
    unsigned int untouched; // offset of the first block never handed out
    unsigned int end;       // offset past the last whole block
    unsigned int blockBytes;
    unsigned int inUse;
    unsigned char blockClass;
    bool queued; // in its size's queue: it has room
    bool middle;
};
static_assert(sizeof(Chunk) <= chunkHeaderBytes);

// A test build's record of one block, kept by address in a table that only grows: a block's address keeps its
// record after it is freed, so a second free is told apart from a free of what was never made.
struct BlockRecord {
    const void* block;
    Size bytes;
    unsigned int madeAt; // the place that made it, plus one; 0 once freed
    unsigned int stack;  // its stack's number plus one, 0 for none (leak_stacks.h)
};

struct BlockRecords {
    Size capacity; // a power of two
    Size count;
    Size tableBytes;
    Size unused;
};

namespace {

// The first records table's capacity; it doubles once half full, as linear probing slows past that.
constexpr Size firstRecordCapacity = 2048;

// The size of an address's link to the next free block, at the start of a freed block, never poisoned.
constexpr Size linkBytes = sizeof(Byte*);

constexpr Size roundUp(Size bytes, Size step) {
    return (bytes + step - 1) & ~(step - 1);
}

// 16, 32, 48, 64, then four sizes for every doubling: from 64 to 128 in steps of 16, from 128 to 256 in steps of 32.
unsigned int classOf(Size bytes) {
    if (bytes <= 64) {
        return bytes == 0 ? 0 : static_cast<unsigned int>((bytes + 15) / 16 - 1);
    }
    const Size last = bytes - 1;
    const unsigned int top = 63 - static_cast<unsigned int>(__builtin_clzll(last));
    return 4 + (top - 6) * 4 + static_cast<unsigned int>((last >> (top - 2)) & 3);
}

Size classBytes(unsigned int blockClass) {
    if (blockClass < 4) {
        return (blockClass + 1) * Size{16};
    }
    const unsigned int doubling = (blockClass - 4) / 4;
    const unsigned int quarter = (blockClass - 4) % 4;
    return (Size{64} << doubling) + (quarter + 1) * (Size{16} << doubling);
}

Size chunkBytesFor(bool middle) {
    return middle ? middleChunkBytes : smallChunkBytes;
}

Byte* chunkStart(Chunk* chunk) {
    return reinterpret_cast<Byte*>(chunk);
}

Chunk* chunkOf(const void* block, bool middle) {
    return reinterpret_cast<Chunk*>(reinterpret_cast<Address>(block) & ~(Address{chunkBytesFor(middle)} - 1));
}

Byte* loadLink(const Byte* block) {
    Byte* link;
    __builtin_memcpy(&link, block, linkBytes);
    return link;
}

void storeLink(Byte* block, Byte* link) {
    __builtin_memcpy(block, &link, linkBytes);
}

void fill(Byte* start, Size bytes, Byte value) {
    for (Size index = 0; index < bytes; ++index) {
        start[index] = value;
    }
}

void enqueue(Heap* heap, Chunk* chunk) {
    ChunkQueue& queue = heap->withRoom[chunk->blockClass];
    chunk->next = nullptr;
    chunk->previous = queue.last;
    if (queue.last != nullptr) {
        queue.last->next = chunk;
    } else {
        queue.first = chunk;
    }
    queue.last = chunk;
    chunk->queued = true;
}

void dequeue(Heap* heap, Chunk* chunk) {
    ChunkQueue& queue = heap->withRoom[chunk->blockClass];
    (chunk->previous != nullptr ? chunk->previous->next : queue.first) = chunk->next;
    (chunk->next != nullptr ? chunk->next->previous : queue.last) = chunk->previous;
    chunk->queued = false;
}

void forget(Heap* heap, Chunk* chunk) {
    if (chunk->allPrevious != nullptr) {
        chunk->allPrevious->allNext = chunk->allNext;
    } else {
        heap->allChunks = chunk->allNext;
    }
    if (chunk->allNext != nullptr) {
        chunk->allNext->allPrevious = chunk->allPrevious;
    }
}

void remember(Heap* heap, Chunk* chunk) {
    chunk->allPrevious = nullptr;
    chunk->allNext = heap->allChunks;
    if (heap->allChunks != nullptr) {
        heap->allChunks->allPrevious = chunk;
    }
    heap->allChunks = chunk;
}

void report(Heap* heap, HeapProblem problem, const void* block, Size bytes) {
    heap->broken(heap->handlerContext, problem, block, bytes);
}

// Whether a freed block still holds its poison after the link at its start. Read a word at a time, as a test build
// checks every freed block it hands out again; every block's size is a multiple of a word.
bool poisonKept(const Byte* block, Size blockBytes) {
    constexpr Address poisonWord = 0x0101010101010101ull * poisonByte;
    for (Size offset = linkBytes; offset < blockBytes; offset += sizeof(Address)) {
        Address word;
        __builtin_memcpy(&word, block + offset, sizeof word);
        if (word != poisonWord) {
            return false;
        }
    }
    return true;
}

// Every block a spare chunk ever handed out was poisoned when freed; one changed since is a write after free. Only
// those blocks are read, so the check costs what was used, not the chunk's size.
void checkSpare(Heap* heap, Chunk* chunk) {
    for (Size offset = chunkHeaderBytes; offset < chunk->untouched; offset += chunk->blockBytes) {
        if (!poisonKept(chunkStart(chunk) + offset, chunk->blockBytes)) {
            report(heap, HeapProblem::writtenAfterFree, chunkStart(chunk) + offset, chunk->blockBytes);
            return;
        }
    }
}

void format(Heap* heap, Chunk* chunk, unsigned int blockClass, bool middle) {
    const Size blockBytes = classBytes(blockClass);
    const Size blocks = (chunkBytesFor(middle) - chunkHeaderBytes) / blockBytes;
    chunk->freeList = nullptr;
    chunk->untouched = static_cast<unsigned int>(chunkHeaderBytes);
    chunk->end = static_cast<unsigned int>(chunkHeaderBytes + blocks * blockBytes);
    chunk->blockBytes = static_cast<unsigned int>(blockBytes);
    chunk->inUse = 0;
    chunk->blockClass = static_cast<unsigned char>(blockClass);
    chunk->middle = middle;
    enqueue(heap, chunk);
}

// A chunk for blocks of this class: a spare of its kind if there is one, else one from the system.
template <bool checked>
Chunk* newChunk(Heap* heap, unsigned int blockClass) {
    const bool middle = classBytes(blockClass) > smallBlocksUpTo;
    Chunk*& spares = middle ? heap->spareMiddle : heap->spareSmall;
    Chunk* chunk = spares;
    if (chunk != nullptr) {
        spares = chunk->next;
        --(middle ? heap->spareMiddleCount : heap->spareSmallCount);
        if constexpr (checked) {
            checkSpare(heap, chunk);
        }
    } else {
        const Size bytes = chunkBytesFor(middle);
        chunk = static_cast<Chunk*>(heap->pages.take(heap->pages.context, bytes, bytes));
        if (chunk == nullptr) {
            return nullptr;
        }
        remember(heap, chunk);
    }
    format(heap, chunk, blockClass, middle);
    return chunk;
}

// An empty chunk is kept as a spare of its kind until there are enough, then goes back to the system. A test build's
// freed blocks are poisoned already, which taking the spare again checks.
void retire(Heap* heap, Chunk* chunk) {
    dequeue(heap, chunk);
    unsigned int& spareCount = chunk->middle ? heap->spareMiddleCount : heap->spareSmallCount;
    if (spareCount >= (chunk->middle ? spareMiddleChunks : spareSmallChunks)) {
        forget(heap, chunk);
        heap->pages.give(heap->pages.context, chunk, chunkBytesFor(chunk->middle));
        return;
    }
    Chunk*& spares = chunk->middle ? heap->spareMiddle : heap->spareSmall;
    chunk->next = spares;
    spares = chunk;
    ++spareCount;
}

// The slot for a block's record: its own, or the empty one where it would go.
BlockRecord* recordSlot(BlockRecords* records, const void* block) {
    auto* entries = reinterpret_cast<BlockRecord*>(records + 1);
    const Size mask = records->capacity - 1;
    // Fibonacci hashing: blocks 16 bytes apart spread over the whole table.
    Size index = (reinterpret_cast<Address>(block) >> 4) * 0x9E3779B97F4A7C15ull & mask;
    while (entries[index].block != nullptr && entries[index].block != block) {
        index = (index + 1) & mask;
    }
    return &entries[index];
}

BlockRecords* newRecords(Heap* heap, Size capacity) {
    const Size bytes = roundUp(sizeof(BlockRecords) + capacity * sizeof(BlockRecord), smallChunkBytes);
    auto* records = static_cast<BlockRecords*>(heap->pages.take(heap->pages.context, bytes, smallChunkBytes));
    if (records != nullptr) {
        records->capacity = capacity;
        records->tableBytes = bytes;
    }
    return records;
}

// Makes room for one more record, the table doubled once half full; false when the system has no pages for it.
bool roomForRecord(Heap* heap) {
    BlockRecords* old = heap->records;
    if (old != nullptr && (old->count + 1) * 2 <= old->capacity) {
        return true;
    }
    BlockRecords* grown = newRecords(heap, old == nullptr ? firstRecordCapacity : old->capacity * 2);
    if (grown == nullptr) {
        return false;
    }
    if (old != nullptr) {
        const auto* entries = reinterpret_cast<const BlockRecord*>(old + 1);
        for (Size index = 0; index < old->capacity; ++index) {
            if (entries[index].block != nullptr) {
                *recordSlot(grown, entries[index].block) = entries[index];
            }
        }
        grown->count = old->count;
        heap->pages.give(heap->pages.context, old, old->tableBytes);
    }
    heap->records = grown;
    return true;
}

bool record(Heap* heap, const void* block, Size bytes, unsigned int place, unsigned int stack) {
    if (!roomForRecord(heap)) {
        return false;
    }
    BlockRecord* slot = recordSlot(heap->records, block);
    if (slot->block == nullptr) {
        ++heap->records->count;
    }
    *slot = {.block = block, .bytes = bytes, .madeAt = place + 1, .stack = stack};
    return true;
}

// Whether a block may be freed with this size: made by this heap, live, and the size it was made with. Marks it free.
bool releaseRecord(Heap* heap, const void* block, Size bytes) {
    BlockRecord* slot = heap->records == nullptr ? nullptr : recordSlot(heap->records, block);
    if (slot == nullptr || slot->block == nullptr) {
        report(heap, HeapProblem::notABlock, block, bytes);
        return false;
    }
    if (slot->madeAt == 0) {
        report(heap, HeapProblem::doubleFree, block, bytes);
        return false;
    }
    if (slot->bytes != bytes) {
        report(heap, HeapProblem::wrongSize, block, bytes);
        return false;
    }
    slot->madeAt = 0;
    return true;
}

// The live blocks counted by a number each record holds, its place's or its stack's, 1 to keyCount: counts[key - 1].
template <typename Key>
void countLive(const Heap* heap, LeakCount* counts, unsigned int keyCount, Key keyOf) {
    if (heap->records == nullptr) {
        return;
    }
    const auto* entries = reinterpret_cast<const BlockRecord*>(heap->records + 1);
    for (Size index = 0; index < heap->records->capacity; ++index) {
        const BlockRecord& entry = entries[index];
        const unsigned int key = keyOf(entry);
        if (entry.block == nullptr || entry.madeAt == 0 || key == 0 || key > keyCount) {
            continue;
        }
        LeakCount& count = counts[key - 1];
        ++count.blocks;
        count.bytes += entry.bytes;
    }
}

void* allocateBig(Heap* heap, Size bytes) {
    return heap->pages.take(heap->pages.context, roundUp(bytes, bigBlockStep), bigBlockStep);
}

// The next free block of a chunk with room. A test build follows a link only if it points at a block of this chunk,
// and finds a write after free as a link that doesn't, or a changed byte after it.
template <bool checked>
Byte* takeBlock(Heap* heap, Chunk* chunk) {
    Byte* block = chunk->freeList;
    if (block == nullptr) {
        block = chunkStart(chunk) + chunk->untouched;
        chunk->untouched += chunk->blockBytes;
    } else {
        Byte* next = loadLink(block);
        if constexpr (checked) {
            const Address offset = reinterpret_cast<Address>(next) - reinterpret_cast<Address>(chunkStart(chunk));
            const bool inChunk = next == nullptr || (offset >= chunkHeaderBytes && offset < chunk->end &&
                                                     (offset - chunkHeaderBytes) % chunk->blockBytes == 0);
            if (!inChunk || !poisonKept(block, chunk->blockBytes)) {
                report(heap, HeapProblem::writtenAfterFree, block, chunk->blockBytes);
            }
            if (!inChunk) {
                // The rest of the list can't be trusted: its blocks are lost to this run, which is stopping.
                next = nullptr;
            }
        }
        chunk->freeList = next;
    }
    ++chunk->inUse;
    if (chunk->freeList == nullptr && chunk->untouched == chunk->end) {
        dequeue(heap, chunk);
    }
    return block;
}

// A test build records the block with `place` and the calls being made now, or with the place and stack of the live
// block `like`.
template <bool checked>
void* allocate(Heap* heap, Size bytes, unsigned int place, const void* like = nullptr) {
    unsigned int stack = 0;
    if constexpr (checked) {
        if (!roomForRecord(heap)) {
            heap->outOfMemory(heap->handlerContext, bytes, heap->making.list, heap->making.elements);
            return nullptr;
        }
        if (like != nullptr) {
            const BlockRecord* made = recordSlot(heap->records, like);
            if (made->block == nullptr || made->madeAt == 0) {
                report(heap, HeapProblem::notABlock, like, bytes);
                return nullptr;
            }
            place = made->madeAt - 1;
            stack = made->stack;
        } else if (heap->tracing.walking.captureContext != nullptr) {
            stack = leakStackNumber(heap, place);
            if (stack == 0) {
                heap->outOfMemory(heap->handlerContext, bytes, heap->making.list, heap->making.elements);
                return nullptr;
            }
        }
    }
    void* block = nullptr;
    if (bytes > middleBlocksUpTo) {
        block = allocateBig(heap, bytes);
    } else {
        const unsigned int blockClass = classOf(bytes);
        Chunk* chunk = heap->withRoom[blockClass].first;
        if (chunk == nullptr) {
            chunk = newChunk<checked>(heap, blockClass);
        }
        block = chunk == nullptr ? nullptr : takeBlock<checked>(heap, chunk);
    }
    if (block == nullptr) {
        heap->outOfMemory(heap->handlerContext, bytes, heap->making.list, heap->making.elements);
        return nullptr;
    }
    if constexpr (checked) {
        record(heap, block, bytes, place, stack);
    }
    return block;
}

template <bool checked>
void release(Heap* heap, void* block, Size bytes) {
    if constexpr (checked) {
        if (!releaseRecord(heap, block, bytes)) {
            return;
        }
    }
    if (bytes > middleBlocksUpTo) {
        heap->pages.give(heap->pages.context, block, roundUp(bytes, bigBlockStep));
        return;
    }
    Chunk* chunk = chunkOf(block, classBytes(classOf(bytes)) > smallBlocksUpTo);
    auto* bytesOfBlock = static_cast<Byte*>(block);
    if constexpr (checked) {
        fill(bytesOfBlock, chunk->blockBytes, poisonByte);
    }
    storeLink(bytesOfBlock, chunk->freeList);
    chunk->freeList = bytesOfBlock;
    --chunk->inUse;
    if (!chunk->queued) {
        enqueue(heap, chunk);
    }
    if (chunk->inUse == 0) {
        retire(heap, chunk);
    }
}

} // namespace

extern "C" {

void caracalHeapStart(Heap* heap, const PageSource* pages, OutOfMemory outOfMemory, HeapBroken broken,
                      void* handlerContext) {
    *heap = {};
    heap->pages = *pages;
    heap->outOfMemory = outOfMemory;
    heap->broken = broken;
    heap->handlerContext = handlerContext;
}

Size caracalBlockBytes(Size bytes) {
    return bytes > middleBlocksUpTo ? roundUp(bytes, bigBlockStep) : classBytes(classOf(bytes));
}

void* caracalAllocate(Heap* heap, Size bytes) {
    return allocate<false>(heap, bytes, 0);
}

void caracalFree(Heap* heap, void* block, Size bytes) {
    release<false>(heap, block, bytes);
}

void* caracalAllocateChecked(Heap* heap, Size bytes, unsigned int place) {
    return allocate<true>(heap, bytes, place);
}

void* caracalAllocateCheckedLike(Heap* heap, Size bytes, const void* like) {
    return allocate<true>(heap, bytes, 0, like);
}

unsigned int caracalBlockPlace(const Heap* heap, const void* block) {
    const BlockRecord* made = heap->records == nullptr ? nullptr : recordSlot(heap->records, block);
    return made == nullptr || made->madeAt == 0 ? 0 : made->madeAt - 1;
}

void caracalCountLeaks(const Heap* heap, LeakCount* counts, unsigned int placeCount) {
    countLive(heap, counts, placeCount, [](const BlockRecord& entry) { return entry.madeAt; });
}

void caracalCountLeakStacks(const Heap* heap, LeakCount* counts, unsigned int stackCount) {
    countLive(heap, counts, stackCount, [](const BlockRecord& entry) { return entry.stack; });
}

void caracalFreeChecked(Heap* heap, void* block, Size bytes) {
    release<true>(heap, block, bytes);
}

void caracalHeapEnd(Heap* heap) {
    while (heap->allChunks != nullptr) {
        Chunk* chunk = heap->allChunks;
        forget(heap, chunk);
        heap->pages.give(heap->pages.context, chunk, chunkBytesFor(chunk->middle));
    }
    if (heap->records != nullptr) {
        heap->pages.give(heap->pages.context, heap->records, heap->records->tableBytes);
    }
    giveLeakStacksBack(heap);
    const PageSource pages = heap->pages;
    caracalHeapStart(heap, &pages, heap->outOfMemory, heap->broken, heap->handlerContext);
}
}

} // namespace runtime
