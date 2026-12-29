# The allocator

Covers: `src/runtime/allocator.h`, `src/runtime/allocator.cpp`, `src/runtime/leak_report.h`, `src/runtime/leak_report.cpp`, `src/runtime/leak_stacks.h`, `src/runtime/leak_stacks.cpp`, `src/runtime/windows_pages.cpp`, `src/lower/heap.cpp`, `tests/allocator_test.cpp`, `tests/leak_stacks_test.cpp`, `tests/test_heap.h`

How Caracal's own allocator divides the pages it gets from the system, and how a program makes its heap. What was decided and why: [heap.md](../design/heap.md); how others do it: [ALLOCATOR.md](../research/ALLOCATOR.md). Built as machine code once, like the printer ([runtime.md](runtime.md)).

## A program's heap

- **Only a program with lists has one** (`usesLists`, `lower.cpp`): its start fills `caracal.memoryCalls` with ntdll's two calls, read from the import table then, and calls `caracalHeapStart` on `caracal.heap`, the runtime's `Heap` as bytes (GCC and clang lay it out alike). A program without lists imports nothing from ntdll.
- **Checked or plain, as `checkedHeap` says:** each block from `caracalAllocateChecked` or `caracalAllocate`. On for `caracal run` (and `caracal test`, once built), off for `caracal build`, before any `--set` (`driver::defaultSettings`, the user's choice).
- **Its handlers are LLVM code of ours:** `caracal.outOfMemory`, for a list's block, prints "error at run time: out of memory: a List[f64] needed 1.6 GB" from the list's note (its type and place, `Runtime::listNote`, one constant per type and place) and the elements it needed, the size by `caracalSizeText`, then the stack from the call's place, and stops with 101; for any other block, "out of memory: N bytes needed". As the size is worked out in decimals, a program with lists defines `_fltused` (`lower.cpp`). `caracal.heapBroken` names the check that failed as "a bug in Caracal, not in your program".
- **Freed after its list's last use** ([last-uses.md](last-uses.md)), so the leak report finds only the compiler's own bugs; its tests build with `--set freeLists=false`.

## The leak report

- **Each making place gets a number** on first use (`Runtime::allocate`), kept in `leakPlaces`, a map ordered by source position, then by its text ("a List[f64] made at sim.car:3:11"), so a generic function made for two types is two places. Only the checked call takes it.
- **`caracal.leakPlaces`,** written after every body is lowered: the count, then each place's number and text in the map's order, which is source order, then the texts (`leak_report.h`).
- **At the end** (`Runtime::endHeap`), after the script returns: `caracalReportLeaks` counts the live blocks by place (`caracalCountLeaks`), in memory from the page source given back after, and writes a line for each leaking place to standard error, counts grouped by three as the stack's are. The program then exits with 102 if anything leaked (`leakExitCode`), else 0. A run stopped by an error never gets there.
- **Without `leakStacks`** the report ends with how to see the stacks: "run again with --set leakStacks=true" (`leakStacksHint`).
- **A plain heap** has no records, so no report and no table.

## The leak report's stacks

- **`leakStacks` on** (off by default, `lower::Options`), the program's start calls `caracalHeapTraceStacks`, after `caracalHeapStart`, with Windows' walking calls, the stack table and the image's base, which the heap copies into its `StackTracing`. A plain heap ignores the setting.
- **Each checked block's capture** (`leakStackNumber`): `RtlCaptureContext`, then a walk keeping only the addresses the table names (`frameAt`), so the runtime's and Windows' frames take none of the six (`leakStackCalls`); a seventh, if there is one, says the program's calls went further out.
- **Each different stack is stored once** (`LeakStackStore`): slots by hash, open addressing, and the stacks in the order first seen, 64 bytes each, in pages from the source, doubled when half full; the block's record keeps the stack's number. A million blocks from one loop hold one stack, so the memory grows with the stacks.
- **The report** counts the live blocks by stack (`caracalCountLeakStacks`), sorts the leaked ones by their place's position in the table, then line by line through the named frames, file, line, column and name, by heapsort (no C library); stacks that print alike compare equal and make one line. Each line names the function the place is in, then "called from" lines as an error's stack, then "… calls further out not kept …" when cut. Named by the stack printer's own pieces (`stack_lines.h`).

## The calls

- **`caracalAllocate(heap, bytes)` and `caracalFree(heap, block, bytes)`:** the size is handed in at free, so nothing is stored beside a block. `caracalBlockBytes(bytes)` says what a request gets, for a list's room.
- **Everything is in a `Heap`,** passed to each call: tests run many at once, and a heap per thread stays possible.
- **Pages come from a `PageSource`,** two functions and a context: `take(bytes, alignment)` and `give(start, bytes)`. A program's are Windows' (`windows_pages.cpp`, `NtAllocateVirtualMemory` and `NtFreeVirtualMemory` passed in as the stack printer's calls are); the tests' are a fake that counts every call.
- **Two handlers:** out of memory, where a program will stop with a message and its stack, told the bytes and what the heap was told it is making (`Heap::making`: a list's note and the elements it needed, or none); and a test build's problem. Either may return in the tests, and the heap goes on.

## Sizes

- **Quarter steps:** 16, 32, 48, 64, then four sizes for every doubling (80, 96, 112, 128, 160 …), 56 in all up to 512 KB. `classOf` finds a request's size from its top bit and the two below it, with no table.
- **Alignment comes free:** chunks start on their own size, and blocks after a 64-byte header, so every block starts on 16 and one of 256 bytes or more on 64, as big lists' elements need.

## Three kinds of block

| Kind | Sizes | From |
|---|---|---|
| Small | up to 8 KB | 64 KB chunks |
| Middle | 10 KB to 512 KB | 4 MB chunks |
| Big | above 512 KB | the system, one call each, rounded to 64 KB |

- **The lines are an eighth of the chunk** (`smallBlocksUpTo`, `middleBlocksUpTo`, mimalloc's): a chunk holds at least 7 blocks, so at most an eighth of it is lost to blocks that don't fit. Larger blocks beside the header waste half a chunk: a 32 KB one fits once in 64 KB.
- **A chunk serves one size.** Its header holds its free list (freed blocks linked through their first word), the offset of the first block never handed out, and a count in use.
- **Blocks come from one chunk until it is full.** Each size keeps a queue of chunks with room; a full chunk leaves it, and joins its end again when a block is freed, so the chunk in use fills first.
- **A block's chunk is its address rounded down** to the chunk's size; the size handed in says which kind.

## Empty chunks

- **An empty chunk becomes a spare of its kind,** reused by any size of that kind before the system is asked, until 4 small or 2 middle are kept (`spareSmallChunks`, `spareMiddleChunks`); past that it goes back at once. Counted, never timed: runs repeat exactly.
- **Every chunk is in one list,** so `caracalHeapEnd` gives all back, for the tests.

## The test build

`caracalAllocateChecked` and `caracalFreeChecked`, one template with the plain calls, so the checks cost nothing when off. `caracalAllocateCheckedLike` records a new block with the place and stack of a live one: `caracalListGrowChecked`'s new block, and `reserve`'s and `shrinkToFit`'s, so a grown list is reported where it was made; an emptied list keeps its place (`caracalBlockPlace`); an empty list's first block takes the place the list holds in its pointer (`emptyListPlace`).

- **A record per block** in a table by address, open addressing, doubled when half full, its memory straight from the page source. A free finds its record: none is `notABlock`, a freed one `doubleFree`, another size `wrongSize`; the free then does nothing.
- **The place that made it:** the checked call's third argument, kept in the record as one more than the place's number (0 once freed), beside its stack's number plus one (0 without `leakStacks`), two 32-bit words, so the record stays 24 bytes.
- **Poison:** a freed block is filled with `0xDE`, all but its link. Handed out again, it is read a word at a time; a changed word is `writtenAfterFree`. A link pointing outside its chunk is too, and the rest of that list is dropped.
- **A spare is checked when it is taken,** only the blocks it handed out, each already poisoned. The cost grows with what was used, not with the chunk: poisoning whole 4 MB chunks made a 24 KB block's make-and-free 120 µs.
- **Blocks never handed out are not checked,** nor a block of an older size past a reused chunk's new blocks.

## Windows' pages

- **64 KB starts come free:** every reservation starts on Windows' allocation granularity.
- **A 4 MB start:** a plain reservation, kept if it is aligned by luck; else a reservation of 8 MB (reserved only, so nothing is charged against the system's memory), given back, and the aligned 4 MB inside taken. Another thread could take that address between the two calls, so it tries `alignedReserveTries` times.
- **Linux and ClowderOS** come later, as another `PageSource`.

## Speed

Measured with GCC at `-O2`, one thread, a thousand blocks made then freed, a million pairs (BUILDLOG):

| Block | Ours | Test build | Windows' C library `malloc` |
|---|---|---|---|
| 64 bytes | 4 ns | 18 ns | 52 ns |
| 24 KB | 6 ns | 0.97 µs | 112 ns |
| 120 KB | 5 ns | 5.2 µs | 118 ns |

The test build's cost is the block written and read once more, at about 50 GB/s.
