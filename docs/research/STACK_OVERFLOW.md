# Running out of stack

Research for phase 3's step "running out of stack stops with a message" (ROADMAP.md): how a program in endless recursion can stop with Caracal's run-time error and call stack instead of Windows' bare `0xC00000FD`. Checked Dec 3 2026 against source code and official docs; anything unchecked is marked *(from memory)* or *(unconfirmed)*. One experiment was made locally, on a throwaway program.

## 1. How others do it

| Language | How it notices | What it prints | How it ends |
|---|---|---|---|
| **Rust** | The OS's guard page; on Windows a vectored exception handler with `SetThreadStackGuarantee(0x5000)`, 20 KiB, on every thread ([stack_overflow.rs](https://github.com/rust-lang/rust/blob/master/library/std/src/sys/pal/windows/stack_overflow.rs)); on Unix a SIGSEGV handler on a `sigaltstack`, checking the fault is in the guard page ([handler_signal.rs](https://doc.rust-lang.org/beta/src/std/sys/pal/unix/stack_overflow/handler_signal.rs.html)) | `thread 'main' (id) has overflowed its stack`, then on Unix `fatal runtime error: stack overflow`; no call stack | Windows: hands the exception on, so `0xC00000FD`; Unix: SIGABRT |
| **Go** | A check in every function's prologue, the stack pointer against `stackguard0`, since its stacks grow ([stack.go](https://github.com/golang/go/blob/master/src/runtime/stack.go)); the limit 1,000,000,000 bytes on 64-bit, "decimal … because they look nicer in the stack overflow failure message" ([proc.go](https://github.com/golang/go/blob/master/src/runtime/proc.go)) | `runtime: goroutine stack exceeds 1000000000-byte limit`, `fatal error: stack overflow`, then the innermost 50 and outermost 50 frames, `...N frames elided...` ([traceback.go](https://github.com/golang/go/blob/master/src/runtime/traceback.go)); no folding | Exit code 2 ([panic.go](https://github.com/golang/go/blob/master/src/runtime/panic.go)) |
| **.NET** | The guard page only | `Stack overflow.`, then the stack, printed by a helper thread with its own stack while the overflowed one waits; **repeated cycles folded**: `Repeated N times:` between `-----` lines around one copy ([eepolicy.cpp](https://github.com/dotnet/runtime/blob/main/src/coreclr/vm/eepolicy.cpp)) | A crash, `0xC00000FD` *(unconfirmed)* |
| **Python** | A counter on every call, limit 1,000 ([pycore_ceval.h](https://github.com/python/cpython/blob/main/Include/internal/pycore_ceval.h), [ceval.c](https://github.com/python/cpython/blob/main/Python/ceval.c)); C code's recursion by the stack pointer against a soft limit (3.14 *(unconfirmed)*) | `RecursionError: maximum recursion depth exceeded`; identical lines in a row folded after 3, `[Previous line repeated N more times]` ([traceback.py](https://github.com/python/cpython/blob/main/Lib/traceback.py)) | A catchable error |
| **Julia** | The guard page; Windows: a vectored handler, the stack recorded on a fiber made beforehand ([signals-win.c](https://github.com/JuliaLang/julia/blob/master/src/signals-win.c)); Unix: an 8 MiB `sigaltstack` ([signals-unix.c](https://github.com/JuliaLang/julia/blob/master/src/signals-unix.c)) | `StackOverflowError`; identical frames merged, and above 50 frames repeating cycles, nested ones too, bracketed `╰── repeated N times` ([errorshow.jl](https://github.com/JuliaLang/julia/blob/master/base/errorshow.jl)) | Catchable, with a warning that the program "may be corrupted" ([signal-handling.c](https://github.com/JuliaLang/julia/blob/master/src/signal-handling.c)) |
| **Zig** | Windows: a vectored handler, no stack guarantee, running in what's left ([debug.zig](https://github.com/ziglang/zig/blob/master/lib/std/debug.zig)); POSIX: its handler has no `SA_ONSTACK`, so most likely can't run (a reading of the source, *unconfirmed*) | `Stack overflow (no address available)`, then a stack trace if it fits | Abort |
| **Nim** | Debug builds only: a call-depth counter, limit 2,000 (`-d:nimCallDepthLimit`) ([excpt.nim](https://github.com/nim-lang/Nim/blob/devel/lib/system/excpt.nim)) | The stack, then `Error: call depth limit reached in a debug build (2000 function calls)` | Exit code 1; release builds crash, "Illegal storage access" |
| **Swift, Odin** | Nothing of their own *(unconfirmed)* | — | A crash |

- **rustc, the compiler itself** (not Rust's programs), prints a stack on Unix and finds its cycle tortoise-and-hare style: `### cycle encountered after {offset} frames with period {period}`, `### recursed {cycles} times` ([signal_handler.rs](https://doc.rust-lang.org/nightly/nightly-rustc/src/rustc_driver_impl/signal_handler.rs.html)). A pull request giving Rust's programs a stack on overflow was closed unmerged in Feb 2025: the Unix calls it used aren't safe in a signal handler ([PR 133170](https://github.com/rust-lang/rust/pull/133170)).
- **.NET's folding:** for each start among the first 1,000 frames, the next frame equal to it gives a candidate period; the run extends while `frames[i] == frames[i - period]`; the first start giving two or more repeats wins, unless repeats × period is under 4. The frames before, one copy of the cycle, then the rest are printed. A comment puts it at about 130 ms for 350,000 frames.

## 2. Windows and Linux mechanics

- **The main thread's stack is 1 MB on Windows by default,** reserved in the program's header and set by the linker's `/STACK` (commit 4 KB) ([/STACK](https://learn.microsoft.com/en-us/cpp/build/reference/stack-stack-allocations), [thread stack size](https://learn.microsoft.com/en-us/windows/win32/procthread/thread-stack-size)); on Linux `ulimit -s`, usually 8 MiB *(from memory)*, with a 256-page gap kept below it ([kernel parameters](https://github.com/torvalds/linux/blob/master/Documentation/admin-guide/kernel-parameters.txt)). Reserved, not used: memory is committed as the stack grows.
- **Windows has no alternate stack:** a vectored handler runs on the overflowed thread, in what's left ([vectored exception handling](https://learn.microsoft.com/en-us/windows/win32/debug/vectored-exception-handling)). `SetThreadStackGuarantee` sets how much is "available during any stack overflow exceptions"; it can only grow; the docs give no default for x64 ([docs](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-setthreadstackguarantee)).
- **The guard page isn't put back after an overflow:** a second one ends the process without warning unless `_resetstkoflw` runs, a C library function ([docs](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/resetstkoflw)). A program that stops at once never needs it.
- **Linux:** an overflow is a SIGSEGV, and its handler can run only on a `sigaltstack` with `SA_ONSTACK` ([sigaltstack(2)](https://man7.org/linux/man-pages/man2/sigaltstack.2.html)).
- **Large frames** must touch the guard page in order: LLVM probes frames above `"stack-probe-size"` (4,096 by default), on Windows x64 by calling `__chkstk` ([LangRef](https://llvm.org/docs/LangRef.html)), which a program without a C library provides itself: a runtime object with a frame over 4 KB failed to link, `undefined symbol: __chkstk` (seen Dec 3 2026).

## 3. Measured locally (Dec 3 2026)

A throwaway C program with no C library (clang 23, `-O2`, lld, Windows 11): `down(n)` calling `down(n + 1)` forever, a vectored handler installed at start, walking from the exception's own context (`ContextRecord`) with `RtlLookupFunctionEntry` and `RtlVirtualUnwind`, the walker the stack printer already uses.

| Stack guarantee | Frames walked | Room left in the handler | End |
|---|---|---|---|
| None | 21,473 | about 10.8 KB | The walk finished, then the program crashed |
| 16 KB | 21,303 | about 19 KB | Exit code 101, as asked |
| 64 KB | 20,286 | about 68 KB | Exit code 101 |

- **The walk reaches the stack's start** from the exception's context: about 21,000 frames of 48 bytes in Windows' 1 MB.
- **A guarantee is needed:** without one the handler finished its walk but crashed after it. The guarantee comes out of the same 1 MB, so 64 KB cost about 1,000 frames of depth.

## 4. The options

All use the guard page the OS already has, so a call costs nothing more; they differ in what's printed and where the printing runs. Each costs one handler installed at start, and the printer's walk, which grows with the stack's depth, only after the overflow.

- **A. Caracal's run-time error with its call stack, printed in the guarantee** (Rust's catch, Zig's printing): the handler prints the usual `error at run time:` with the stack from the exception's context, folded by the printer, and exits with 101. A reserved patch the printer must fit in; it already does (`CONTEXT` 1,232 bytes, and small frames).
- **B. The same, printed on a stack made beforehand** (Julia's fiber, .NET's helper thread): the handler switches to a stack of its own before printing. No limit on what the printer may use, at the cost of a stack reserved in every program, and more code.
- **C. A message alone, no call stack** (Rust): the least code, but the stack is what shows which recursion ran away.
- **Folding the stack:** today identical lines in a row fold (`, 21,303 times`); mutual recursion, `even` calling `odd` calling `even`, prints its 50 and 50 lines and leaves the rest out. Folding cycles, as .NET and Julia do, would print the cycle once with its count.
- **Left out: a check on every call** (Go, Python, Nim's debug builds): a cost on every call, which "no hidden costs" rules out, for what the guard page does free. Go pays it because its stacks grow.
