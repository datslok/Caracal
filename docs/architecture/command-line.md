# The command line and settings

Covers: `src/base/settings.h`, `src/base/settings.cpp`, `src/pipeline/`, `src/driver/`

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

## Tests

`tests/settings_test.cpp` walks a sample tree with every kind of field; `tests/command_line_test.cpp` reads command lines against a sample alias table and runs caracal whole; `tests/version_test.cpp` checks the line and that LLVM's version is the one CMake pins; `tests/color_test.cpp` gives the colour order every environment and checks that a pipe and a file are no terminal.
