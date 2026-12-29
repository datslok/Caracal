# Taken from Mewton, Ocelot and ClowderOS

What Caracal keeps from the user's three nearest projects, how it changes here, and why. Read from their `CLAUDE.md` files, hooks, architecture docs and build logs on Dec 1 2026, before phase 1 starts.

- **Mewton** (the GameEngine repo): the template. Every later project copied its workflow.
- **Ocelot:** a browser in C++23, set up Nov 25 2026 from Mewton's lessons (its own `FROM_GAMEENGINE.md`). Caracal's setup so far came from here.
- **ClowderOS:** an OS in C, set up the same day from Ocelot, with a few extras of its own.

Each item below is a proposal until the user decides it. Rules go into `CLAUDE.md` one decision at a time (hard rule 1); tools go on `ROADMAP.md`'s phase 1.

## Rules all three have and Caracal lacks

| Theirs | For Caracal | Why |
|---|---|---|
| **Build for scale, not ease** (Mewton 11, Ocelot 15, ClowderOS 13; **adopted as Caracal's rule 8, the user's choice, Dec 1 2026**): pick the design whose cost grows with what is used or changed, not with what exists; each plan says what its cost grows with | The same for the compiler's code, not only for the language's design (Caracal's rule 1 covers design only). A rebuild costs what changed, not the whole project; a check costs what it reads | Compile time is Rust's top complaint ([Swift and Rust](COMPARE_SWIFT_RUST.md)); a compiler built the easy way first is rebuilt later at great cost (Zig's back end, [Odin, Jai and Zig](COMPARE_ODIN_JAI_ZIG.md)) |
| **Deterministic** (Mewton 5, Ocelot 10, ClowderOS 8; **adopted as Caracal's rule 9, the user's choice, Dec 1 2026**): no clock reads where results are made, no containers ordered by address | The same source gives the same program, byte for byte, and the same messages in the same order. No hash maps ordered by pointer; the clock only through one interface | Tests that compare output never flake; reproducible builds come free |
| **Layers, checked** (Mewton 4, Ocelot 6, ClowderOS 7; **adopted as Caracal's rule 10, the user's choice, Dec 1 2026**; the list of layers for the user's OK with the first code): a `src/` folder includes only from lower layers (`docs/LAYOUT.md`); includes from the `src` root, never `../` | The same; the compiler's natural layers are text and diagnostics < lexer < parser < checker < code generation < driver. The docs check enforces it | The parser never reaches into LLVM, so the front end stays testable without it and could later be reused by editor support |
| **Close every copy you start** (Mewton 1, Ocelot 1, ClowderOS 2; **adopted as Caracal's rule 11, with a timeout on every run, the user's choice, Dec 1 2026**), with a Stop hook that keeps the turn going while one runs | Needed once the REPL or a hot-reloading program exists (phase 11); the hook can come with the other hooks in phase 1, its list empty until then | A forgotten copy keeps using the user's CPU while they game |
| **Not by hand** (Ocelot 13, ClowderOS 11; **adopted as Caracal's rule 12, LLVM only, the user's choice, Dec 1 2026**): the few outside libraries allowed, named; anything else needs the user's go | LLVM is the one so far (`docs/design/building.md`). To decide when needed: a linker (LLVM's lld), a test framework (Ocelot's is ours) | One list stops libraries creeping in one "small" dependency at a time |
| **Settings in one named place** (Mewton 6, Ocelot 11, ClowderOS 9; **adopted into Caracal's rule 5, the user's choice, Dec 1 2026**), reachable from the command line | The compiler's options (optimisation level, warnings as errors, targets) in one settings struct, each named once and settable from the command line | Rule 5 already asks for one named place; this says where |

## Tools to copy in phase 1

| Theirs | For Caracal | Notes from their build logs |
|---|---|---|
| **Test framework** (Ocelot's `TEST`, `CHECK`, `REQUIRE`; ClowderOS rebuilt it in C): tests register themselves, a failed `CHECK` lets the test go on, messages give both values | Ocelot's, as it is: Caracal's compiler is C++23 too | Self-registering tests are what Caracal's own `test` blocks do ([tests](../design/tests.md)) |
| **`tools/visible_tests.ps1`:** the suite in a window the user watches, with a progress bar | The same | — |
| **`tools/docs_check.py`:** budgets, roadmap lines, paths, the index, `Covers:` lines, layers, repeated sentences | The same; replaces the "checked by hand" budgets in `.claude/rules/docs.md` | Its first run in Ocelot found 26 problems |
| **`tools/personal_check.py`** with git's own hooks (`pre-commit`, `commit-msg`); one's own words in a private list outside the repo | The same, for hard rule 7, which is prose only so far | Git hooks, not Claude hooks: they guard every commit, the user's too. Each clone runs `git config core.hooksPath tools/githooks` once |
| **`.clang-format`, `tools/format_check.py`** and a hook formatting each edited C++ file | The same | clang-format split `"\xE2\x82" "a"`; Ocelot set `BreakAdjacentStringLiterals: false` |
| **Claude hooks** (`tools/hooks/claude_hooks.py`): forbidden flags (`-DNDEBUG`, `-ffast-math`, `-Ofast`), the branch flow, no commit on `main`, slow runs ask first, docs reminders before a commit, leftover copies | The same | Mewton's version let `CXXFLAGS="-O2 -DNDEBUG"` through, as it deleted quoted text; Ocelot's masks it instead |
| **`add-test` skill** (Mewton, ClowderOS): how to write a test and plant bugs in it | Ported from ClowderOS | Ocelot has none; its rule 3 holds the procedure in prose |
| **Below-normal priority** for builds and tests (Ocelot) | The same, in `CLAUDE.md`'s build section | The user's calls and games keep the CPU |
| **No CI on GitHub** (Ocelot and ClowderOS, the user's choice both times) | The same: the suite runs locally before each commit | A runner on the user's PC costs CPU while gaming; GitHub warns against one on a public repo |
| **`CLAUDE.md` build section:** the MSYS2 `PATH` prefix, a table of commands | Added with the first build | — |

## Mistakes they made, to avoid from the start

- **A planted bug that doesn't compile proves nothing.** ClowderOS's plants that left a variable unused failed under `-Werror`, so the old test program ran and "passed". The plant script now stops on a failed build.
- **Caches hide plants.** In Ocelot, Python's bytecode cache kept a planted bug of the same size from running; plants now delete the cache and run Python with `-B`.
- **Fakes with zeros hide bugs.** A fake screen's colour field was 0, so a missed copy passed (ClowderOS). Test data has no value that is 0, or equal to another, by chance.
- **Every test has a timeout.** A planted bug hung Ocelot's suite for 300 s instead of failing it.
- **Read build output whole.** Ocelot missed a `-Wmissing-field-initializers` warning by grepping only for errors; in ClowderOS, `make | grep -m5 error` stopped make before it linked, so a stale `tests.exe` ran.
- **A planted-bug script restores each file whatever happens.** ClowderOS's first one crashed and left a bug in the code.
- **Budgets from the first commit.** Mewton added them late: its `CLAUDE.md` had grown to 103 KB, `README.md` to 68 KB, `ROADMAP.md` to 85 KB. Caracal has them already; the docs check makes them hold.

## Decided differently already

- **LF everywhere** (Ocelot, ClowderOS), not Mewton's CRLF: Caracal targets Linux and ClowderOS.
- **The compiler is GCC from MSYS2** (`docs/design/building.md`); ClowderOS chose Clang and lld for its freestanding kernel, which Caracal's compiler isn't.
- **Lessons in `docs/learn/`** instead of Mewton's and ClowderOS's guides: Caracal's readers learn the language, not the compiler.

## Open for the user, now decided

- **The build system:** decided Dec 1 2026, the user's choice: CMake with Ninja, as Ocelot, CMake files only listing (`docs/design/building.md`). Mewton and ClowderOS use make; LLVM's docs link it with CMake's `find_package(LLVM)` ([LLVM: CMake](https://llvm.org/docs/CMake.html)), which decided it.
- **Checked on the dev PC, Dec 1 2026:** MSYS2 has CMake 4.4.4, Ninja 1.13.2, GCC 16.2 and LLVM 23.1.3's run-time libraries, but not LLVM's developer package (headers, CMake files). MSYS2's `mingw-w64-ucrt-x86_64-llvm` is 23.1.6 and lists `lib/cmake/llvm/LLVMConfig.cmake` (seen in a summary of its file list); installing it is a phase 1 step, with the user's go.
