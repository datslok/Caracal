# Foundations: names, positions, messages

Covers: `src/base/big_integer.h`, `src/base/big_integer.cpp`, `src/base/index.h`, `src/base/text_arena.h`, `src/base/text_arena.cpp`, `src/base/interner.h`, `src/base/interner.cpp`, `src/base/position.h`, `src/base/clock.h`, `src/base/clock.cpp`, `src/base/stage_times.h`, `src/base/stage_times.cpp`, `tests/hand_clock.h`, `src/diagnostics/`, `src/source/`

What every layer of the compiler stands on (`docs/LAYOUT.md`, layers 0 to 2): small numbers instead of pointers, names stored once, a position as one number, and messages collected rather than thrown. Carbon's toolchain is the model (`docs/research/COMPILER_LAYOUT.md`).

## `base/`

- **`Index<Tag>`:** a 32-bit number naming one thing of one kind. Each kind has its own tag (`NameId`, `FileId`), so passing a file's number where a name's is expected doesn't compile.
- **`IndexVector<IndexType, Value>`:** a vector looked up only by its kind of index; `push` hands out 0, 1, 2 in order; `truncate` drops everything past a size, as the parser does with a line it couldn't read.
- **`TextArena`:** text copied into 64 KiB blocks that never move, so a `string_view` into it stays valid; text bigger than a block gets a block of its own size.
- **`Interner`:** `intern("velocity")` gives a `NameId`, the same one each time; `text(id)` gives the text back; `find("print")` gives the number only if the name has been seen, adding nothing. Names are numbered in the order first seen (rule 9). A hash map finds them; it is only looked up, never walked, so its order never reaches the output.
- **`Clock`** (`clock.h`): the one way the compiler reads the time (rule 9): `now()` the wall clock, for the cache's cleaning (`command-line.md`); `stopwatch()` a steady reading that never jumps, for durations. `systemClock()` is the real one; tests pass `tests/hand_clock.h`'s, which moves only when told.
- **`StageTimes`** (`stage_times.h`): how long each stage of a build took, for `--set timeReport=true` (`docs/design/building.md`). `times.time("lexing")` gives a scope that adds its time on leaving; a stage timed twice (the cache, looked in and then written) adds to its first line, so the order is the order stages first ran. Made without a clock it is off, and a scope costs one check.
- **`BigInteger`** (`big_integer.h`): a whole number of any size, exact, for written numbers while compiling (`docs/design/numbers.md`). A value that fits an int64 is held as one, so ordinary numbers cost nothing more; a larger one as 32-bit pieces, lowest first. `+ - *`, Python's `floorDivide` and `floorRemainder`, comparison, `bitLength`, `lowBits` (the value mod 2⁶⁴, how a 64-bit type holds it), `toDouble` (the nearest, ties to even: the top 64 bits with one standing for all below, rounded once) and `toString`. Division goes a bit at a time, plain rather than fast, as the setting `wholeNumberBits` bounds sizes.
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

- **Columns count characters** (the user's choice, `docs/design/errors.md`): `locate` counts the bytes before the position on its line that start a UTF-8 character. The JSON form adds the byte offsets.
- **Finding a place:** a binary search over the files' starts, another over the file's line starts, then a walk along that one line.

## `diagnostics/`

- **`kinds.def`:** every kind of message in one list (Carbon's `kind.def`): its name in the code, its stable name for the JSON form (`cannot-read-file`, never changed once shipped), its severity, and the lesson that teaches it. Each kind has a test that produces it.
- **`Diagnostic`:** a kind, an optional span (none for a message about no place, like a file that can't be read) its text, lowercase with no full stop (`docs/design/errors.md`), its notes and its help lines.
- **`Note`:** another place the message needs, with its words (the call that made a copy, `docs/architecture/checker.md`); no span for words alone ("2 more calls between these").
- **`Help`:** something to do, printed on its own `help:` line ("did you mean `fib`?"); a fact ("the largest is …") stays in the message. A help line may carry a `Fix`: edits (a span and the text put there; an empty span inserts) and how sure it is. `sure` only when the layer went on as if the fix were made: `x'` is then read as `x′`, `**` as `^`, a forgotten `:` as written; `maybe` for guesses.
- **`Collector`:** `report` keeps every message and counts errors, and gives an error a receipt (`Reported`, which only the collector can make: [research](../research/ERROR_RECEIPTS.md)); `hold` gives one for an error told later, a promise kept by `keep` or dropped by `drop` for another receipt, `unkept` counting those still owed; `sorted` gives them by position, those without one first, and messages at one place in the order reported, so the output never depends on which phase ran first (rule 9).

## Printing messages

`printMessages` (`diagnostics/print.cpp`) turns the sorted messages into text in the form `Options` names; the caller writes it and decides colour, knowing where it goes.

- **Places** (`places.h`): the printer asks an interface for a position's file, line, column and line text; `SourceFiles` answers it from the layer above (Carbon's converter), so `diagnostics/` needs no file of its own.
- **The human form,** Rust's shape (`docs/design/errors.md`): `error:` or `warning:` and the message, ` --> file:line:column`, the line with `^^^^` under the span (one `^` for an empty span, every line of a span over several), then each `note:` with its own ` --> ` line and underlined line, then each `help:`, then `lesson:` with the command showing it, each lesson once a run. The gutter fits the largest line of all. A help with a fix shows each line it changes, the edits made, `~` under new text and `+` under an insertion. A blank line ends each message, and a count ends the run: `found 2 errors and 1 warning`.
- **Colour,** when the caller asks (`docs/architecture/command-line.md` decides): ANSI's codes as Rust's *(from memory)*, the severity bold red or yellow, the message bold, the gutter bold blue, `help` and `lesson` bold cyan, fix marks, `note` and its underline bold green; the one-line form paints only the severity and `note`, the JSON form never.
- **Lining up:** a tab is shown as the lexer counts it, 4 spaces; marks are placed by screen width (`unicode::screenWidth`): a combining mark takes no place, Chinese or an emoji two.
- **The JSON form** (`messageFormat=json`, `json.cpp`): one object a line, keys always in the same order, then a summary even for a clean run, so a tool always has a last line to read:

```
{"type":"message","kind":"unknown-name","severity":"error","message":"`prnt` isn't defined","span":{"file":"fib.car","line":7,"column":11,"endLine":7,"endColumn":15,"byteStart":96,"byteEnd":100},"notes":[],"help":[{"message":"did you mean `print`? It's built in","fix":{"sureness":"maybe","edits":[{"span":{…},"text":"print"}]}}],"lesson":"variables"}
{"type":"summary","errors":1,"warnings":0,"errorsShown":1}
```

  Lines and columns count from 1 and bytes from the file's start from 0, each end just past the span, as rustc's. A message about no place has `"span":null`, a help without a fix `"fix":null`; each note is `{"message","span"}`, its span null for none. Quotes, backslashes and control characters are escaped, other characters stay UTF-8, a broken byte becomes U+FFFD. The limit holds here too; `errorsShown` says how many of `errors` were.
- **The one-line form** (`messageFormat=short`): `file:line:column: error: message`, each note a line of its own after it (`file:line:column: note: …`, or `note: …` for no place), no help, no count; a message about no place is `error: message`.
- **The limit** (`maxErrors`, 20; 0 shows every one, as Clang): once that many errors are shown and more exist, nothing after is shown, warnings included, then `error: too many errors (20); fix these and run again, or raise --set maxErrors`. The count still names them all.
- **Settings** (`options.h`): `messageFormat` (human, short, json), `color` (auto, always, never), `maxErrors`, flat in `pipeline::Settings`, as the messages name them.
- **Cost:** grows with the messages shown and the lines they cover, never with the program.

## Cost

- **Interning:** one hash and lookup per name met; a new name adds one copy of its text. Grows with the names in the program.
- **Adding a file:** one pass over its bytes for the line table. Grows with the source's size, once.
- **Locating:** a logarithm of the files and lines, then the line's length; only when a message is printed.
- **Sorting messages:** grows with the messages collected; the limit of 20 caps only those printed.

## Tests

`tests/base_test.cpp`, `tests/diagnostics_test.cpp`, `tests/print_test.cpp`, `tests/source_test.cpp`. Loading writes its own file in the system's temporary folder, so these tests need nothing from the repo.
