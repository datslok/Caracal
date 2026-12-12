# Where a leaked block was made

Research for phase 4's leak report (ROADMAP.md). Already decided ([memory](../design/memory.md)): `caracal run` and `caracal test` use the checked heap, whose report names each block never freed with a short call stack. This file is how others record where a block was made, and what it costs on Windows. Checked Dec 12 2026 against source and docs; anything unchecked is marked *(unconfirmed)* or *(from memory)*.

## 1. How others do it

| Who | What a block records | How it's captured | When |
|---|---|---|---|
| **Zig** `DebugAllocator` (0.14) | 6 return addresses, beside the slot in its slab page; a big block's in a hash map | `std.debug.captureStackTrace`; on Windows x64 `RtlLookupFunctionEntry` and `RtlVirtualUnwind`, the unwind tables; elsewhere a frame-pointer walk | Debug builds only: `default_stack_trace_frames` is 0 in every other mode ([debug_allocator.zig][zig-debug], [debug.zig][zig-trace]) |
| **AddressSanitizer** | Up to 30 frames for each make and free (`malloc_context_size`) | The "fast frame-pointer-based unwinder" by default on malloc and free (`fast_unwind_on_malloc`), which needs `-fno-omit-frame-pointer` ([common flags][asan-common], [ASan flags][asan-flags], [sanitizer_stacktrace.cpp][asan-stack]) | Sanitizer builds |
| **Odin** `Tracking_Allocator` | One `Source_Code_Location`: the caller's file and line, no stack | Passed in by the compiler, `loc := #caller_location` ([tracking_allocator.odin][odin-track]) | When the program uses it |

- **Zig says what it costs:** "these features require the allocator to be quite slow and wasteful", over 100 bytes of extra memory for a 1-byte allocation ([debug_allocator.zig][zig-debug]). It gives no timing.
- **Stacks are deduplicated** by ASan's StackDepot, Valgrind, heaptrack and Windows' own `gflags +ust`, a block keeping only an id *(from memory)*. This saves memory, not the time a capture takes.

## 2. What capturing costs on Windows, measured

A throwaway C++ program (Dec 12 2026, Windows 11, `-O2`, GCC and Clang alike) captured 7 return addresses a million times, 12 calls deep:

| Way | Per capture |
|---|---|
| `RtlCaptureStackBackTrace` | 320 ns |
| `RtlCaptureContext`, then `RtlLookupFunctionEntry` and `RtlVirtualUnwind` per frame (what our stack printer does) | 300–315 ns |
| Walking saved frame pointers, `-fno-omit-frame-pointer` | crashed, with GCC and Clang |

- **About 43 ns a frame,** the table lookup and unwind of each frame.
- **No frame-pointer chain on Windows x64:** the frame pointer there is set to a point inside the frame for the unwind tables, not to the saved one, so following `[rbp]` leaves the stack *(the reason from memory; the crash measured)*. ASan's fast way isn't open to us without a calling convention of our own.
- **Against a checked block's make and free** ([allocator.md](../architecture/allocator.md)): 18 ns for 64 bytes becomes about 320 ns, 18 times as slow; a 24 KB list's 0.97 µs becomes about 1.3 µs. A program making a million small lists a second would spend 0.3 s of each second capturing, under `caracal run` only.

## 3. The options

- **"Stack always": a short stack for every checked block (Zig's way, decided first, Dec 12 2026):** about 300 ns on each make, in checked runs only. The report always holds the stack.
- **"Line first": the line, the stack when asked (Odin's way, then Zig's; the user's choice, Dec 12 2026):** the compiler hands the allocator the line making the block (`sim.car:14:5`), stored as a 32-bit number, nearly free. The report names the line and says how to get the stack: a setting turns on the stack capture for that run.
- **Left out: a call record pushed on every call (Nim), so a capture is a copy:** it would slow every call in a checked run, not only those that make blocks.
- **Left out for now: rerunning by itself to capture only the leaked blocks' stacks.** Runs repeat exactly (rule 9), so the n-th block could be found again; but a program reading input or the clock wouldn't, and the run takes twice as long.

[zig-debug]: https://github.com/ziglang/zig/blob/0.14.0/lib/std/heap/debug_allocator.zig
[zig-trace]: https://github.com/ziglang/zig/blob/0.14.0/lib/std/debug.zig
[asan-common]: https://github.com/google/sanitizers/wiki/SanitizerCommonFlags
[asan-flags]: https://github.com/google/sanitizers/wiki/AddressSanitizerFlags
[asan-stack]: https://github.com/llvm/llvm-project/blob/main/compiler-rt/lib/sanitizer_common/sanitizer_stacktrace.cpp
[odin-track]: https://github.com/odin-lang/Odin/blob/master/core/mem/tracking_allocator.odin
