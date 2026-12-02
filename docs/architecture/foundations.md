# Foundations: names, positions, messages

Covers: `src/base/index.h`, `src/base/text_arena.h`, `src/base/text_arena.cpp`, `src/base/interner.h`, `src/base/interner.cpp`, `src/base/position.h`, `src/diagnostics/`, `src/source/`

What every layer of the compiler stands on (`docs/LAYOUT.md`, layers 0 to 2): small numbers instead of pointers, names stored once, a position as one number, and messages collected rather than thrown. Carbon's toolchain is the model (`docs/research/COMPILER_LAYOUT.md`).

## `base/`

- **`Index<Tag>`:** a 32-bit number naming one thing of one kind. Each kind has its own tag (`NameId`, `FileId`), so passing a file's number where a name's is expected doesn't compile.
- **`IndexVector<IndexType, Value>`:** a vector looked up only by its kind of index; `push` hands out 0, 1, 2 in order; `truncate` drops everything past a size, as the parser does with a line it couldn't read.
- **`TextArena`:** text copied into 64 KiB blocks that never move, so a `string_view` into it stays valid; text bigger than a block gets a block of its own size.
- **`Interner`:** `intern("velocity")` gives a `NameId`, the same one each time; `text(id)` gives the text back; `find("print")` gives the number only if the name has been seen, adding nothing. Names are numbered in the order first seen (rule 9). A hash map finds them; it is only looked up, never walked, so its order never reaches the output.
- **`Position` and `Span`** (`position.h`): see below; here because `diagnostics/` sits below `source/`.

## Positions

A position is one 32-bit number across every loaded file: each file takes the next stretch, one number per byte and one for its end, so "expected an expression" at the very end of a file has a place. A position alone says which file and where, a token stays small, and sorting messages is comparing numbers. All files together are limited to 4 GiB; past that, `source-too-large`.

## `source/`

`SourceFiles` holds every loaded file: its name as given (`fib.car`), its text and its table of line starts, built once as it is added.

| Call | Does |
|---|---|
| `load(path, collector)` | Reads a file; a missing file, a folder or a failed read is a `cannot-read-file` message and no `FileId` |
| `add(name, text, collector)` | Text that isn't on disk: tests, later the REPL |
| `position(file, offset)` | A byte of a file as a position |
| `locate(position)` | The file, line and column, from 1 |
| `lineText(file, line)` | A line as written, without `\n` or `\r\n` |

- **Columns count characters** (the user's choice, `docs/design/errors.md`): `locate` counts the bytes before the position on its line that start a UTF-8 character. The JSON form will add the byte offset.
- **Finding a place:** a binary search over the files' starts, another over the file's line starts, then a walk along that one line.

## `diagnostics/`

- **`kinds.def`:** every kind of message in one list (Carbon's `kind.def`): its name in the code, its stable name for the JSON form (`cannot-read-file`, never changed once shipped), its severity. Each kind has a test that produces it.
- **`Diagnostic`:** a kind, an optional span (none for a message about no place, like a file that can't be read) its text, lowercase with no full stop (`docs/design/errors.md`), and its help lines.
- **`Help`:** something to do, printed on its own `help:` line ("did you mean `fib`?"); a fact ("the largest is …") stays in the message. A help line may carry a `Fix`: edits (a span and the text put there; an empty span inserts) and how sure it is. `sure` only when the layer went on as if the fix were made: `x'` is then read as `x′`, `**` as `^`, a forgotten `:` as written; `maybe` for guesses.
- **`Collector`:** `report` keeps every message and counts errors; `sorted` gives them by position, those without one first, and messages at one place in the order reported, so the output never depends on which phase ran first (rule 9).
- **Still to come** (`diagnostics-forms`): printing in Rust's shape, the JSON form, colour, the limit of 20.

## Cost

- **Interning:** one hash and lookup per name met; a new name adds one copy of its text. Grows with the names in the program.
- **Adding a file:** one pass over its bytes for the line table. Grows with the source's size, once.
- **Locating:** a logarithm of the files and lines, then the line's length; only when a message is printed.
- **Sorting messages:** grows with the messages, which the limit of 20 will cap.

## Tests

`tests/base_test.cpp`, `tests/diagnostics_test.cpp`, `tests/source_test.cpp`. Loading writes its own file in the system's temporary folder, so `tests.exe` needs nothing from the repo.
