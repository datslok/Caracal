# The command line and settings

Covers: `src/base/settings.h`, `src/base/settings.cpp`, `src/pipeline/`, `src/driver/`, `tests/process_helpers.cpp`

How `caracal` reads its command line and sets its settings: every setting by `--set name=value`, with a few aliases as data (the user's choice, `docs/design/building.md`, "The command line"). The one settings struct is rule 5's.

| Command | Does |
|---|---|
| `caracal --version` | `caracal 0.1.0 (LLVM 23.1.3)`: Caracal's version from CMake's `project()`, LLVM's from the library itself |
| `caracal --help`, or nothing | The commands, `--set` and each alias with the `--set` it means |
| `caracal settings` | Every setting as `name = value  (what it takes)  what it does` |
| `--set name=value` | Sets one setting, with any command; the value is everything after the first `=` |

A problem prints as `caracal: ...` on the error stream, every one of them, not only the first; then the exit code is 1.

## One description, many visitors

`base::SettingsVisitor` (`src/base/settings.h`, ported from Ocelot's without its sliders and live changes): each settings struct has a `visit()` beside it naming its fields once, with a camelCase name, what it does and its limits. Nested structs are groups, joined with dots (`codegen.optimise`).

- **Setting** (`applySettings`): one walk per `--set`, which finds the field by its dotted name and reads the value as the field's kind takes it: `true` or `false`; a whole number within the limits, no spaces or trailing characters; text up to its byte limit; one of a choice's names, exactly. A value refused leaves the field as it was. Assignments apply in order, so the last for a setting wins. A walk per assignment costs settings times assignments, a handful each.
- **Listing** (`listSettings`): one walk, a line per field, in `visit()`'s order (rule 9).
- **Whole numbers** are seen as `int64`; a field's limits are narrowed to what its type holds, so 256 for a byte is refused, never cut.

## The layers

- **`base/`**: the visitor, applying and listing; it knows no setting.
- **`pipeline/`**: `pipeline::Settings`, the one struct (`docs/LAYOUT.md`), with each layer's options as a group as the layers arrive. So far `runName` (text, at most 64 bytes): Claude's runs are named `claude`, so the Stop hook tells them from the user's (`docs/architecture/hooks.md`); and `optimize` (0 to 3, default 2), `codegen::Options`, flat rather than a group so it reads `--set optimize=0` (`docs/architecture/compiling.md`); and `messageFormat`, `color` and `maxErrors`, `diagnostics::Options`, flat too, as the messages name them (`docs/architecture/foundations.md`).
- **`driver/`**: `parseCommandLine` reads the words into a command, assignments and problems; `aliases` is the table of short flags, each one row (empty until `-O` comes with code generation); `runCaracal` does a whole run and returns what to print and the exit code, so `main` only prints and tests run caracal whole.

`driver` links LLVM's shared library (`libLLVM-23.dll`): `caracal.exe` runs with `C:\msys64\ucrt64\bin` on `PATH` (`docs/architecture/build.md`).

## Colour

`driver/color.cpp` decides whether messages on standard error get colour (`docs/design/errors.md`); the printer only paints when told.

- **The order** (`colorChoice`, pure, so tests give it any environment): `--set color=always` or `never`; then `NO_COLOR`, then `FORCE_COLOR`, each only when set and not empty; `TERM=dumb` off; otherwise the terminal decides.
- **Is it a terminal?** (`terminalKind`): Windows' console is a character device whose mode can be read; MSYS2's and Cygwin's terminal is a pipe named `\msys-…-pty…`, as Rust, Git and Go test it; anything else, a file or an agent's pipe, is not.
- **The console's colour codes** are turned on with `ENABLE_VIRTUAL_TERMINAL_PROCESSING`; an old Windows refuses, and the messages stay plain unless colour was forced.
- **Not yet called:** `standardErrorGetsColor` joins it all for `caracal run` and `build` (`run-command`), whose tests run it end to end.

## Starting a program

`driver/start_program.cpp` starts a built program and waits for it, for `caracal run` and for the tests' `runProgram` alike (`docs/design/building.md`; research: `docs/research/RUN_COMMAND.md`).

- **A job object** with `JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE`: the program starts suspended, joins the job, then runs. Whatever it starts joins too, and all of it ends when the job's handle closes: when the run is over, or when caracal itself is killed (rule 11).
- **The timeout** (`timeoutMilliseconds`, 0 for none) is the wait's limit; past it the whole job is ended, and the ending says `timedOut`.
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
| `tmp/<process>-<count>/` | A run's work folder while it builds |
| `cleaned` | When the last cleaning ran, by the clock |

- **The key** hashes the shaping (all that makes the program besides its sources: compiler, LLVM, settings, the source's printed name) and the source's absolute path; it names the list.
- **The fingerprint** hashes the shaping and each source's contents, not its path, so one program kept in two folders is stored once. Both are BLAKE3 from LLVM, 128 bits as 32 hex characters.
- **Looking (`open`):** takes the key's lock (`LockFileEx`; a second run of one program waits, then finds it), then checks each listed source. A source is read and hashed only when its size or time differ from the list's, or its time was untrusted. The fingerprint comes from the sources as they are now, so a source changed back finds its earlier program. A hit with changed times rewrites the list, so the next run reads nothing.
- **Zig's guard:** the lock file is written as the run starts, and its time is the build's. A source whose time is not older is recorded as 0, never trusted, so a change within the same tick can't hide. Times are read through Windows, to 100 ns: libstdc++'s `std::filesystem` gives whole seconds on Windows (measured), which would make every quick edit-and-run read its source again.
- **Storing (`store`):** the sources' texts as the compiler read them are hashed, never the files again, so a file changed after the build is never recorded as built. The work folder is renamed to its fingerprint; when one is there already, it is used and the work folder goes. An entry dropped without storing takes its work folder with it.
- **Used and cleaned** (`markUsedEvery`, `cleanEvery`, `workFolderLeftAfter`): a hit marks its program and list used, at most once an hour; `cleanIfDue` runs at most once a day, deleting programs and lists unused for `keepDays` days and work folders a day old. A program still running can't be deleted and stays for next time.
- **Cost:** a run looks at its sources' sizes and times, reads only the changed ones, and writes nothing on most hits; cleaning looks at the cache once a day.

## Tests

`tests/program_cache_test.cpp` drives the cache with a fake clock and Windows' file times: found once built, changed sources, the size-and-time shortcut and Zig's guard on both sides, a source changed back, shaping, two folders sharing a program, a second run waiting on the lock, cleaning by age and at most daily, work folders.

`tests/start_program_test.cpp` runs Windows' `cmd.exe`, which exits with any code and starts programs of its own: whole exit codes, a timeout and a program left running each ending its grandchild, streams to files, a missing program, crash names and the console handler's answers.

`tests/settings_test.cpp` walks a sample tree with every kind of field; `tests/command_line_test.cpp` reads command lines against a sample alias table and runs caracal whole; `tests/version_test.cpp` checks the line and that LLVM's version is the one CMake pins; `tests/color_test.cpp` gives the colour order every environment and checks that a pipe and a file are no terminal.
