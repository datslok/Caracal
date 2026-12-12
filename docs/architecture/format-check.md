# The format check

Covers: `tools/format_check.py`, `tools/test_format_check.py`, `.clang-format`

A Python script that fails when a C++ file of ours does not match `.clang-format`, the code style of `CLAUDE.md` ("Conventions for the compiler's C++"): the one true brace style, braces on every branch, 4 spaces, 120 columns. The hook formats each file Claude writes (`docs/architecture/hooks.md`); this check catches files edited by hand, and the suite runs it. Ported from Ocelot's.

| Command | Does |
|---|---|
| `python -I tools/format_check.py` | Prints each unformatted file as `format: path: does not match .clang-format`; exit code 1 on any |
| `python -I tools/test_format_check.py` | Its tests |

## Which files

**Ours to format:** every `.h` and `.cpp` inside the project, outside `build/`. Caracal keeps no others' code in the repo (rule 12), so there is no other folder to skip. `wants_format` decides it, for this check and for the hook alike. The walk never enters `build/` or `.git/`, so build output costs nothing.

**clang-format** comes from `PATH`, else from MSYS2's `C:\msys64\ucrt64\bin` (`clang_format`, shared with the hook). Not finding it is a problem, never a pass.

**`.clang-format`** keeps adjacent string literals on one line (`BreakAdjacentStringLiterals: false`): a literal split so the next character is not read into a hex escape, `"\xE2\x82" "a"`, must stay as written.

**Long text in code** is built from rows or named strings joined with `+`, never from many adjacent literals: with `BreakAdjacentStringLiterals: false`, clang-format 23 squeezes a run of them onto one line, splits words into three-letter pieces, and a second run changes it again, so the hook and this check disagree. **A word split across literals is refused** (`split_words`): a letter closing one literal and a letter opening the next, only spaces or line breaks between, gives `format: path:line: a word split across string literals; write it as a raw string`. An escape before the quote (`\n`, a hex escape such as `\xAC`) is no word, so it passes. Its one-file part, `split_words_in`, also runs in both format hooks on what they formatted, so a split shows at the edit that made it (`docs/architecture/hooks.md`).

## How it runs

- **In batches:** `clang-format --dry-run --Werror` over 200 files a run, from the repo root, so its complaints name repo paths. One run for all files would be fastest, but a Windows command line holds 32767 characters. Its cost grows with the C++ files, and only while the suite runs.
- **One problem per file,** however many lines are off, in path order.
- **Its complaints are read as UTF-8,** as clang-format writes them, quoting the lines it would change: in Windows' codepage some bytes of Thai or Hindi have no character and stopped Ocelot's check.
- **A failure naming no file** (a bad `.clang-format`, a crash) is a problem with clang-format's own message, so a broken run never passes.

## Tests

`tools/test_format_check.py`, built as the docs check's tests are (`docs/architecture/docs-check.md`), its small repos holding the project's `.clang-format`. They cover which files count, finding clang-format on `PATH` or in MSYS2, formatted and unformatted files, skipped folders, a file past the first batch, clang-format missing or failing, a word split across string literals, and a complaint quoting text beyond Latin.
