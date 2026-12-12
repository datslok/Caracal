# Our own allocator

Research for phase 4's "Our own allocator on pages from the system" (ROADMAP.md). Already decided ([memory](../design/memory.md)): Caracal divides pages it gets from the system itself, on every system; running out stops the program; a test build's leak report names where each leftover block was made. This file is how others divide the pages. Checked Dec 12 2026 against source and docs; anything unchecked is marked *(from memory)* or *(unconfirmed)*.

## 1. The words

- **Page:** the system's unit, 4 KiB on Windows and Linux on x86-64 ([SYSTEM_INFO][ms-sysinfo], [heap.zig][zig-heap]).
- **Slab** (Zig), **page** (mimalloc): a chunk of 64 KiB divided into slots of one size. In this file, *slab*.
- **Size class:** the slot sizes an allocator offers; a request is rounded up to the next one.
- **Free list:** freed slots linked through their own first word, so a free costs no extra memory.
- **Bump:** handing out a fresh slab's slots in order, one pointer moved up.

## 2. Asking the system for memory

- **Windows:** `NtAllocateVirtualMemory(process, &base, zeroBits, &size, type, protect)`; sizes round up to the page; a committed page is zero and only backed "at the first attempt to read or write"; it can fail with `STATUS_COMMITMENT_LIMIT` ([ntifs][ms-ntalloc]).
- **Reserve and commit:** `MEM_RESERVE` takes addresses only; `MEM_COMMIT` charges "the overall size of memory and the paging files" at once, though physical pages come on first touch ([VirtualAlloc][ms-valloc]). So committing a huge block counts against the system's limit before use.
- **64 KiB starts:** a reservation starts on the allocation granularity, 64 KiB (`dwAllocationGranularity`), a relic of the Alpha ([SYSTEM_INFO][ms-sysinfo], [Old New Thing][ms-64k]). A reservation is released whole or not at all; `MEM_DECOMMIT` gives pages back but keeps the addresses ([VirtualFree][ms-vfree]).
- **Linux:** `mmap(MAP_PRIVATE | MAP_ANONYMOUS)`, zero-filled ([mmap][lx-mmap]); backed on first touch under the default heuristic overcommit *(from memory; the man page implies it)* ([proc_sys_vm][lx-vm]). `munmap` may free part of a mapping.
- **Growing a big block without copying:** Linux's `mremap(MREMAP_MAYMOVE)` moves page tables, not bytes ("a very efficient realloc") ([mremap][lx-mremap], [kernel][lx-mremap-src]). Windows has no such call; Zig grows in place only within pages already given ([PageAllocator.zig][zig-page]).
- **Giving memory back but keeping the addresses:** Linux `MADV_DONTNEED` (zero on next touch, memory freed at once) or `MADV_FREE` (freed only under pressure) ([madvise][lx-madvise]); Windows `MEM_DECOMMIT`, or `MEM_RESET` (Zig shrinks this way).
- **Alignment beyond the page:** Zig maps size + alignment, then frees the ends: `munmap` on Linux; on Windows a placeholder reservation (`MEM_RESERVE_PLACEHOLDER`) whose ends are released, then the middle committed ([PageAllocator.zig][zig-page]).

## 3. Zig's `SmpAllocator`

The default for release builds with threads ([SmpAllocator.zig][zig-smp]).

- **Slabs of 64 KiB,** each aligned to its own size, each serving one size class, filled by bump, then by its free list.
- **13 size classes, powers of two from 8 B to 32 KiB.** Alignment rounds the class up, so a slot is aligned to its own size: a 64-byte slot starts on 64.
- **No header on any block:** Zig's `free` is handed the length by the caller, so the class is computed again from it.
- **Big blocks** (over 32 KiB) go straight to the page allocator, with no records kept.
- **Threads:** 128 slots of state (free-list heads and bump pointers), as many used as there are processors; a thread locks one with `tryLock`, moving to the next if busy. A block freed by another thread joins *that* thread's lists: memory drifts between threads, with no owner tracked.
- **Never gives small slabs back** to the system; big blocks are unmapped on free.
- **Resizing** a small block works only within its class; a big one goes to `mremap`.
- About 200 lines *(counted roughly by the reader, unconfirmed)*.

## 4. mimalloc

Microsoft's allocator, used in production by Bing and others *(from memory)*; read from its report ([TR][mi-tr]) and source, `dev3` 3.7.3 ([repo][mi-repo]).

- **A free list per slab, not per class** ("free list sharding"): blocks used together sit together. Over 25% faster than one list per class on some benchmarks; bump instead of a list was "about 2% worse" ([TR][mi-tr] §2).
- **Three lists a slab:** `free` to take from; `local_free` for this thread's frees, swapped in when `free` runs out, which also gives a regular moment for slow work; `thread_free`, where other threads push with an atomic compare-and-swap, the owner taking the lot with one swap.
- **73 size classes,** exact up to 64 B, then four for every doubling (12.5% steps), at most 1/8 wasted ([config.h][mi-config], [TR][mi-tr]).
- **Sizes:** small up to 10 KiB in 64 KiB slabs, medium up to 80 KiB in 512 KiB ones, bigger in a slab of one block (v3). A free finds its slab without a header: v1 masked the address with a 4 MiB-aligned segment's size; v3 keeps a two-level page map.
- **Gives memory back** 1 s after a slab empties (`purge_delay`), decommitting it ([options.c][mi-options]).
- **Alignment:** every block on 16 bytes from 16 B; a block up to 1 KiB starts on a multiple of its size, so most 64-aligned requests are met at once; others over-allocate ([alloc-aligned.c][mi-aligned]).
- **Checks:** `MI_DEBUG` finds double frees, broken free lists and bad frees; `MI_SECURE` levels add guard pages, encoded lists and zeroing, "usually under 5%" for the basic level; `MI_GUARDED` puts a guard page behind sampled blocks ([README][mi-repo]).
- **Speed:** on a 16-core machine, redis 14% faster than jemalloc; up to 25% more memory in the worst case ([TR][mi-tr] §4).
- **Size:** under 3,500 lines in v1, "about 12k" in v3 ([TR][mi-tr], [README][mi-repo]).

## 5. Odin, Jai and others

- **Odin** uses the system's heap: libc `malloc` on Linux, `HeapAlloc` on Windows, none on freestanding ([heap_allocator_unix.odin][odin-unix], [_windows][odin-win], [_other][odin-other]). Its own heap is a draft, PR #6909, "feoramalloc": per-thread heaps, 2 MiB superpages split into 64 KiB slabs, powers of two to 32 KiB, no headers, lock-free frees from other threads, "much closer to mimalloc" since a 2025 rewrite; 2–3× libc's speed below 63 KiB by its author's measurements ([PR 6909][odin-pr]).
- **Odin's arenas:** `core:mem/virtual`'s arena reserves 1 GiB and commits as it grows, 1 MiB at a time; the runtime's temporary allocator is a 4 MiB arena cleared once a frame with `free_all` ([arena.odin][odin-arena], [temp][odin-temp]).
- **Odin's `context`:** every call passes a hidden pointer holding the current allocator; a block may swap it for its calls ([overview][odin-context]).
- **Jai** *(unconfirmed, secondary sources only)*: a per-frame `Temporary_Storage` bump arena in the context, reset with `reset_temporary_storage()` ([The Way to Jai][jai-book]).
- **snmalloc** sends frees to the owning thread as batched messages, built for one thread making and another freeing; rpmalloc also scales there ([TR][mi-tr] §2.4).

## 6. Catching mistakes: Zig's `SafeAllocator`

Its test and debug allocator, once `GeneralPurposeAllocator`, then `DebugAllocator` ([SafeAllocator.zig][zig-safe]).

- **A footer on every block:** length, alignment, a state (live, freed, …) under a checksum, and two stack traces of 7 frames, where it was made and where freed.
- **Never reuses memory,** so a use after free reads a block nobody else has. Freed bytes are filled with `0x55` and checked later: "write after free".
- **Double free:** the state is already "freed": `double free of …`, with where it was made, first freed and freed again.
- **Leaks:** `deinit()` logs `leaked … allocated at:` with the stack, and returns the count.
- **Costs:** a lock, a checksum and two traces each call; meant for tests.
- **Stacks:** Zig walks with unwind tables where it can, frame pointers otherwise ([debug.zig][zig-debug]). Windows also offers `RtlCaptureStackBackTrace` in ntdll, with a hash per trace, handy to group leaks by place ([RtlCaptureStackBackTrace][ms-rcsbt]). Caracal's stack printer already walks with `RtlVirtualUnwind` ([runtime](../architecture/runtime.md)).

## 7. What Caracal knows that a C allocator doesn't

- **The size at every free:** a list's room is in its handle, a struct's size is its type's; the compiler can hand the size to `free`, as Zig's callers do, so no header and no page map are needed.
- **List rooms double from about 64 bytes** (lists.md), so their sizes are the element's size times a power of two. With an `f64` (8 bytes) or a 32-byte particle that is 64, 128, 256 …, exactly a power-of-two class. With a `Vec3` of `f64`s (24 bytes) it is 48, 96, 192 …: each a quarter-step class (3 × 2^k = 1.5 × 2^(k+1)), but a quarter wasted under powers of two. Every element of 4, 5, 6 or 7 times a power of two bytes fits quarter steps exactly; `reserve` counts and structs behind `shared` are any size.
- **No threads yet:** Caracal has none decided; phase 4's programs have one thread.

## What it leaves Caracal to decide

- **Size classes** (decided Dec 12 2026: quarter steps): powers of two (Zig, feoramalloc: one class per doubling, simple, a list's rooms fit exactly, up to half wasted for other sizes) or four per doubling (mimalloc: at most 1/8 wasted, a table to look up).
- **Finding a block's size at free** (decided Dec 12 2026: handed in): handed in by the compiler (Zig: no header, no lookup) or found from the address (mimalloc: `free(p)` alone, a page map kept).
- **Free lists** (decided Dec 12 2026: one per chunk): one per class (Zig: fewer lists) or one per slab (mimalloc: blocks used together stay together, measured faster).
- **The big-block line** (decided Dec 12 2026: three kinds, a middle kind from 4 MB chunks): blocks above it go straight to the system (Zig 32 KiB, mimalloc about 80 KiB, Odin's draft 1.5 MiB); on Linux they can grow by `mremap` without copying.
- **Giving memory back** (decided Dec 12 2026: once a few chunks are spare, counted; a third way, not in the sources): never for small slabs (Zig) or an empty slab after a delay (mimalloc, 1 s); big blocks are always given back on free.
- **Threads** (open, DESIGN.md): decided with concurrency; the choices are Zig's shared slots, mimalloc's per-thread heaps with atomic remote frees, or snmalloc's messages. Today's choice should leave room for any.
- **Test builds' checks** (decided Dec 12 2026: records plus poison; never reusing left out) beside the leak report: double free, write after free (fill and check), never reusing memory (Zig's `SafeAllocator`).

[jai-book]: https://github.com/Ivo-Balbaert/The_Way_to_Jai/blob/main/book/21_Memory_Allocators_and_Temporary_Storage.md
[lx-madvise]: https://man7.org/linux/man-pages/man2/madvise.2.html
[lx-mmap]: https://man7.org/linux/man-pages/man2/mmap.2.html
[lx-mremap]: https://man7.org/linux/man-pages/man2/mremap.2.html
[lx-mremap-src]: https://github.com/torvalds/linux/blob/master/mm/mremap.c
[lx-vm]: https://man7.org/linux/man-pages/man5/proc_sys_vm.5.html
[mi-aligned]: https://github.com/microsoft/mimalloc/blob/dev3/src/alloc/alloc-aligned.c
[mi-config]: https://github.com/microsoft/mimalloc/blob/dev3/include/mimalloc/config.h
[mi-options]: https://github.com/microsoft/mimalloc/blob/dev3/src/util/options.c
[mi-repo]: https://github.com/microsoft/mimalloc
[mi-tr]: https://www.microsoft.com/en-us/research/uploads/prod/2019/06/mimalloc-tr-v1.pdf
[ms-64k]: https://devblogs.microsoft.com/oldnewthing/20031008-00/?p=42223
[ms-ntalloc]: https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-ntallocatevirtualmemory
[ms-rcsbt]: https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlcapturestackbacktrace
[ms-sysinfo]: https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/ns-sysinfoapi-system_info
[ms-valloc]: https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualalloc
[ms-vfree]: https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualfree
[odin-arena]: https://github.com/odin-lang/Odin/blob/master/core/mem/virtual/arena.odin
[odin-context]: https://odin-lang.org/docs/overview/#implicit-context-system
[odin-other]: https://github.com/odin-lang/Odin/blob/master/base/runtime/heap_allocator_other.odin
[odin-pr]: https://github.com/odin-lang/Odin/pull/6909
[odin-temp]: https://github.com/odin-lang/Odin/blob/master/base/runtime/default_temp_allocator_arena.odin
[odin-unix]: https://github.com/odin-lang/Odin/blob/master/base/runtime/heap_allocator_unix.odin
[odin-win]: https://github.com/odin-lang/Odin/blob/master/base/runtime/heap_allocator_windows.odin
[zig-debug]: https://codeberg.org/ziglang/zig/src/branch/master/lib/std/debug.zig
[zig-heap]: https://codeberg.org/ziglang/zig/src/branch/master/lib/std/heap.zig
[zig-page]: https://codeberg.org/ziglang/zig/src/branch/master/lib/std/heap/PageAllocator.zig
[zig-safe]: https://codeberg.org/ziglang/zig/src/branch/master/lib/std/heap/SafeAllocator.zig
[zig-smp]: https://codeberg.org/ziglang/zig/src/branch/master/lib/std/heap/SmpAllocator.zig
