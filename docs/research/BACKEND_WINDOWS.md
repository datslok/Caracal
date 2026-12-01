# From the checked program to a running .exe

A checked program into a Windows .exe through LLVM with no C library, and how `caracal run` starts it; read on Dec 1 2026 for phase 2. Unsourced facts are marked *(from memory)*. Odin and Zig without libc in general: [COMPARE_ODIN_JAI_ZIG.md](COMPARE_ODIN_JAI_ZIG.md).

**[measured]:** a small CRT-free test program (MSYS2's clang made the object), linked with MSYS2's `lld-link` 23.1.3 on this machine.

## The whole path at a glance

| Step | Layer | LLVM's tool for it |
|---|---|---|
| Checked program into IR, one `llvm::Module` | `lower/` | `IRBuilder`, `verifyModule` |
| Optimise (only at `-O1` and up) | `codegen/` | new pass manager: `PassBuilder` |
| IR into a COFF object | `codegen/` | `TargetMachine::addPassesToEmitFile`, legacy pass manager |
| Objects and import libraries into an .exe | `codegen/` | lld's COFF linker |
| Start it, wait, pass on the exit code | `driver/` | Windows' `CreateProcessW` |

## Emitting IR and objects with LLVM's C++ API

### The calls, as LLVM 23 spells them

- **Target:** `TargetRegistry::lookupTarget(triple, error)` then `target->createTargetMachine(triple, cpu, features, options, relocModel, codeModel, CodeGenOptLevel)`; the triple is an `llvm::Triple`, the level `CodeGenOptLevel::None/Less/Default/Aggressive` (-O0 to -O3) [checked, LLVM 23 headers].
- **Module:** `module->setDataLayout(targetMachine->createDataLayout())`, as Carbon does ([codegen.cpp][carbon-codegen]); so does the [Kaleidoscope tutorial](https://llvm.org/docs/tutorial/MyFirstLanguageFrontend/LangImpl08.html).
- **Check:** `llvm::verifyModule(module, &errorStream)` returns true when the IR is broken [checked, `Verifier.h`]. Carbon runs it only when asked, and a failure is a compiler bug (`CARBON_CHECK`), not a user error ([lower.cpp][carbon-lower]).
- **Object file:** `legacy::PassManager pass; targetMachine->addPassesToEmitFile(pass, out, nullptr, CodeGenFileType::ObjectFile); pass.run(module);`. It returns true on *failure*. Carbon keeps the legacy manager "since the new PM does not work with this yet" ([codegen.cpp][carbon-codegen]); LLVM's docs agree: "the backend target-dependent code generation uses the legacy PM", with work under way to move it ([NewPassManager][newpm]).
- **Optimising:** the new pass manager: four analysis managers, `PassBuilder`, `crossRegisterProxies`, then `buildPerModuleDefaultPipeline(OptimizationLevel::O2)` and `run` ([NewPassManager][newpm]); skipped at -O0.
- **Carbon's split:** `lower/` turns one checked file into one `llvm::Module` ([lower.cpp][carbon-lower]), so files can be lowered in parallel and cached; `codegen/` writes an object or assembly, an emit failure being a diagnostic ([codegen.cpp][carbon-codegen]).

### The triple: `x86_64-pc-windows-msvc`

- **msvc vs gnu:** both make COFF; msvc calls the stack probe `__chkstk` and writes CodeView (lld makes a PDB of it), gnu wants `___chkstk_ms` and DWARF ([Zig's stack_probe.zig][zig-probe]). Without a C library either works; msvc matches `lld-link` and Windows' debuggers *(the debuggers from memory)*.

### -O0 against -O2: what it costs

- **Tiny programs:** `llc` took 66 ms at -O0, 67 to 71 at -O2 [measured], nearly all of it loading the 152 MB `libLLVM-23.dll`, which `caracal` pays once.
- **Real programs:** Odin's hello world spent 83 ms of 270 ms (31%) in LLVM with optimisation off: "Even with all optimizations disabled it takes quite a while" ([Odin speed tips][odin-speed]). TPDE, a research back end, is "10-20x faster than the LLVM -O0 back-end" (geometric mean 13.3x on SPEC 2017), x86-64 and AArch64 ELF only ([LLVM Discourse](https://discourse.llvm.org/t/tpde-llvm-10-20x-faster-llvm-o0-back-end/86664)).
- **At -O0 x86 uses FastISel;** GlobalISel is "still 47% slower than FastISel" ([2025 talk](https://www.llvm.org/devmtg/2025-04/slides/technical_talk/engelke_faster.pdf)). An old test: Clang equal to GCC at -O0, about 3x slower at -O2 ([Discourse](https://discourse.llvm.org/t/llvm-compile-speed-significantly-slower-than-gcc-w-test-case/23894)); phase 2 measures its own.

## Windows without the C runtime

### The entry point and linker flags

- **No `main`:** a C program really starts in the C runtime's `mainCRTStartup`, which calls `main`. Without it, `/ENTRY:name` names the start and `/SUBSYSTEM:CONSOLE` makes a console program ([Microsoft: /ENTRY](https://learn.microsoft.com/en-us/cpp/build/reference/entry-entry-point-symbol)).
- **`/NODEFAULTLIB`:** "Remove all default libraries" ([lld's Options.td][lld-options]), so nothing of the C runtime slips in.
- **Odin** defines its own `mainCRTStartup` without the C runtime, returning 0 after cleanup ([entry_windows.odin][odin-entry]). **Zig** exports `wWinMainCRTStartup` and ends with ntdll's `RtlExitUserProcess` ([start.zig](https://raw.githubusercontent.com/ziglang/zig/master/lib/std/start.zig)).
- **Exit with `ExitProcess(code)`,** not by returning: returning only sets the status when no other threads exist ([nullprogram][nullprogram]). `ExitProcess` ends every thread and changes the status "from STILL_ACTIVE to the exit value" ([Microsoft](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-exitprocess)).
- **It works [measured]:** `start` calling `GetStdHandle`, `WriteFile`, `ExitProcess(7)`, linked with `lld-link -nodefaultlib -entry:start -subsystem:console`: a **2,560-byte .exe** importing only `kernel32.dll`, printing `λ = 42`, exit code 7.

### What LLVM's code silently needs

LLVM assumes a few functions exist even in a freestanding program, as GCC does: the environment must "provide `memcpy`, `memmove`, `memset` and `memcmp`" ([GCC](https://gcc.gnu.org/onlinedocs/gcc/Standards.html)). A test module for `x86_64-pc-windows-msvc` left these undefined at -O0 and -O2 alike [measured, `llvm-nm -u`]:

| Symbol | Asked for by | What it is |
|---|---|---|
| `__chkstk` | a stack frame over one page (an 8 KB local array) | Touches each 4 KB page in order so Windows grows the stack ([Zig][zig-probe]); special calling convention, so assembly |
| `_fltused` | any floating-point code | A plain integer the MS C runtime looks for; "define `int _fltused = 0;`" ([llvm-dev](https://lists.llvm.org/pipermail/llvm-dev/2019-July/133655.html)) |
| `memcpy`, `memset` | `llvm.memcpy`/`llvm.memset`, struct copies, zeroing | Ordinary functions, written so the optimiser doesn't turn their loop into a call to themselves ([nullprogram][nullprogram]) |
| `__udivti3` | dividing 128-bit integers | One of compiler-rt's integer helpers (`divti3`, `modti3`, …) |
| `pow` | `llvm.pow` and other maths intrinsics | The maths library: `sin`, `exp`, … become calls |

- **Zig** builds its own compiler-rt from Zig source: integer and float helpers, maths, and without libc `memcpy`, `memset`, `memmove`, `memcmp`, stack probes and `_fltused` ([compiler_rt.zig](https://raw.githubusercontent.com/ziglang/zig/master/lib/compiler_rt.zig)).
- **Odin** keeps an assembly file defining `__chkstk`, `_tls_index` and `_fltused` ([procs_windows_amd64.asm](https://raw.githubusercontent.com/odin-lang/Odin/master/base/runtime/procs_windows_amd64.asm)).
- **LLVM's compiler-rt** is an MSYS2 package (`mingw-w64-ucrt-x86_64-compiler-rt` 23.1.3), **not installed** here [checked]. Part of the LLVM project; whether rule 12 covers it is the user's call.
- **Avoiding probes:** an attribute can turn off `__chkstk` per function *(from memory: `"no-stack-arg-probe"`)*, but a big frame can then jump past the guard page and crash.

### Printing: kernel32 or ntdll

- **kernel32's `GetStdHandle` + `WriteFile`:** documented for applications ([WriteFile](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-writefile)), used by C runtimes and Odin; forwards through kernelbase to ntdll, a DLL every process loads anyway *(from memory)*.
- **ntdll's `NtWriteFile`:** one call above the system call, documented only in the driver kit with ntdll as a location ([NtWriteFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-ntwritefile)); status codes instead of `GetLastError`. Zig: "if kernel32 wraps ntdll functionality, Zig std lib should prefer NtDll directly", for drivers and odd loaders; done in 0.16 ([#1840][zig-1840]).
- **The cost, from Zig's own thread:** "feature creep, under-documentation, untested/untestable functionality"; Windows has no stable system-call numbers, so ntdll is the floor ([#1840][zig-1840]).

### Greek letters on the console

- **`WriteFile` with UTF-8 bytes** works when output goes to a file or pipe: the test's `λ` arrived as the bytes `ce bb` [measured].
- **On a console** the bytes are read in the console's code page, by default "the system's OEM code page" ([WriteConsole][writeconsole]). Two fixes:
  - **`SetConsoleOutputCP(65001)`, then `WriteFile`:** "UTF-8 is supported fully on the standard output stream with the WriteConsole and WriteFile methods" ([Microsoft][classic-vt]). The code page belongs to the console, shared with the shell, so it is put back at exit, as Odin does ([entry_windows.odin][odin-entry]). A crash skips the restore *(from memory)*.
  - **`WriteConsoleW` (UTF-16) on a console, `WriteFile` otherwise:** Microsoft's advice for output that can be redirected; check with `GetConsoleMode` ([WriteConsole][writeconsole]), and "use UTF-16 for maximum compatibility" ([Microsoft][classic-vt]). A UTF-16 conversion per print; nothing global changes.

## Linking

### lld is in MSYS2, as a program and as a library

- **Installed [checked]:** `mingw-w64-ucrt-x86_64-lld` 23.1.3: `/ucrt64/bin/lld-link.exe` (5.7 MB, loads `libLLVM-23.dll`), static `liblldCOFF.a` (3.6 MB) and `liblldCommon.a` (0.5 MB), headers in `/ucrt64/include/lld/Common/`.
- **Production quality:** "LLD can emit PDBs that are at parity with those generated by link.exe"; used for Firefox and Chromium ([lld Windows support][lld-win]).
- **As a library:** "You can embed LLD in your program … call the linker's main function, `lld::lldMain`" ([lld.llvm.org][lld-home]). In LLVM 23 the caller declares its drivers with `LLD_HAS_DRIVER(coff)` and passes `{lld::WinLink, &lld::coff::link}`; `lldMain` is "safe for re-entry, supports crash recovery" and returns `canRunAgain`, false when a crash may have corrupted memory [checked, `Driver.h`]. It "is guaranteed to return as long as you do not pass corrupted or malicious object files" ([NewLLD](https://lld.llvm.org/NewLLD.html)). lld reads its inputs from files, so objects go to disk either way *(from memory)*.

### Link speed

| Linking the test program [measured] | Time |
|---|---|
| `lld-link.exe` run as a program, whole run | 69 to 78 ms |
| `lld-link --version` alone (starting the program) | 65 ms |
| lld's own total (`-time`) | 10 ms |

So **about 60 of 70 ms is starting a process**; in-process, about 10 ms. On big programs lld is "more than twice as fast as the GNU gold linker", e.g. Clang with debug info in 5.3 s against GNU ld's 104 s ([lld.llvm.org][lld-home], Linux numbers). Odin's hello world spent 37% of its build in Microsoft's linker ([Odin speed tips][odin-speed]).

### Import libraries without the Windows SDK

Calling `WriteFile` in `kernel32.dll` needs an import library naming it:

- **MinGW's `/ucrt64/lib/libkernel32.a`** (1.4 MB) and `libntdll.a` (1.9 MB) exist [checked]. Ready-made, but outside code under rule 12.
- **`llvm-dlltool`** turns a `.def` list into a `.lib`: three names gave a 1,716-byte `kernel32.lib` that linked [measured]. A second program to run.
- **In-process: `llvm::object::writeImportLibrary(dllName, path, exports, machine, mingw)`** in `COFFImportFile.h` [checked], fed `COFFShortExport` entries built from a list of names. All LLVM, no files shipped.
- **Zig** parses MinGW's `.def` files itself and writes each `.lib`, cached by version, target and file ([mingw.zig](https://raw.githubusercontent.com/ziglang/zig/master/src/libs/mingw.zig)).

## Determinism (rule 9)

- **Objects:** LLVM's COFF writer stamps the time only when `IncrementalLinkerCompatible`, false by default in the API (`MCWinCOFFObjectWriter.h`) [checked]. Clang's driver sets it for msvc: two compiles differed in the stamp's bytes; with `-mno-incremental-linker-compatible` they matched [measured].
- **Executables:** lld takes the time from `/timestamp:` or `/Brepro`, whichever is last, then `SOURCE_DATE_EPOCH`, else `time(nullptr)` ([Driver.cpp](https://raw.githubusercontent.com/llvm/llvm-project/main/lld/COFF/Driver.cpp)). `/Brepro` writes "a hash of the executable as the PE header timestamp" ([Options.td][lld-options]).
- **Checked [measured]:** five links with `-Brepro` gave one identical SHA-256; two without it, a second apart, differed. `objdump` reads the field as "a reproducible build file hash, not a timestamp".
- **Still to watch:** paths written into debug info and PDBs, and the order modules reach the linker; both are ours to keep fixed.

## `caracal run`

| | Where the .exe goes | Exit code | Afterwards |
|---|---|---|---|
| **Go** | A temporary folder under `GOTMPDIR` | "not the exit status of the compiled binary"; no debug info, "to reduce build time" | Deleted *(from memory)* ([go command](https://pkg.go.dev/cmd/go)) |
| **Odin** | Its output path (`-out`) | Passed on (`gb_exit`) | Deleted unless `-keep-executable`; outlives a Ctrl-C "so its executable can be removed" ([main.cpp][odin-main]) |
| **Zig** | Its cache, `.zig-cache/o/<hash>/` ([Hashimoto](https://mitchellh.com/zig/build-internals)) | Passed on *(from memory)* | Kept; an unchanged program isn't rebuilt *(from memory)* |

- **Starting it:** Odin: `CreateProcessW`, `WaitForSingleObject(pi.hProcess, INFINITE)`, `GetExitCodeProcess` ([main.cpp][odin-main]). The child inherits the console; no output copying.
- **Children of the child:** a job object with `JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE` ends its processes "when the last handle to the job is closed" ([Microsoft](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-jobobject_basic_limit_information)): if `caracal` dies, nothing it started lives on (rule 11).
- **A timeout:** `WaitForSingleObject` takes milliseconds instead of `INFINITE`; a game runs for hours, so a timeout suits a setting (Claude's runs, tests) more than a default.
- **Windows' catch:** a running .exe can't be deleted or overwritten *(from memory)*, so a fixed temporary name breaks two runs at once; a name per program (a hash) does not.

## Printing numbers without libc

- **Integers:** divide by 10 into a 20-byte buffer from the end; a few lines. C++'s `std::to_chars` is libstdc++: the compiler may use it, the generated program can't.
- **Floats, shortest round trip:** print the fewest digits that read back to the same number (`0.1`, not `0.1000000000000000055`). Four algorithms:

| Algorithm | Tables for `double` | Used by |
|---|---|---|
| **Grisu3** with Dragon4 fallback | Small *(from memory)* | Rust's `core`: Grisu first, "falls back to Dragon if necessary" ([flt2dec](https://doc.rust-lang.org/src/core/num/flt2dec/mod.rs.html)) |
| **Ryu** (Adams, 2018) | 10,688 B full, 816 B small (Zig's counts) | Zig's `std.fmt` ([float.zig](https://raw.githubusercontent.com/ziglang/zig/master/lib/std/fmt/float.zig)); Go until recently ([Go's ftoaryu.go](https://go.googlesource.com/go/+/32275013645aa3d5dc0fa9f2ed529bc201b79759/src/strconv/ftoaryu.go)) |
| **Schubfach** (Giulietti) | About Ryu's *(from memory)* | Java's `Double.toString`, merged June 2022 ([OpenJDK](https://mail.openjdk.org/pipermail/core-libs-dev/2022-June/091007.html)); Steele: "clearly an improvement over Ryu" |
| **Dragonbox** (Jeon, from Schubfach) | 9,904 B full, 584 B compact (about 20% slower) | {fmt}, hence C++'s `std::format` *(the last from memory)*; "defeats or is on par with" Ryu and Schubfach ([dragonbox](https://github.com/jk-jeon/dragonbox)); Go's newest `strconv` says "Use the Dragonbox algorithm" (release not checked) |

- **Speed:** Ryu about 4x Grisu3 (27.5 against 99.0 for 64-bit, [ryu](https://github.com/ulfjack/ryu)). **Correctness is the hard part:** ours can be tested against the compiler's `std::to_chars` on millions of values.

## Debug info, later

- **The pieces exist:** CodeView from LLVM on the msvc triple, PDBs from lld ([lld][lld-win]), whose build id then comes from the PDB's content hash, so `/Brepro` holds.
- **The cost:** Odin's builds "20-80% longer" ([Odin speed tips][odin-speed]); `go run` leaves it out; Odin's users call it the weak spot ([COMPARE_ODIN_JAI_ZIG.md](COMPARE_ODIN_JAI_ZIG.md)).

## What this means for Caracal

- **Linker: lld as a library or as a program?**
  - *Library:* about 10 ms instead of 70 per link [measured]; nothing to find on `PATH`; 4 MB of static libraries. Cons: after an lld crash `caracal` may not link again (`canRunAgain`); a linker bug takes the compiler down.
  - *Program:* crashes isolated; but 60 ms of start-up every run, and it must be found.
  - **Recommend the library** behind one `codegen/` function, so falling back is small. Cost grows with the program, not with start-ups.
- **Runtime pieces (`__chkstk`, `_fltused`, `memcpy`, `memset`, `__udivti3`, maths):**
  - *Our own, generated by the compiler* (IR for `memcpy`, module assembly for `__chkstk`, a global `_fltused`): Zig's and Odin's way, no outside code. Cons: ours to write and test.
  - *LLVM's compiler-rt from MSYS2:* complete and tested; an extra package.
  - **Recommend our own,** the first four now; 128-bit division and maths when Caracal has them.
- **Import libraries:**
  - *In-process `writeImportLibrary` from a list of names in our source:* all LLVM, tiny, cached. **Recommended.**
  - *MinGW's `libkernel32.a`:* ready-made, but outside code.
  - *`llvm-dlltool`:* a second program to run.
- **kernel32 or ntdll:** **recommend kernel32 for now,** documented and stable, all calls in one standard-library file so a later switch touches one place. ntdll buys little for console programs.
- **UTF-8 on the console:** **recommend `WriteConsoleW` on a console and `WriteFile` elsewhere**: Microsoft's advice, no shared state to restore. The code-page switch is simpler but changes the user's console.
- **Float printing:** **recommend Dragonbox's or Schubfach's method** for `print(x)`; Ryu's tables are slightly larger and newer work builds on Schubfach. `fib.car` prints only integers, so this waits.
- **Determinism:** never set incremental-linker compatibility; always pass `/Brepro`. A test links twice and compares hashes.
- **Triple:** msvc, for PDBs later.

### Design questions for the user

- **kernel32 or ntdll** for the standard library's Windows calls.
- **lld as a library inside `caracal`, or `lld-link.exe` run as a program.**
- **Where `caracal run` puts its .exe:** a temporary folder, deleted (Go, Odin); a cache keyed by hash, kept (Zig); or beside the source.
- **`caracal run`'s exit code:** the program's (Odin) or its own (Go).
- **`caracal run`'s timeout:** a setting, off by default, or always on.
- **Runtime helpers:** written by us (Zig, Odin), or LLVM's compiler-rt allowed under rule 12.
- **Import libraries:** generated in-process from our own list, or MinGW's `libkernel32.a` allowed.
- **Console output:** `WriteConsoleW` when on a console, or switching the console to UTF-8.
- **The default optimisation level of `caracal run`:** -O0 for compile speed, or -O2 since Caracal "runs like C++".

[carbon-codegen]: https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/toolchain/codegen/codegen.cpp
[carbon-lower]: https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/toolchain/lower/lower.cpp
[odin-main]: https://raw.githubusercontent.com/odin-lang/Odin/master/src/main.cpp
[odin-entry]: https://raw.githubusercontent.com/odin-lang/Odin/master/base/runtime/entry_windows.odin
[odin-speed]: https://jakubtomsu.github.io/posts/odin_comp_speed
[nullprogram]: https://nullprogram.com/blog/2023/02/15/
[writeconsole]: https://learn.microsoft.com/en-us/windows/console/writeconsole
[classic-vt]: https://learn.microsoft.com/en-us/windows/console/classic-vs-vt
[lld-options]: https://raw.githubusercontent.com/llvm/llvm-project/main/lld/COFF/Options.td
[zig-probe]: https://raw.githubusercontent.com/ziglang/zig/master/lib/compiler_rt/stack_probe.zig
[zig-1840]: https://github.com/ziglang/zig/issues/1840
[newpm]: https://llvm.org/docs/NewPassManager.html
[lld-win]: https://lld.llvm.org/windows_support.html
[lld-home]: https://lld.llvm.org/
