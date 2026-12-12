#pragma once

/*
 * Caracal's own allocator (docs/design/heap.md, docs/architecture/allocator.md): it asks the system only for chunks
 * of pages and divides them itself. Blocks come in three kinds: small ones from 64 KB chunks, middle ones from 4 MB
 * chunks, big ones each from the system. A block's size is handed in when it is freed, so nothing is stored beside
 * it. Everything a heap needs is in its Heap, passed to every call, so tests can run many at once.
 */

#include "runtime/stack_table.h"

namespace runtime {

using Size = decltype(sizeof(0));

// A chunk is divided into blocks of one size; small and middle blocks come from chunks of these sizes, each starting
// on a multiple of its own size, so a block's chunk is its address rounded down.
inline constexpr Size smallChunkBytes = Size{64} * 1024;
inline constexpr Size middleChunkBytes = Size{4} * 1024 * 1024;

// The largest block of each chunked kind: an eighth of its chunk, so at most an eighth of a chunk is ever lost to
// blocks that don't fit (mimalloc's line). Larger blocks are big: each one the system's.
inline constexpr Size smallBlocksUpTo = smallChunkBytes / 8;
inline constexpr Size middleBlocksUpTo = middleChunkBytes / 8;

// A big block's size is rounded up to this, Windows' allocation granularity: a reservation takes this much anyway.
inline constexpr Size bigBlockStep = Size{64} * 1024;

// Empty chunks kept for reuse before more go back to the system, counted, never timed (docs/design/heap.md).
inline constexpr unsigned int spareSmallChunks = 4;
inline constexpr unsigned int spareMiddleChunks = 2;

// The chunk's own record at its start: blocks begin after it, on a multiple of 64.
inline constexpr Size chunkHeaderBytes = 64;

// Every block starts on a multiple of 16; one of bigBlockAlignmentFrom bytes or more on a multiple of 64, as big
// lists' elements must (docs/design/lists.md).
inline constexpr Size smallestBlock = 16;
inline constexpr Size bigBlockAlignmentFrom = 256;

// Block sizes go up in quarter steps, four for every doubling, after 16, 32, 48 and 64 (docs/design/heap.md):
// 80, 96, 112, 128, 160 ... up to middleBlocksUpTo.
inline constexpr unsigned int blockClassCount = 56;

// What a test build fills a freed block with, checked when the block is handed out again.
inline constexpr unsigned char poisonByte = 0xDE;

// Where a heap gets its pages: from the system in a program, from a test's own memory in the tests. Take gives at least
// `bytes`, zeroed, readable and writable, starting on a multiple of `alignment` (a power of two, at least 64 KB), or
// null when there is none left; give hands back exactly what one take gave.
struct PageSource {
    void* (*take)(void* context, Size bytes, Size alignment);
    void (*give)(void* context, void* start, Size bytes);
    void* context;
};

// What a test build's checks found: each a bug in Caracal, never in the user's program, since ownership frees every
// block once, with its own size.
enum class HeapProblem : unsigned char {
    wrongSize,        // freed with another size than it was made with
    doubleFree,       // freed when already free
    notABlock,        // freed, but never handed out by this heap
    writtenAfterFree, // its poison changed while it was free
};

// What a list's call tells the heap it is making, for the out-of-memory message (docs/design/heap.md): its element's
// size, its type's name and the call's place, as "program.car:3:5". The compiler writes one for each call.
struct ListNote {
    Size elementBytes;
    const char* type;
    unsigned int typeLength;
    const char* place;
    unsigned int placeLength;
};

// The list a heap is making a block for, if any, and the room it needs, in elements.
struct ListNeed {
    const ListNote* list;
    Size elements;
};

// Called when the system has no more pages: a program stops there with a message and its stack; if it returns,
// caracalAllocate returns null. `list` and `elements` are what the heap was told it is making, `list` null if not a
// list's block; apart, as Windows passes a 16-byte struct by pointer.
using OutOfMemory = void (*)(void* context, Size bytes, const ListNote* list, Size elements);

// Called when a test build's check fails: a program stops there. If it returns, a free does nothing more and an
// allocation goes on.
using HeapBroken = void (*)(void* context, HeapProblem problem, const void* block, Size bytes);

struct Chunk;
struct BlockRecords;
struct LeakStackStore;

// A test build's stacks, with the leakStacks setting (src/runtime/leak_stacks.h): Windows' calls to walk them, the
// program's table to keep only its own code's addresses, and where they are stored, null before the first. Off while
// walking.captureContext is null.
struct StackTracing {
    StackWalking walking;
    const StackTable* table;
    unsigned long long imageBase;
    LeakStackStore* store;
};

// The blocks one place made and never freed, for the leak report.
struct LeakCount {
    Size blocks;
    Size bytes;
};

// The chunks with room for one block size, in the order they are used: blocks come from the first until it is full.
struct ChunkQueue {
    Chunk* first;
    Chunk* last;
};

struct Heap {
    PageSource pages;
    OutOfMemory outOfMemory;
    HeapBroken broken;
    void* handlerContext;
    // Set by a list's call while it asks for a block, so running out of memory can name the list.
    ListNeed making;
    ChunkQueue withRoom[blockClassCount];
    // Every chunk it holds, spares too, so caracalHeapEnd can give them all back.
    Chunk* allChunks;
    Chunk* spareSmall;
    Chunk* spareMiddle;
    unsigned int spareSmallCount;
    unsigned int spareMiddleCount;
    // A test build's record of every block it handed out, or null before the first.
    BlockRecords* records;
    StackTracing tracing;
};

extern "C" {

// A heap ready for its first block, taking pages from the source and calling the handlers given.
void caracalHeapStart(Heap* heap, const PageSource* pages, OutOfMemory outOfMemory, HeapBroken broken,
                      void* handlerContext);

// The size of the block a request for `bytes` gets: the next quarter step, or for a big block the next bigBlockStep.
Size caracalBlockBytes(Size bytes);

// A block of at least `bytes`, never zero of them; its contents are whatever was there.
void* caracalAllocate(Heap* heap, Size bytes);

// Gives back a block, with the size it was asked for with.
void caracalFree(Heap* heap, void* block, Size bytes);

// The same in a test build: each block recorded with the place that made it, a number the compiler hands in, its
// size checked when freed, a freed block poisoned and the poison checked when it is handed out again
// (docs/design/heap.md).
void* caracalAllocateChecked(Heap* heap, Size bytes, unsigned int place);
// A test build's block recorded as the live block `like` was, its place and stack: a grown list's new block is
// reported where the list was made (the user's choice, docs/design/heap.md).
void* caracalAllocateCheckedLike(Heap* heap, Size bytes, const void* like);
void caracalFreeChecked(Heap* heap, void* block, Size bytes);

// The place a test build's live block was made at, so a list freed while it lives keeps its place.
unsigned int caracalBlockPlace(const Heap* heap, const void* block);

// A test build's blocks still live, counted by the place that made them: counts[place] for each place below
// placeCount, which the caller zeroes first. Bytes are those asked for.
void caracalCountLeaks(const Heap* heap, LeakCount* counts, unsigned int placeCount);

// The same by the stack that made them, with leakStacks: counts[stack] for each stack below stackCount.
void caracalCountLeakStacks(const Heap* heap, LeakCount* counts, unsigned int stackCount);

// Gives every chunk back to the system: the spares, and those still holding blocks, which the heap's owner has
// stopped using. For the tests; a program's pages go back when it ends.
void caracalHeapEnd(Heap* heap);
}

// Windows' calls for memory, passed in by the program as the stack printer's are (src/lower/windows_calls.cpp):
// NtAllocateVirtualMemory and NtFreeVirtualMemory, from ntdll (docs/research/ALLOCATOR.md).
struct WindowsMemoryCalls {
    long (*allocateVirtualMemory)(void* process, void** base, unsigned long long zeroBits, Size* bytes,
                                  unsigned int allocationType, unsigned int protect);
    long (*freeVirtualMemory)(void* process, void** base, Size* bytes, unsigned int freeType);
};

// Tries at aligning a reservation by hand before giving up: another thread may take the address between two calls.
inline constexpr unsigned int alignedReserveTries = 8;

extern "C" {

// A PageSource's take and give on Windows' calls, the context a WindowsMemoryCalls.
void* caracalWindowsTakePages(void* calls, Size bytes, Size alignment);
void caracalWindowsGivePages(void* calls, void* start, Size bytes);
}

} // namespace runtime
