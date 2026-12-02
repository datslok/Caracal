# From a .car file to an .exe

Covers: `src/lex/`, `src/parse/`, `src/program/`, `src/check/`, `src/lower/`, `src/codegen/`, `src/pipeline/build.h`, `src/pipeline/build.cpp`

How `print(42)` becomes a Windows program, through every layer of `docs/LAYOUT.md`. Each layer is at its smallest so far (phase 2's `print-42` step); the later steps of `ROADMAP.md` widen them one by one. The foundations they stand on (names, positions, messages): `foundations.md`.

| Layer | In | Out | So far |
|---|---|---|---|
| `lex/` | A file's text | Tokens, 8 bytes each | Everything the language has decided: names, keywords, blocks, numbers, operators, superscripts |
| `parse/` | Tokens | A flat tree, children first | A line holds one expression: a name or number, then calls `(argument)` |
| `check/` | The tree | `program/`'s data | `print` with one whole number |
| `lower/` | `program/` | LLVM's code, the imports | `print` of an i64, the entry, three kernel32 calls |
| `codegen/` | LLVM's code | An `.exe` | Optimising, an object file, import libraries, lld |

`pipeline::buildProgram` runs them in order. Lexing, parsing and checking each go on after a mistake, so one run reports every mistake they find; no program is built while there are errors.

## `lex/`

- **A token** (`token.h`) is Carbon's 8 bytes, checked by a `static_assert`: 8 bits of kind, 1 bit "space before", 23 bits of payload (a name's `NameId`, a number's `IntegerId`), a 32-bit byte offset. Token lengths sit in a vector beside them, for the underline.
- **Lines:** blank lines and comment lines give no tokens; every line ends with an end of line, the last one too, then the end of file. `\r\n` works; a lone CR is `lone-cr`.
- **Blocks** (`indentation.cpp`, Python's INDENT and DEDENT): a stack of open widths; a line indented deeper gives `blockStart`, a shallower one `blockEnd` per block left, all before the line's first token; blocks still open end at the end of the file. Blank and comment lines say nothing. A width matching no open block is `unmatched-indent`, the line then counting as the block it falls in. A tab is `tab`, once a line, and counts as 4 spaces.
- **Brackets join lines** (`docs/design/syntax.md`): each open bracket keeps its line's width. A line inside goes on if indented more or starting with a closing bracket; any other line ends the brackets opened on lines as deep or deeper, each an `unclosed-bracket` at the bracket plus one zero-length error token for the parser, and starts as a line of its own. A `\` ending a line is `backslash-continuation`; the lines still join, as meant.
- **Files:** `lexer.h` holds the class, `tokenize.cpp` the loop, `indentation.cpp` blocks and line joining, `names.cpp` names, `numbers.cpp` numbers, `symbols.cpp` operators and superscripts, `keywords.cpp` the keyword list.
- **Names** (`docs/design/names.md`): a body of `XID_Start` then `XID_Continue` characters, then subscripts (`₊ ₋` but not `₌ ₍ ₎`), then primes. ASCII names go straight to the interner; others have their look-alikes replaced and go through NFC (quick check first), the work in buffers reused for the whole file. A lone `_` is its own token.
- **Keywords:** each interned once when a file starts; a name's `NameId` indexes a table of kinds, so spotting one is a single lookup.
- **Mistakes** are an error token over the text plus a message, and lexing goes on: `unexpected-character` (a whole UTF-8 character), `invalid-utf8` (a run of bad bytes, one message), `bad-name-start` (`_x`, `ₙ`, `′`), `bad-name-end` (`x₁y`, `x′₀`, with the fix), `too-many-marks` (past 30 in a row), `apostrophe-for-prime` (`x'`), `number-too-large` (past 2⁶⁴ − 1).
- **Numbers** (`docs/design/numbers.md`): the text runs over digits, letters, `_`, a dot unless a word or a second dot follows (`5.abs()`, `1..5`), and a sign after a base-10 `e`, so `0xFG` or `2x` is one mistake, not two tokens. Then it is read: a whole number in base 10, 16, 2 or 8 becomes a `u64` in `integers`; a decimal (a dot or an exponent) stays text, turned into a value once its type is known, so `0.1` as an `f32` is the nearest `f32`. Every other shape is `bad-number`, with the fix where there is one; past 2^64 - 1 is `number-too-large`.
- **Operators** (`symbols.cpp`): one list, longest first, so `//=` is one token. Each maths symbol is its keyboard twin's token (`≤` is `<=`, `∈` is `in`, `↦` is `=>`); `√` and `∞` are the names `sqrt` and `inf`; the minus sign `−` goes through the look-alike list, so `−=` is `-=`. `∂` and `∇` are `reserved-symbol`; Python's `**` is `wrong-operator`.
- **Superscripts** are a power: `^` with no text of its own, then the exponent from `unicode::superscriptBase`: a number with maybe a minus (`r⁻¹` is `r ^ - 1`) or one letter (`2ⁿ` is `2 ^ n`). Anything else is `bad-power` with the keyboard form (`^(n-1)`); a superscript with no power meaning (`º`) is `unexpected-character`.
- **Not yet:** Python's `%` and the bit operators, undecided, are unexpected characters. The parser reads neither blocks nor operators yet (the `parser` step). The parser doesn't read blocks yet (the `parser` step).

## `parse/`

- **The tree** (`tree.h`): one vector of 8-byte nodes in postorder. `print(42)` is `name callStart integer call statement`.
- **A loop and a stack of states,** never recursion, so `f(f(f(…)))` nested 100,000 deep parses.
- **A line it can't read** gives one message (`expected-expression`, `expected-closing-bracket`, `expected-end-of-line`), the rest of the line is skipped, and what was built of it is dropped: the statement node is marked with the error and has no children, so the tree keeps its shape. An error token from the lexer adds no second message.

## `check/` and `program/`

- **The checker** reads the tree front to back with a stack of operands: an integer, nothing (a call with no value), the function `print`, an error.
- **No cascades:** an error operand is accepted in silence by every later check, so `print(prnt(1))` gives one message.
- **Its messages:** `unknown-name`, `not-callable`, `wrong-argument-count`, `wrong-argument-type`, `number-too-large` (past the largest i64).
- **`program/`** is plain data: values (an i64 constant so far) and the script's top-level statements, in the order they run.

## `lower/`

- **The entry** is `caracalStart` (`lower::entryName`): no C runtime's `mainCRTStartup`. It runs the statements, then `ExitProcess(0)`.
- **`print` of an i64** is LLVM code of our own: digits written backwards into a 24-byte buffer by remainders of 10, the magnitude divided unsigned so the most negative i64 prints too, then one write.
- **Every call into Windows is in `windows_calls.cpp`** (the user's choice, `docs/design/building.md`): `GetStdHandle`, `WriteFile`, `ExitProcess` from kernel32, each declared `dllimport` when first used and listed as an import, in that order (rule 9).
- **Plain bytes** for now; `WriteConsoleW` for a console comes with text.

## `codegen/`

- **The target** is `x86_64-pc-windows-msvc` for any x86-64 processor (`x86-64`); newer instructions wait for measuring.
- **`optimize`** (`codegen::Options`, `--set optimize=0` to `3`, default 2): LLVM's new pass manager at that level, then machine code into `<name>.obj` in the work folder. The LLVM code is verified first; broken code is a compiler bug, thrown.
- **Import libraries** are written by LLVM from the import list (`writeImportLibrary`), one per system library: no Windows SDK.
- **`link.cpp` is the one place lld is called,** as a library: `/entry:caracalStart /subsystem:console /machine:x64 /nodefaultlib /Brepro`. A failed link is a `link-failed` message holding lld's own words. lld that crashed can't run again, so a second link after that throws.
- **The result** for `print(42)` imports only kernel32 and is identical build after build (lld's /Brepro hashes the file for its time stamp).

## Cost

Lexing, parsing and checking grow with the source's size, once each. Lowering grows with the statements. LLVM's optimiser and lld dominate a build of a small program; the compile time is measured from the `fib-milestone` step on.

## Tests

`tests/lex_test.cpp`, `parse_test.cpp`, `check_test.cpp` run the front end on text (`tests/compile_helpers.h`) and check each message's line, column, kind, text and underline length. `tests/build_test.cpp` builds programs into a fresh temporary folder, runs them with a timeout (`tests/process_helpers.h`) and checks what they print, that two builds are identical, and that only kernel32 is imported.
