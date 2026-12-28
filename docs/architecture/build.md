# The build

Covers: `tools/compilers_at_once.cmake`, `tools/test_compilers_at_once.py`, `CMakeLists.txt`, `CMakePresets.json`, `src/base/CMakeLists.txt`

CMake with Ninja, the user's choice (`docs/design/building.md`), as Ocelot: the CMake files only list sources and settings. GCC from MSYS2 compiles; LLVM, the only outside code (rule 12), comes from MSYS2 too.

| Command | Does |
|---|---|
| `cmake --preset debug`, `cmake --preset release` | Configures `build/debug/` or `build/release/` with Ninja |
| `cmake --build --preset debug` | Builds what changed |

## The tools

| Tool | Version | From |
|---|---|---|
| GCC | 16.2 | MSYS2 UCRT64, `mingw-w64-ucrt-x86_64-gcc` |
| CMake | 4.4.4 | MSYS2 UCRT64 |
| Ninja | 1.13.2 | MSYS2 UCRT64 |
| LLVM | 23.1.3 | MSYS2 UCRT64, `mingw-w64-ucrt-x86_64-llvm`: headers, the CMake package, one shared library (`libLLVM-23.dll`) |
| lld | 23.1.3 | MSYS2 UCRT64, `mingw-w64-ucrt-x86_64-lld`: static `lldCOFF` and `lldCommon`, found by `find_package(LLD)`, which asks for that exact LLVM |
| clang, llvm-link, llvm-lib | 23.1.3 | MSYS2 UCRT64, `mingw-w64-ucrt-x86_64-clang`, LLVM's own (rule 12): the runtime's C++ to bitcode and machine code at build time, its version checked against LLVM's (`docs/architecture/runtime.md`) |
| Python | 3.13 | The user's own: `tools/fetch_ucd.py` and `tools/fetch_llvm_libc.py` (which needs git) at configure time, `tools/generate_unicode.py`, `tools/generate_powers_of_ten.py`, for the tests `tools/generate_nearest_maths.py`, and `tools/embed_bytes.py` at build time (`docs/architecture/unicode.md`, `runtime.md`) |

**Run with `C:\msys64\ucrt64\bin` first on `PATH`, and nothing else of MSYS2's.** `C:\msys64\usr\bin` holds Unix tools under Windows names, a script called plain `cmd` among them: put first, it shadows Windows' own and pops up "Select an app to open 'cmd'" on the user's screen. Claude builds from Bash, the same folder first on `PATH`, in the [progress window](progress-window.md): `python -I tools/run.py --name "Build" -- ninja -C build/release`, which lowers the priority itself; the whole suite through `tools/visible_tests.ps1`.

## The presets

- **`debug`:** `-O0 -g`, for the debugger.
- **`release`:** `-O2 -g`, for using and measuring. CMake's own release flags add `-DNDEBUG`, which removes the asserts the tests rely on (rule 3), so the preset sets its flags itself; a hook blocks the flag in any build file (`docs/architecture/hooks.md`).
- **Both:** GCC, Ninja, `compile_commands.json` for editors, each in its own folder under `build/`, which git ignores.

## CMakeLists.txt

- **C++23,** no GNU extensions, no module scanning (a step per file for nothing).
- **LLVM 23.1** with `find_package(LLVM 23.1 REQUIRED CONFIG)`: one version for every build (rule 9). LLVM's package accepts a request only with major and minor version; "23" alone is refused. A missing or other LLVM fails the configure, never a silent fallback.
- **Warnings** `-Wall -Wextra` on our code.
- **The library's checks,** `_GLIBCXX_ASSERTIONS`, in both builds: reading an empty `std::optional` or past a vector's end stops the program with the line. GCC turns them on by itself only without optimisation ([its manual](https://gcc.gnu.org/onlinedocs/libstdc++/manual/using_macros.html)). Measured Dec 20 2026 on 14 MB of source: lexing 198 to 201 ms, parsing 44 to 47, checking 714 to 746; the suite the same 61 s. The programs Caracal makes don't have them: no C++ library is in them.
- **`__FILE__` relative to the repo** (`-fmacro-prefix-map`): short failure messages, and no folder of this machine inside a program (rule 7).
- **Includes from `src/`** with the folder (rule 10); programs land at the top of their build folder (`build/debug/caracal.exe`).
- **What it builds:** `tests.exe` from `tests/` (`docs/architecture/testing.md`); `caracal.exe` from `src/driver/` (`docs/architecture/command-line.md`), linking LLVM's shared library; the `unicode` library's tables, generated from Unicode's data files downloaded at the first configure (`docs/architecture/unicode.md`). The runtime three ways: by GCC as the `runtime` library, by clang as bitcode embedded in `runtime_bitcode` and as machine code in `runtime_machine_code` (`docs/architecture/runtime.md`). Run by hand: the speed tools `front_speed.exe` (`parser.md`) and `compile_speed.exe` (`compiling.md`), and the slow suite `every_f32.exe` (`testing.md`).

## Cost

Configuring takes about a second; a build grows with the files changed, as Ninja rebuilds only those.

## How many compilers at once

**The number in `compilers-at-once.txt`,** at the repo's root (the user's choice, Dec 22 2026): 8 on the laptop (the user's choice, Dec 23 2026). Git ignores the file, as each computer has its own; without it, Ninja's own limit. To let more programs run beside a build, lower the number: it counts from the next build on, which compiles nothing again for it. The first time the file is made in a folder already set up, `cmake --preset release` once.

**How** (`tools/compilers_at_once.cmake`): a Ninja pool of that size, so it holds however a build is started, the suite's and the plant tool's too. Compiling, linking and the runtime's clang commands share it; the light Python steps don't. A wrong number stops the build. A smaller `-j` still counts.

**Why a limit:** Ninja starts as many as the processor has threads, plus 2, and never looks at the memory. On the laptop (16 threads, 15 GB, about 5 GB of it free) that is 18, wanting nearly 10 GB.

**Eight, measured there on Dec 23 2026:** a full release build, 316 object files, took 5 min 36 s, 8.1 s a file, at about 4.05 GHz. The memory free was 2.1 GB at the median and 310 MB at the lowest, under 500 MB for 3 s, with a browser and an editor open. A full build with four was not timed.

**Four, on Dec 22 2026,** a release build of 76 files: 3 min 4 s, about 9.7 s a file, at most 2.9 GB used, 2.1 GB still free at the lowest. A compiler peaks at 0.54 GB for the typical file and 1.04 GB for the biggest, `codegen.cpp`; linking `tests.exe` takes 0.76 GB. On Dec 23, 204 of the 292 files took 8 min 22 s, 9.4 s each.
