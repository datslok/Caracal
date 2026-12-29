# The command line and settings

Covers: `src/base/settings.h`, `src/base/settings.cpp`, `src/pipeline/`, `src/driver/`, `tests/process_helpers.cpp`, `tools/embed_lessons.py`, `tools/test_embed_lessons.py`

How `caracal` reads its command line and sets its settings: every setting by `--set name=value`, with a few aliases as data (the user's choice, `docs/design/building.md`, "The command line"). The one settings struct is rule 5's.

| Command | Does |
|---|---|
| `caracal run fib.car` | Builds the program through the cache, or finds it there, and runs it; its exit code is the program's (below) |
| `caracal build fib.car` | The same build, then the program copied to `fib.exe` in the current folder, or to `--set output=path` (`-o path`) |
| `caracal learn`, `caracal learn loops` | The lessons' names and titles; one lesson as text (`learn.cpp`) |
| `caracal --version` | `caracal 0.1.0 (LLVM 23.1.3)`: Caracal's version from CMake's `project()`, LLVM's from the library itself |
| `caracal --help`, or nothing | The commands, `--set` and each alias with the `--set` it means |
| `caracal settings` | Every setting as `name = value  (what it takes)  what it does` |
| `--set name=value` | Sets one setting, with any command; the value is everything after the first `=` |

A problem prints as `caracal: ...` on the error stream, every one of them, not only the first; then the exit code is 1. caracal's text goes out through `write_text.cpp`: to a console as characters (`WriteConsoleW`), as its old code page would show other letters for Greek ones; to a file or a pipe as plain bytes, lines ending in `\n` alone, as its programs' do.

**The lessons** are put inside `caracal` when it is built: `tools/embed_lessons.py` turns the files listed in `src/driver/CMakeLists.txt` into a source; a test compares them with `docs/learn/`. `terminalText` knows only the Markdown the lessons use. Which lesson a message names is a column of `diagnostics/kinds.def`; a test checks each exists.

## How `run` and `build` end

| Exit code | When | Printed by caracal |
|---|---|---|
| 0, or the program's own | The program ended by itself | Nothing |
| 1 | Mistakes in the code, a bad setting or file, a cache that can't be used | The messages, in the chosen form and colour |
| 101 | A run-time error | Nothing; the program printed its own message |
| 102 | The program ended, but leaked on the checked heap ([allocator.md](allocator.md)) | Nothing; the program printed the report |
| 124 | `--set timeout=N` stopped the program and all it started | `caracal: fib.car was stopped after N seconds (--set timeout=N)` |
| A crash's, whole | Windows ended the program (`0xC0000005`); running out of stack is no crash but a run-time error, 101 | `caracal: fib.car crashed: STATUS_ACCESS_VIOLATION (0xC0000005)` |

- **The source's printed name** (`run.cpp`, `shownSource`): the typed path made relative to the folder `caracal` runs in, lexically, or as typed on another drive (`docs/design/errors.md`); messages and the program's call stack use it.
- **A build** (`run.cpp`, `buildCached`): the cache is cleaned if due, then looked in by a key whose shaping is Caracal's and LLVM's versions, the running compiler's size and time (so a rebuilt caracal never reuses an older one's programs), the settings of `lex/`, `check/`, `lower/` and `codegen/` as their own `visit`s list them (a new setting joins by itself), and the source's printed name. On a miss the program is built into the entry's work folder and stored with the sources' texts as the compiler read them.
- **Messages:** printed with `printMessages`, coloured when `standardErrorGetsColor` says so. With a program they are warnings, written out before it starts, so they come before its output. A program found in the cache gives none (an open question, `docs/DESIGN.md`).
- **The cache's lock** is let go before the program starts, so a second run of it isn't kept waiting.

## One description, many visitors

`base::SettingsVisitor` (`src/base/settings.h`, ported from Ocelot's without its sliders and live changes): each settings struct has a `visit()` beside it naming its fields once, with a camelCase name, what it does and its limits. Nested structs are groups, joined with dots (`cache.keepDays`).

- **Setting** (`applySettings`): one walk per `--set`, which finds the field by its dotted name and reads the value as the field's kind takes it: `true` or `false`; a whole number within the limits, no spaces or trailing characters; text up to its byte limit; one of a choice's names, exactly. A value refused leaves the field as it was. Assignments apply in order, so the last for a setting wins. A walk per assignment costs settings times assignments, a handful each.
- **Listing** (`listSettings`): one walk, a line per field, in `visit()`'s order (rule 9).
- **Whole numbers** are seen as `int64`; a field's limits are narrowed to what its type holds, so 256 for a byte is refused, never cut.

## The layers

- **`base/`**: the visitor, applying and listing; it knows no setting.
- **`pipeline/`**: `pipeline::Settings`, the one struct (`docs/LAYOUT.md`), with each layer's options, flat, and the group `cache`. It holds `runName` (text, at most 64 bytes): Claude's runs are named `claude`, so the Stop hook tells them from the user's (`docs/architecture/hooks.md`); `timeout` (seconds, 0 to a week, 0 for none), `output` (a path), `timeReport` (true or false) and the group `cache` (`cache.use`, true or false; `cache.folder`, empty for the folder per user; `cache.keepDays`, 1 to 3650, default 5), for `run` and `build`; `wholeNumberBits` (`lex::Options`, 64 to 65536, default 4096), flat, how large a written whole number may grow while compiling (`lexer.md`); `maxCallNotes` (`check::Options`, 0 to 1000000, default 10, 0 for all), flat, how many calls an error inside a copy names (`checker.md`); `maxCopyDepth` (1 to 100000, default 128) and `maxTypeDepth` (1 to 16, default 3), flat, how many copies of one function a chain of calls may hold and how deep a type in a message shows tuples (`checker.md`); `stackOverflowRoomKilobytes` (`lower::Options`, 8 to 1024, default 32), flat, the room kept for the message when the stack runs out (`runtime.md`); `largestValueBytes` (default 32) and `largestValueNumbers` (default 8), both 0 to 1048576, past which a struct goes by address ([large-structs.md](large-structs.md)); `showWindows` (default true) and `windowFrames` (default 0, for never), a window seen, and closed by itself after so many frames ([desktop-window.md](desktop-window.md)); `freeLists` (default true) and `leakStacks` (default false), for trying the leak report and for its calls (`allocator.md`); `checkedHeap` (true or false), flat, the heap's checks and leak report, which `defaultSettings` turns off for `build` before any `--set` (`allocator.md`); and `optimize` (0 to 3, default 2), `checkLoopsAhead` (true or false) and `largestLoopCopied` (0 to 1000000, default 300) ([checks-ahead.md](checks-ahead.md)), `processor` (`x86-64-v2`, `-v3`, `-v4`) and `stackMegabytes` (1 to 1024, default 8), `codegen::Options`, flat rather than a group so it reads `--set optimize=0` (`docs/architecture/compiling.md`); and `messageFormat`, `color` and `maxErrors`, `diagnostics::Options`, flat too, as the messages name them (`docs/architecture/foundations.md`).
- **`driver/`**: `parseCommandLine` reads the words into a command, its file (`run` and `build` take one), assignments and problems; `aliases` is the table of short flags, each one row: so far `-o`, whose empty value means it takes the next word (`-o game.exe` is `--set output=game.exe`); `runCaracal` does a whole run and returns what to print and the exit code, so `main` only prints and tests run caracal whole.

`driver` links LLVM's shared library (`libLLVM-23.dll`): `caracal.exe` runs with `C:\msys64\ucrt64\bin` on `PATH` (`docs/architecture/build.md`).

## Colour

`driver/color.cpp` decides whether messages on standard error get colour (`docs/design/errors.md`); the printer only paints when told.

- **The order** (`colorChoice`, pure, so tests give it any environment): `--set color=always` or `never`; then `NO_COLOR`, then `FORCE_COLOR`, each only when set and not empty; `TERM=dumb` off; otherwise the terminal decides.
- **Is it a terminal?** (`terminalKind`): Windows' console is a character device whose mode can be read; MSYS2's and Cygwin's terminal is a pipe named `\msys-…-pty…`, as Rust, Git and Go test it; anything else, a file or an agent's pipe, is not.
- **The console's colour codes** are turned on with `ENABLE_VIRTUAL_TERMINAL_PROCESSING`; an old Windows refuses, and the messages stay plain unless colour was forced.
- **`standardErrorGetsColor`** joins it all for `caracal run` and `build`, whose tests run it end to end.

## Starting a program

`driver/start_program.cpp` starts a built program and waits for it, for `caracal run` and for the tests' `runProgram` alike (`docs/design/building.md`; research: `docs/research/RUN_COMMAND.md`).

- **A job object** with `JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE`: the program starts suspended, joins the job, then runs. Whatever it starts joins too, and all of it ends when the job's handle closes: when the run is over, or when caracal itself is killed (rule 11).
- **The timeout** (`timeoutMilliseconds`, 0 for none) is the wait's limit; past it the whole job is ended, and the ending says `timedOut`.
- **`onWait`**, when given, is told before each wait what is waited for ("Windows to start fib.exe", "fib.exe to end", "fib.exe to end after it was stopped at its limit"): the tests record it, so a hung test says where (`docs/architecture/testing.md`); `caracal run` leaves it empty.
- **Ctrl-C is the program's:** while waiting, caracal's console handler answers Ctrl-C and Ctrl-Break as handled, so caracal lives on and reports how the program ended (Cargo's and Odin's way); closing the console still ends both.
- **Standard streams:** copies of caracal's own, or of the handles given, made inheritable and passed in Windows' inherit list, so the program gets those three and no other handle caracal holds (a cache lock, a test's file).
- **The exit code is kept whole,** 32 bits; `crashName` names Windows' crash codes from Windows' header ntstatus.h (`STATUS_ACCESS_VIOLATION` for `0xC0000005`), as Cargo does.
- **A program that can't start** gives a `startProblem` with Windows' own words, in English when installed, else its error number.

## The cache of built programs

`driver/program_cache.cpp` keeps what `caracal run` builds, one folder per user (`defaultCacheFolder`, `%LOCALAPPDATA%\caracal`), Zig's design (`docs/design/building.md`; research: `docs/research/RUN_COMMAND.md`).

| In the cache | Holds |
|---|---|
| `h/<key>.txt` | A key's list: a line per source read, `size time hash path` |
| `h/<key>.lock` | The key's lock, held while a run looks and builds |
| `o/<fingerprint>/` | One program and what its build left beside it |
| `l/<shaping's hash>/` | Compiled libraries, written once a shaping (`docs/design/building.md`): so far the runtime's `runtime.lib` |
| `tmp/<process>-<count>/` | A run's work folder while it builds, or a library being written |
| `cleaned` | When the last cleaning ran, by the clock |

- **The key** hashes the shaping (all that makes the program besides its sources: compiler, LLVM, settings, the source's printed name) and the source's absolute path; it names the list.
- **The fingerprint** hashes the shaping and each source's contents, not its path, so one program kept in two folders is stored once. Both are BLAKE3 from LLVM, 128 bits as 32 hex characters.
- **Looking (`open`):** takes the key's lock (`LockFileEx`; a second run of one program waits, then finds it), then checks each listed source. A source is read and hashed only when its size or time differ from the list's, or its time was untrusted. The fingerprint comes from the sources as they are now, so a source changed back finds its earlier program. A hit with changed times rewrites the list, so the next run reads nothing. With `cache.use=false` nothing is looked for, so the program is built again and then stored as any.
- **Zig's guard:** the lock file is written as the run starts, and its time is the build's. A source whose time is not older is recorded as 0, never trusted, so a change within the same tick can't hide. Times are read through Windows, to 100 ns: libstdc++'s `std::filesystem` gives whole seconds on Windows (measured), which would make every quick edit-and-run read its source again.
- **Storing (`store`):** the sources' texts as the compiler read them are hashed, never the files again, so a file changed after the build is never recorded as built. The work folder is renamed to its fingerprint; when one is there already, it is used and the work folder goes. An entry dropped without storing takes its work folder with it.
- **Libraries (`library`):** on a miss, `run.cpp` asks `compiledLibraries` (`libraries.cpp`) for the libraries a build links, shaped by the compiler alone (`compilerShaping`: Caracal's and LLVM's versions, the running compiler's size and time), as the runtime's C++ ignores the settings. One there at its full size is used; otherwise it is written into the cache's tmp folder and renamed into place (`MoveFileExW`), so no run sees half a file. Only a cut-short file is replaced: replacing a whole one that another run had just put there left it unopenable for a moment, and a run reading it got nothing (2 runs in 25 of a test of eight at once); now that rename is refused and the other run's file used.
- **Used and cleaned** (`markUsedEvery`, `cleanEvery`, `workFolderLeftAfter`): a hit marks its program and list used, and a library found its file, at most once an hour; `cleanIfDue` runs at most once a day, deleting programs, lists and libraries unused for `keepDays` days and work folders a day old. A program still running can't be deleted and stays for next time; a file another run takes away meanwhile is passed by, and folders go through `deleteAll`, as libstdc++'s `remove_all` can loop for ever on one another run deletes too.
- **Cost:** a run looks at its sources' sizes and times, reads only the changed ones, and writes nothing on most hits; cleaning looks at the cache once a day.

## The time report

`--set timeReport=true` makes `caracal run` and `build` time each stage (`base::StageTimes`, `foundations.md`): `cache` (cleaning, looking in, the runtime's library, storing), then the pipeline's `reading`, `lexing`, `parsing`, `checking` and `lowering`, and `codegen/`'s `LLVM` (optimising and machine code), `stack table` and `linking` (import libraries and lld). `driver/time_report.cpp` writes the table (its lines from `timeTable`, which `tests/compile_speed.cpp` prints too), or one JSON object with `messageFormat=json`, ahead of the messages, so the JSON summary stays the last line. A program found in the cache says so, its only stage the cache. A build that stops at a mistake reports the stages it ran.

## Tests

`tests/run_command_test.cpp` runs the real `caracal.exe` from a folder of its own with a cache of its own, never the user's: what a program prints, each ending's exit code and line (a run-time error, mistakes, a timeout, a crash, a missing file), messages' colour and JSON form, a second run found in the cache, a setting making another program, `build` into the current folder and to `-o`, `\n` line endings, and the time report's stages, its cache line, its stop at a mistake and its JSON's place. `tests.exe` depends on `caracal.exe`, so building one builds both.

`tests/program_cache_test.cpp` drives the cache with a hand clock and Windows' file times: found once built, changed sources, the size-and-time shortcut and Zig's guard on both sides, a source changed back, shaping, two folders sharing a program, a second run waiting on the lock, cleaning by age and at most daily, work folders; libraries written once, by shaping, a cut-short one written again, eight runs at once each getting the whole file, and their cleaning.

`tests/start_program_test.cpp` runs Windows' `cmd.exe`, which exits with any code and starts programs of its own: whole exit codes, a timeout and a program left running each ending its grandchild, streams to files, a missing program, crash names and the console handler's answers.

`tests/time_report_test.cpp` checks the table and JSON from times a hand clock sets; `tests/stage_times_test.cpp` the timer itself.

`tests/settings_test.cpp` walks a sample tree with every kind of field; `tests/command_line_test.cpp` reads command lines against a sample alias table and runs caracal whole; `tests/version_test.cpp` checks the line and that LLVM's version is the one CMake pins; `tests/color_test.cpp` gives the colour order every environment and checks that a pipe and a file are no terminal.
