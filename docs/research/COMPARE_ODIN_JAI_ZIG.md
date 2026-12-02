# Odin, Jai and Zig compared

Researched Dec 1 2026: the three languages nearest Caracal's game and systems jobs, what their users and designers say went wrong, and what it means for Caracal. Facts without a source are marked *(from memory)*.

**A note on Jai:** no public compiler, no official docs, a closed beta since about 2020. Everything here comes from the community wiki, an unofficial primer, a community book and users' write-ups: second-hand.

## At a glance

| | Odin | Jai | Zig |
|---|---|---|---|
| **Memory** | Manual, allocators held in an implicit `context` | Manual, allocators in a `context`, a per-frame temporary store | Manual, every allocating function takes an allocator argument |
| **Errors** | Several return values, `or_return` | Several return values | Error unions, `try`, `errdefer` |
| **Generics** | `$T` parameters, `where` clauses | `$T`, `#run`, code inserted at compile time | `comptime`: types are values while compiling |
| **Struct of arrays** | Built in: `#soa` | Was built in, now done by metaprogramming | A library type, `MultiArrayList` |
| **Back end** | LLVM only (own one planned) | Own x64 back end plus LLVM | Own x86_64 back end for Debug, LLVM for release |
| **Without libc** | Raw Linux system calls in `core:sys/linux` | Not documented publicly | Raw system calls in `std.os.linux`; `ntdll` on Windows |
| **Available** | Open source | Closed beta | Open source, pre-1.0 |

---

## Odin

By Ginger Bill (gingerbill): a C replacement for games and tools, used for JangaFX's EmberGen *(from memory)*.

### Memory: allocators in a `context`

- **The `context`.** Every procedure quietly gets a pointer to a `context`. It holds `context.allocator` (a general heap) and `context.temp_allocator`, "for temporary and short lived allocations, which are to be freed once per cycle/frame/etc." It also holds a logger, an assertion handler and a random generator ([Odin overview][odin-overview]; [context article](https://www.gingerbill.org/article/2025/12/15/odins-most-misunderstood-feature-context/)).
- **Why it exists:** gingerbill: "the entire point of the context system is to intercept third-party code, and to change how it does things." A game can make a library allocate into its frame arena without the library knowing.
- **Arenas.** An arena moves one offset forward per allocation, in constant time, and is reset all at once, "very useful for when you want to reset on a per cycle/frame basis". A *temp savepoint* records the offset and rewinds to it later ([Memory Allocation Strategies, part 2](https://www.gingerbill.org/article/2019/02/08/memory-allocation-strategies-002/)).
- **No RAII:** cleanup is written with `defer` ([FAQ][odin-faq]).

### Errors: values, not exceptions

- **Several return values,** with `or_return` after a call: `foo() or_return` replaces `if err != nil { return }`. `or_else` gives a default ([overview][odin-overview]).
- **No exceptions, ever.** gingerbill: with exceptions "errors can be raised anywhere and caught anywhere", and unwinding the stack is slow when an error happens ([Exceptions, 2018](https://odin.handmade.network/blog/p/3372-exceptions_-_and_why_odin_will_never_have_them)).
- **`try` was tried and removed.** Odin had a prefix `try`; gingerbill took it out because it "optimizes for typing rather than reading" and is easy to miss when reading ([Value Propagation Experiment](https://www.gingerbill.org/article/2021/07/05/value-propagation-experiment/)). Two months later came the suffix `or_return`: "the keyword-name and positioning were the main culprits". In the big-number package it replaced over 350 checks, about 9% of the lines ([part 2](https://www.gingerbill.org/article/2021/09/06/value-propagation-experiment-part-2/)).
- **Against one catch-all error type** (Go's `error`, Zig's `anyerror`): "A degenerate state has high entropy and a lack of specific information." Odin prefers one error type per package.

### Generics, arrays, SIMD

- **Generics:** a `$T` parameter makes a procedure generic; `where` clauses add conditions ([overview][odin-overview]).
- **Built-in array maths:** fixed arrays add element by element; `.xyzw` and `.rgba` swizzles on arrays up to 4 long; a `matrix` type, column-major, at most 64 elements; `#simd[N]T` maps onto vector registers.
- **`#soa`:** `v: #soa[N]Vector3` stores each field in its own array while you still write `v[0].x` ([overview][odin-overview]).
- **Type information while running.** `fmt.println` and serialisation read a run-time table of types. gingerbill argues compile-time type information costs grow "multiplicative" to "exponential" in checking, code generation and binary size, a run-time table linearly; he advises "only using CTTI when you absolutely require it" ([CTTI is Exponential, RTTI is Linear, 2026](https://www.gingerbill.org/article/2026/09/02/ctti-is-exponential-rtti-is-linear/)).

### Speed, build, platforms

- **Compile speed:** on a hello world, LLVM took about 31% of 270 ms and Microsoft's linker 37%; with a faster linker, 58 ms in total ([Odin compile speed tips](https://jakubtomsu.github.io/posts/odin_comp_speed)). In 2023 Odin put about 90% of compile time in LLVM on bigger code ([newsletter](https://odin-lang.org/news/newsletter-2023-07/)).
- **Its own back end, abandoned once.** The Tilde back end was paused, and its removal proposed in March 2026; gingerbill: "Our plan is to just write out own backend instead" ([forum](https://forum.odin-lang.org/t/tilde-backend-got-removed/1697)).
- **No build system and no package manager:** `odin build .` builds a folder. "Odin will **never** officially support a package manager" ([FAQ][odin-faq]).
- **Without libc:** `core:sys/linux` wraps raw system calls, e.g. `read :: proc "contextless" (fd, buf) -> (int, Errno)` calls `syscall(SYS_read, …)` directly ([source](https://raw.githubusercontent.com/odin-lang/Odin/master/core/sys/linux/sys.odin)).
- **Windows:** first-class, but needs Microsoft's toolchain; MinGW is discouraged for ABI reasons ([FAQ][odin-faq]).

### What went wrong, by its users' account

- **The `context` costs and hides.** A user of a year: it "wastes a register in the calling ABI" and adds loads and stores ([Odin review][odin-review]). Forum users: "on paper it's a good idea, but in practice i prefer to pass an allocator", and `context.allocator` hides which code allocates ([forum][odin-dislikes]). gingerbill himself: "context works because people misunderstand it, and thus generally leave it alone."
- **Hidden allocations remain.** Dynamic array and map literals allocate and must be paired with `delete`, which beginners miss ([review][odin-review]).
- **Debugging is weak.** LLVM debug info is "pretty much impossible to do correctly"; enabling it could even appear to miscompile; valgrind works less well once libc is gone ([review][odin-review]). Users can't watch struct members ([forum][odin-dislikes]).
- **No incremental builds;** everything is rebuilt each time ([review][odin-review]). gingerbill's answer: 600,000 lines compile in about 2 s ([forum][odin-dislikes]).
- **No interfaces:** duck-typed procedure pointers are error-prone; gingerbill: by design, since Odin has no methods.
- **Generic code is slow:** `sort_by` takes a procedure value, an indirect call that blocks inlining ([review][odin-review]).

### What it means for Caracal

- **Arenas need an answer to "who allocates where".** Odin's hidden `context` works but is disliked and costs a register. Caracal must decide how a library's allocations land in a frame arena.
- **A suffix may read better than a prefix `try`;** see the challenges below.
- **`#soa` is loved and cheap to explain.** Caracal's "structs packed in lists" could gain a struct-of-arrays switch.
- **Debug info is where LLVM languages suffer.** Caracal's "step through your own lines" needs testing early, not late.

---

## Jai

By Jonathan Blow (Braid, The Witness), begun in 2014 for his own games.

### Memory: the `context` and temporary storage

- **No garbage collector, ever,** and no RAII or smart pointers ([unofficial primer][jai-primer]). In his 2014 talk Blow called RAII a bad abstraction made to handle exceptions, saying memory is the resource that matters (viewers' notes on [the talk](https://www.youtube.com/watch?v=TH9VCN6UkyQ); not checked against the video).
- **A `context`** holds the allocator and logger, pushed and popped per scope with `push_allocator` ([community book][jai-book]).
- **Temporary storage** is a bump allocator in the context, reset once per frame; in debug builds it falls back to the heap when full ([community book][jai-book]). A four-year user calls this "garbage collection for free" ([Four years of Jai][jai-4y]).

### Compile speed and back ends

- **The goal:** a million lines in under a second. Beta 0.0.045 was measured at 250,000 lines per second with its own x64 back end ([community wiki][jai-wiki]).
- **Two back ends:** its own x64 one, fast but unoptimising; LLVM for better code, compiled more slowly.
- **In practice:** a 44,000-line program "consistently builds in about 1.3 seconds" ([Four years of Jai][jai-4y]).

### Metaprogramming and building

- **`#run` runs any function while compiling,** e.g. baking an sRGB table into the program ([primer][jai-primer]).
- **The build is a Jai program.** "All information for building a program is contained within the source code"; no Make, no external tools.
- **The compiler is a library:** a build program receives the syntax tree and can change it, and strings of code are inserted with `#insert` ([wiki][jai-wiki]).
- **Errors:** several return values, no exceptions, no Option or Result types ([wiki][jai-wiki]).
- **Struct of arrays moved out of the language.** The primer advertised a `SOA` keyword; it was removed, "as its functionality is covered by all metaprogramming stuff" (a user's account, [r/Jai](https://www.reddit.com/r/Jai/comments/1ir364g/)).

### What went wrong, by its users' account

- **Twelve years and no public release.** Closed beta since about 2020, still closed in February 2026, expected after Blow's next game ([Wikipedia](https://en.wikipedia.org/wiki/Jai_(programming_language))). It makes hiring harder ([Four years of Jai][jai-4y]).
- **Docs drift:** "many features not really being documented"; "occasional syntax changes and feature set changes" ([same][jai-4y]).
- **Few platforms:** x86 only, cross-compiling "not fully working yet", the own back end doesn't optimise ([wiki][jai-wiki]).
- **Helped by** readable compiler errors and a built-in memory debugger.

### What it means for Caracal

- **Compile speed is a feature people feel every day.** Jai's users name it first. Caracal's plan (LLVM, own back end later) should set a number to aim at.
- **A per-frame temporary store is the arena games actually use.** Caracal's arena escape hatch should make "reset at frame end" the easy case.
- **Build files written in the language itself** fit Caracal's "settings file" question, still open.
- **Ship early.** A long private period cost Jai users and libraries.

---

## Zig

By Andrew Kelley: a C replacement with "no hidden control flow", at 0.16, still pre-1.0.

### Memory: the allocator is an argument

- **No hidden allocations:** "Any functions that need to allocate memory accept an allocator parameter." There is no `new` keyword ([overview][zig-overview]; [why Zig][why-zig]).
- **Arenas are ordinary allocators,** so any library can be handed one *(from memory: `std.heap.ArenaAllocator`)*. Game programmers write per-frame "temp allocators" for the main loop ([Zig-TempAllocator](https://github.com/bcrist/Zig-TempAllocator)).
- **`defer` and `errdefer`** run cleanup at scope end, or only when an error leaves the scope.

### Errors: error unions and `try`

- **"Errors are values, and may not be ignored."** A function returning `!T` gives either a `T` or an error. `try` is short for "catch the error and return it" ([overview][zig-overview]).
- **Error return traces** show where an error came from without unwinding the stack.
- **Errors carry no data.** The proposal to attach values (`error.InvalidChar(index)`) was closed "not planned" in December 2024; Kelley: "Error codes are for control flow." The suggested pattern is to store details elsewhere and return `error.AlreadyReported` ([issue #2647](https://github.com/ziglang/zig/issues/2647)).

### `comptime`: generics and reflection

- **Types are values while compiling.** A generic list is a function that returns a type, `fn List(comptime T: type) type` ([overview][zig-overview]). Looping over a struct's fields while compiling uses `@typeInfo` and `inline for` *(from memory)*.
- **No macros, no operator overloading:** "If Zig code doesn't look like it's jumping away to call a function, then it isn't" ([why Zig][why-zig]). So `a + b` on vectors is impossible; maths uses `@Vector` (SIMD) or function calls.
- **Struct of arrays as a library:** `MultiArrayList(T)` keeps each field in its own array behind the same interface as a list ([Revzin](https://isocpp.org/blog/2025/06/implementing-a-struct-of-arrays-barry-revzin)).

### Back ends and incremental compilation

- **Own x86_64 back end, default for Debug since 0.15 (Aug 2025):** "roughly 5x faster" than LLVM, passing 1984 of 2008 behaviour tests. *Not* on Windows, NetBSD or OpenBSD, "due to Linker deficiencies" ([0.15.1 notes][zig-015]).
- **aarch64 back end:** 84% of tests in 0.15; in 0.16 it "currently crashes when running the behavior tests" ([0.16 notes][zig-016]).
- **Incremental compilation:** in 0.14, 14 s for a first check of half a million lines, then 63 ms to re-check after an edit ([0.14 notes](https://ziglang.org/download/0.14.0/release-notes.html)). In 0.16 it "remains disabled by default" and "still has known bugs, including some miscompilations"; a new ELF linker cut one link from 194 ms to 65 ms, Linux only ([0.16 notes][zig-016]).
- **Real numbers, Ghostty terminal (Oct 2025):** a one-line change took 16 s with LLVM and 0.975 s with the own back end ([Hashimoto](https://mitchellh.com/writing/zig-builds-getting-faster)).
- **Debug builds run slowly:** "roughly 3..4x slower than ReleaseFast" ([floooh][floooh]).

### Without libc, freestanding, Windows

- **Linux:** `std.os.linux` makes system calls with a one-instruction inline-assembly block: number in `rax`, arguments in `rdi`, `rsi`, `rdx`, …, `rcx` and `r11` marked as clobbered ([x86_64.zig](https://raw.githubusercontent.com/ziglang/zig/master/lib/std/os/linux/x86_64.zig)). "Equal support for either linking against libc or not" ([why Zig][why-zig]).
- **Windows:** the standard library prefers `ntdll` over `kernel32`, since `ntdll` is the layer that makes the system calls (finished for 0.16, [issue #1840](https://github.com/ziglang/zig/issues/1840)).
- **Cross-compiling** to every target from any host is built in ([overview][zig-overview]).
- **Windows quality:** Windows 10+ is Tier 1 ([platform support](https://ziglang.org/learn/platform-support/)), yet the fast back end isn't used there, and users report MSVC linking problems and build crashes in 0.11 to 0.14 ([Ziggit](https://ziggit.dev/t/failed-to-link-on-windows/6885)).

### What went wrong, by its users' account

- **Unused variables are errors, with no switch.** Since 0.9 (2021), "It is no longer possible to have a local variable or parameter that is not referenced" ([0.9 notes](https://ziglang.org/download/0.9.0/release-notes.html)). The issue has 124 thumbs down to 48 up; "Please just make these warnings, they slow me down so much"; one user quit the language. Kelley, 2024: "I am not interested in feedback on this issue" ([issue #335](https://github.com/ziglang/zig/issues/335)). An emulator author found it "a complete non-issue" ([floooh][floooh]).
- **Constant breaking changes.** Allocgate (0.9) changed every allocator's interface ([write-up](https://pithlessly.github.io/allocgate.html)). 0.15's I/O redesign: "These changes are extremely breaking. I am sorry for that"; `async`/`await` and `usingnamespace` removed. 0.16: all I/O takes an `Io` argument, "a lot of breaking changes", and one 0.14 change was reverted ([0.15.1][zig-015], [0.16][zig-016]).
- **Cast clutter in maths.** Narrowing needs `@intCast` or `@truncate` even when nothing is lost; "the `@-litter` in mixed-width integer expressions"; `a + b + c` can overflow where `c + a + b` doesn't ([floooh][floooh]).
- **Duck-typed generics.** You "can't type-check zig libraries which contain generics. We can only type-check specific uses"; errors land inside the library, like C++ templates ([Scattered Thoughts](https://www.scattered-thoughts.net/writing/assorted-thoughts-on-zig-and-rust); [Ziggit](https://ziggit.dev/t/zigs-comptime-is-bonkers-good/7735)).
- **The own back end takes years.** Self-hosting work ran from about 2020 *(from memory)*; the x86_64 back end became default in 2025, still not on Windows; incremental builds still miscompile in late 2026.

### What it means for Caracal

- **Warnings over errors for unused things is the right call,** and Zig is the evidence: Caracal's "warning, quiet in scripts" rule ([errors](../design/errors.md)) avoids Zig's most-hated rule.
- **The own back end is a multi-year project.** Zig, with a full-time team, has it only for x86_64 Linux, not on Windows where Caracal is developed. The linker costs as much as code generation.
- **Faster wins come first:** a fast linker, LLVM at `-O0`, and caching per module (Odin's numbers show the linker at 37 to 47% of a small build).
- **Raw system calls are small:** one inline-assembly function per argument count. Caracal's no-libc library on Linux is cheap to start; on Windows, `ntdll` versus `kernel32` is a choice to make.
- **Numeric code needs operators and quiet widening.** Zig's `@`-litter is what Caracal's numbers and arrays design should avoid.
- **Write the API once, then hold it.** Zig's churn costs users more than any single feature.

---

## Challenges to decided designs

- **[errors.md](../design/errors.md): errors travel up by themselves, and leaving out `try` is only a warning.** All three refuse it: Zig's "may not be ignored", Odin's explicit `or_return`, gingerbill's case against "raised anywhere and caught anywhere". He also found a prefix `try` easy to miss and moved to a suffix. Caracal's project warning covers most of this; scripts, where it is quiet, are the gap.
- **[structs.md](../design/structs.md): reflection only while compiling.** gingerbill argues compile-time type information grows multiplicatively in compile time and binary size, while one run-time table grows linearly. Jai keeps both.
- **[functions.md](../design/functions.md): parameters with no type make a fast copy for each kind.** That is Zig's `anytype` and Odin's parapoly: errors land inside the library, a generic library can't be checked alone, and copies multiply (Odin's speed tips warn of "parapoly variant explosion").
- **[building.md](../design/building.md): ownership, with borrows only for a call.** gingerbill's [Fatal Flaw of Ownership Semantics](https://www.gingerbill.org/article/2020/06/21/the-ownership-semantics-flaw/): ownership is a tree, "many data structures … are fundamentally non-linear"; he prefers subsystems handing out generation-checked handles. Also, an arena hands out values that live until the arena resets, a borrow longer than one call: the arena hatch needs its own rule.
- **[building.md](../design/building.md): "later, our own back end".** Not wrong, but Zig took about five years *(from memory: self-hosting began around 2020)* for one CPU and still not Windows; Odin abandoned one attempt in 2026.

[why-zig]: https://ziglang.org/learn/why_zig_rust_d_cpp/
[odin-faq]: https://odin-lang.org/docs/faq/
[jai-book]: https://github.com/Ivo-Balbaert/The_Way_to_Jai
[odin-dislikes]: https://forum.odin-lang.org/t/what-features-of-odin-do-you-dislike/132
[zig-overview]: https://ziglang.org/learn/overview/
[jai-wiki]: https://github.com/Jai-Community/Jai-Community-Library/wiki/Overview
[odin-overview]: https://odin-lang.org/docs/overview/
[jai-primer]: https://github.com/BSVino/JaiPrimer/blob/master/JaiPrimer.md
[jai-4y]: https://smarimccarthy.is/posts/2024-12-02-four-years-of-jai/
[odin-review]: https://graphitemaster.github.io/odin_review
[zig-015]: https://ziglang.org/download/0.15.1/release-notes.html
[zig-016]: https://ziglang.org/download/0.16.0/release-notes.html
[floooh]: https://floooh.github.io/2024/08/24/zig-and-emulators.html
