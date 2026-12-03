# How it's built

Part of [Caracal's design](../DESIGN.md). Every decision here is the user's, made on Dec 1 2026 unless a section says otherwise.

## Ownership

Every value has exactly one owner, and it's freed when its owner goes away. You never write `free`, and nothing runs in the background to clean up.

- **Values by default.** `b = a` on a `Vec3` copies 12 bytes. A list of particles sits packed in memory like a C++ `std::vector`.
- **The compiler moves instead of copying** when a value is used for the last time, so passing a big list around costs nothing. A move hands over the list's small label ("my numbers are over there, this many"); the numbers stay put, and the old name is gone.
- **Rule (the user's, Dec 1 2026): a big value is copied only with `.copy()`.** "Big" means it holds a list, dictionary, set or text, or is a struct with one inside (even empty); everything else (numbers, `Vec3`, a `Mat4`, structs made only of those) is small and `b = a` copies it silently. On a big value, `b = a` is a move if `a` is never used again, and an error otherwise:

  ```
  a := List of a million particles
  b = a
  print(a)     # error: write b = a.copy() if you want a copy
  ```

  **Why:** a small value is its numbers in one place, one quick copy; a big one has its contents elsewhere, possibly millions, so a silent copy is a hidden cost, and in a 120 Hz loop a hard one to find. The fix is one word, and the error names it. Mojo made the same change ([Mojo](../research/COMPARE_MOJO_CODON.md)).
- **A borrow never outlives the function it's made in.** A function can borrow a value while it runs but can't keep it, store it in a struct or return it. That one rule removes most of Rust's difficulty: there are no lifetime annotations.
- **Rule (the user's, Dec 1 2026): a slice is a window, not a copy.** `part := u[1 .. 3]` copies no numbers; it remembers where in `u` it starts and how long it is, so reading or changing `part` reads or changes `u`. A window lasts until its last use, and until then `u` can't change size:

  ```
  u := [10, 20, 30, 40, 50]
  part := u[1 .. 3]      # looks at 20, 30, 40
  part[0] = 99           # u is now [10, 99, 30, 40, 50]
  u.append(60)           # fine: part isn't used any more
  ```

  A window has `u`'s permissions: read-only if `u` is a `const` or a parameter without `mut`. A separate piece is asked for on purpose: `u[1 .. 3].copy()`.

  **Why:** a window into a million numbers costs the same as one into three, as in numpy. Swift and Mojo both began with borrows only for a call and had to add views that last longer, for slices, string views and loops over their own containers; Hylo's views last until their last use, as here, with no annotations ([Swift and Rust](../research/COMPARE_SWIFT_RUST.md), [Mojo](../research/COMPARE_MOJO_CODON.md)). The compiler checks the one new rule and explains a break.
- **Two escape hatches:** a `shared` type with reference counting, for graphs and caches; and arenas, for "everything made this frame is freed at frame end".
- **Rule (the user's, Dec 1 2026): a link back in a `shared` loop is marked `weak`.** A weak link doesn't count, so a parent and child holding each other are still freed:

  ```
  Node := struct
      children: List[shared Node]
      parent: weak Node            # the way back doesn't keep the parent alive
  ```

  The compiler warns when a `shared` type could form a loop with no weak link (dismissable for a plain tree, which it can't prove never loops), and test builds name anything never freed. Big lists of entities are better as indices ("entity 7"), as in Mewton's ECS.

  **Why:** without it, two objects holding each other are never freed, a slow leak. A cycle collector (Python, Nim's ORC) would bring back pauses at moments you don't choose ([Julia and Nim](../research/COMPARE_JULIA_NIM.md)); forbidding loops outright would forbid every tree of `shared` nodes, since the compiler sees types, not what the program does. Swift uses `weak` the same way *(from memory)*.

**Why:** a garbage collector pauses at moments you don't choose, and in a 120 Hz tick that's a stutter. Manual freeing is fast but brings use-after-free bugs. Ownership is as fast as manual freeing, and the compiler catches the bugs.

## LLVM

The compiler has two halves. The **front end** reads Caracal, checks types and ownership, and is where everything that makes Caracal *Caracal* lives. The **back end** turns the result into machine code. LLVM is the back end.

**Why:** LLVM gives the best machine code (it's Clang's optimiser), real debug info so you can step through your own Caracal lines, every target from one compiler (Windows, Linux, freestanding), and a SPIR-V target (official since LLVM 20; its Vulkan output is still being built). It's also a JIT, which gives the REPL its speed.

- **Later and optional:** our own simple back end for fast debug builds, as Jai and Zig have.

## The first compiler's insides

**The user's choice, Dec 2 2026, all as recommended** by the research ([lexer](../research/LEXER.md), [parser and errors](../research/PARSER_AND_ERRORS.md), [Windows back end](../research/BACKEND_WINDOWS.md)). None changes how Caracal looks.

- **Front end:** Unicode name tables generated by a script in `tools/` from Unicode's data files (not clang's); tokens as Carbon stores them, 8 bytes each, a position one number; indentation turned into block-start and block-end tokens by the lexer, as Python; the syntax tree a flat list, children before parent, built with a loop and a stack.
- **Unicode's data files are downloaded at build time,** one pinned version checked against a fingerprint, then turned into tables by a script, as Ocelot does (the user's choice, Dec 2 2026). Not the generated tables checked in (big files in the repo, and the tests need Unicode's own test file anyway), nor Unicode's raw files (about 6 MB). The first build needs the internet. Unicode's licence asks that its notice travel with copies: to note when Caracal gets a licence.
- **Message tests:** the expected message as a comment beside its line in a `.car` test, kept current by a Python tool in `tools/` (Carbon's way). The comment goes on the line above, so long messages never widen the code (the user's choice, Dec 2 2026).
- **Linker:** lld as a library inside `caracal`, behind one `codegen/` function (about 10 ms a link instead of 70, measured).
- **No outside code in programs:** the helpers LLVM's code expects (`memcpy`, `memset`, `__chkstk`, `_fltused`) generated by Caracal's compiler, as Zig and Odin do; import libraries made in-process from our own list of names (LLVM's `writeImportLibrary`).
- **Windows:** kernel32, every call in one standard-library file so a later switch to ntdll touches one place; `WriteConsoleW` on a console, plain bytes to files and pipes, so Greek letters print and the console's settings stay untouched.
- **Identical builds (rule 9):** always linked with `/Brepro`; a test builds twice and compares.
- **`caracal run`:** the `.exe` kept in a cache, named by a fingerprint of the source (Zig's way: no rebuild when unchanged, no clash between two runs); the program's exit code passed on; a timeout as a setting, off by default (Claude's runs always set one, rule 11); a job object so nothing it starts outlives `caracal`. On Linux and ClowderOS, `execve` and a process group behind the same function.
- **The cache is one folder per user,** `%LOCALAPPDATA%\caracal` on Windows (the user's choice, Dec 2 2026, after [the research](../research/RUN_COMMAND.md); it replaces "a cache folder in the project"), as Zig, Go, Cargo's scripts and Nim keep theirs. **Why:** the user's folders stay as they were, with nothing to add to `.gitignore`; it works where the source's folder can't be written (Cargo's reason); one program run from two folders is built once. A project (phase 5) may later get a cache of its own beside its settings file, as Zig's beside `build.zig`.
- **The cache cleans itself by age** (the user's choice, Dec 2 2026), Go's way: a run marks its entry used, at most once an hour; at most once a day a run deletes the entries unused for `cache.keepDays` days, 5 by default (Go's). **Why:** the cache holds only what was used lately, for one look at the folder a day; a program not run for a week builds again, about 70 ms. Not a size limit: it can keep a full cache of old files for months and must add up every file. Not never cleaning: easier, but one Zig user's cache reached 146 GB. A size limit can join later if a cache ever measures big.
- **A timeout ends with exit code 124** (the user's choice, Dec 2 2026), GNU `timeout`'s: `--set timeout=10` stops the program and all it started after 10 seconds, 0 (the default) for none, and prints one line on standard error, `caracal: fib.car was stopped after 10 seconds (--set timeout=10)`. So each ending keeps its own code: 0 finished, 1 caracal refused (errors in the code, a bad setting), 101 a run-time error, 124 the timeout, else the program's own. **Why:** a hung program never looks like a bug or a compile error, which need other fixes; 124 is what "timed out" already means to Linux users and agents. Not 101 (a crash and a slow program alike), nor 1 (a timeout looking like refused code).
- **`caracal build fib.car` writes `fib.exe` into the current folder** (the user's choice, Dec 2 2026), as Zig, Go, Odin and Mojo do; `--set output=path` names it anywhere, `-o` its alias. **Why:** what people and agents expect, and it never writes into a folder that wasn't asked for, so building an example from a folder that can't be written still works. Not beside the source: no tool does it, and it fails where the source's folder is read-only.
- **Compile time is shown as a table, one line a stage** (the user's choice, Dec 2 2026): `--set timeReport=true` prints on standard error how long reading, lexing, parsing, checking, lowering, LLVM and linking took, and the total, as Rust's `-Z time-passes` and Clang's `-ftime-report` do. **Why:** read at a glance by people and agents; off, it costs one check a stage and nothing at run time. A timeline file for the browser (Clang's `-ftime-trace`, LLVM's own profiler) joins in phase 5, when programs of many files give it something to show ([research](../research/COMPILE_TIME.md)).
- **Compile time is watched by a speed tool, its results written down at each phase's end** (the user's choice, Dec 2 2026): `compile_speed.exe` builds the examples ten times each and prints the best run per stage, as `front_speed.exe` does for the front end; the end-of-phase docs review compares them with the last. **Why:** never flaky. Not a test failing past a stored baseline: wall time on Windows jitters by about ±9% (Rust measured it), so the threshold would be loose and random failures teach people to ignore it. Such a test waits for a counter that doesn't jitter (Rust's instruction count is Linux's; a Windows one is unconfirmed) or for compile times where 20% matters.
- **Optimisation:** `-O2` by default, since Caracal promises C++ speed and on small programs it costs almost nothing (66 against about 70 ms, measured); `--set optimize=0` for speed of compiling.
- **Programs are built for x86-64-v2 by default** (processors from about 2008 *(from memory)*), a setting that can be lowered (the user's choice, Dec 2 2026). **Why:** `floor`, `round` and `trunc` become one instruction (SSE4.1's `roundsd`) instead of a call to a function of our own, and Windows 11 24H2 itself needs these extras (SSE4.2, POPCNT), so every PC on current Windows has them. Our own `floor` gets written only if a lower setting is ever needed; `fmod` is ours on every processor ([research](../research/PRINT_DECIMALS.md)).
- **Printing decimals: Schubfach's method** (the user's choice, Dec 2 2026), the shortest digits that read back exactly, written from Giulietti's paper, its table of powers of ten generated by our own script. **Why:** the smallest proven method (about 200 lines, Java's since JDK 19), so the likeliest to be exactly right; Dragonbox is more code, Żmij (about twice as fast, built on Schubfach) is a year old with its proof unchecked, a swap if saving big files ever measures slow. The 9.9 KB table is only in programs that print a decimal ([research](../research/PRINT_DECIMALS.md)).
- **The runtime's larger pieces are plain C++, compiled to LLVM bitcode by clang when Caracal is built** and merged into each program that uses them (the user's choice, Dec 2 2026), as Halide and ISPC do: printing decimals, `floor`, `fmod` and what follows. Freestanding C++, no C library. Small pieces may stay LLVM code written through `IRBuilder`. **Why:** a 200-line algorithm reads like its paper and tests as ordinary C++, while LLVM still optimises it with the program; through `IRBuilder` it would be several hundred lines of plumbing. Clang and the compiler share one LLVM version (MSYS2 updates both). Both move into Caracal once it can express them ([research](../research/PRINT_DECIMALS.md)).
- **The runtime's large, rarely run pieces are machine code made once, when Caracal is built,** and lld copies them into a program as they are (the user's choice, Dec 3 2026): the call-stack printer and its table lookup first. Small pieces worth inlining stay bitcode, as above. **Why:** as bitcode, LLVM optimised the stack printer again on every build, though clang already had: `fib.car` went from 17 to 46 ms (BUILDLOG.md, `stack-measure`); as machine code its cost per build is a link, whatever its size. What it gives up, inlining and the program's processor level, doesn't matter for code that runs only after a program has failed. Not leaving it: the cost grows with every piece added. Not telling LLVM to skip re-optimising those functions: it still makes their machine code every build, and worse.

## Hot reloading

**Rule (the user's, Dec 1 2026): changing code while a program runs is a goal for a later phase, kept in mind from the start.** Save a changed function and the running game or simulation carries on with the new code, keeping its state: the pendulum swings with the new gravity, without a restart.

- **Function bodies swap in live;** changing a struct's fields (its layout in memory) means a restart, at least at first.
- **LLVM's JIT,** already planned for the REPL, is the natural tool.
- **Kept in mind now** because early compiler choices decide whether it's easy or hard later.

**Why:** a fast tweak-and-see loop is much of "fast and easy" for games and prototyping. A studio leaving Rust after three years named its absence among the main reasons ([Swift and Rust](../research/COMPARE_SWIFT_RUST.md)); Handmade Hero made the trick famous in C *(from memory)*.

## The compiler is written in C++23

The first compiler is C++23, with the same setup as Ocelot: tests first, hooks, docs checks.

- **Rule (the user's, Dec 1 2026): CMake describes the build and Ninja runs it, as in Ocelot; CMake files only list** targets, their files and their dependencies. Any logic (generating code, fetching) is a Python script in `tools/` that CMake calls. **Why:** LLVM's own docs link it into a project with CMake's `find_package(LLVM)`, which brings its libraries, include paths and settings in the right order, and keeps working across LLVM versions; make would keep those lists by hand. Ninja rebuilds only what changed, quickly. Mewton's and ClowderOS's make was the alternative ([what Caracal takes from them](../research/FROM_SIBLINGS.md)).

- **Later milestone, self-hosting:** the compiler rewritten in Caracal and compiled by the C++ one. A compiler is a big, real program; once Caracal can carry it comfortably, it's ready for games.

## The command line

**Rule (the user's, Dec 1 2026): every setting is set the same way, `--set name=value`, with a few short aliases for
the common ones.**

```
caracal run sim.car -O2                         # an alias: means --set codegen.optimise=2
caracal run sim.car --set target.system=linux   # any setting, by its name
caracal settings                                # every setting, its value and what it does
```

- **Why:** each setting is named once, beside its field in the one settings struct (CLAUDE.md rule 5), and the command
  line, the listing and later a project's settings file all walk that one description. No flag needs code of its own,
  so none can be forgotten, and the command line and a settings file can't drift apart.
- **Aliases are data:** a fixed table, each row "this flag means that `--set`". Two ways to say the same thing stay
  manageable because the table is small and listed by `caracal --help`.
- **Rejected:** a hand-written flag per setting (`-O2`, `--target=linux`, as GCC and Clang do): familiar, but each flag
  needs its own parsing code, which is how a setting gets forgotten or the file and flags differ.
- `caracal --version` and `caracal --help` work as in every program; the commands stay `caracal run`, `check` and
  `test`.

**Claude's runs carry a name tag (the user's choice, Dec 1 2026):** Claude starts caracal as
`caracal run fib.car --set runName=claude`, a hook blocks any run of Claude's without it, and the Stop hook keeps
Claude's turn going while a tagged copy runs (CLAUDE.md rule 11).

- **Why:** exact, as the user's copies never carry the tag; Ocelot (`--pipe claude`), GameEngine (`--port 47620`)
  and ClowderOS (QEMU's `-name`) work the same way. The hook blocking a tagless run closes their one gap, a forgotten
  tag. `runName` is a real setting: in phase 7 it can name the channel to a running program (REPL, hot reloading).
- **Rejected:** "anything Claude Code started is Claude's", by walking each process's parents. It needs no tag, but a
  program started in the background outlives the shell that started it, Windows leaves its parent pointing at a dead
  process, and a reused process number could make one of the user's copies look like Claude's *(from memory)*.
- **Limit:** a compiled program run directly, not through `caracal`, has no tag; rule 11's timeout covers it, and the
  hook learns where built programs go once `caracal build` exists (phase 2).

## Apps on ClowderOS

**Rule (the user's): Caracal is the native language for building apps on ClowderOS.**

ClowderOS speaks Linux's system calls to the letter, so a Caracal program built for Linux runs on ClowderOS unchanged.

- **Caracal's standard library makes system calls directly,** with no C library underneath (Go does this on Linux). Apps run as soon as ClowderOS has system calls, long before it has glibc.
- On Windows, the same library sits on the Windows API, so development happens there.
- GUI apps come later, through ClowderOS's compositor.

## One source for CPU and GPU

**Rule (the user's): the same Caracal function can run on the CPU or the GPU, as a goal for a later phase, kept only if it works well.**

```
moveAll(particles: mut, dt) :=
    for p in mut particles:
        p.position += p.velocity * dt

moveAll(particles, dt)                # on the CPU
gpu.run(moveAll, particles, dt)       # the same function on the GPU (spelling not decided)
```

- **The compiler checks GPU limits:** code sent to the GPU can't open files or grow lists.
- **"Works well" is measured when it's built:** fast, with clear errors; if not, GPU code stays in a separate shader language.

**Why:** one language, one set of structs and one place to fix bugs, instead of shaders in GLSL or HLSL whose data layout is kept in sync by hand. LLVM can produce SPIR-V. Mojo runs one source on both, Julia through a package (KernelAbstractions.jl), and Slang, a GPU language, has early CPU output.
