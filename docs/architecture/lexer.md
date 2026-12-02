# The lexer

Covers: `src/lex/`, `tests/lex_test.cpp`, `tests/lex_speed.cpp`, `tests/messages/lex/`

Text into tokens: the first layer of `compiling.md`'s table. What it reads is decided in `docs/design/names.md`, `docs/design/numbers.md` and `docs/design/syntax.md`; the research behind it in `docs/research/LEXER.md`.

## Tokens and files

- **A token** (`token.h`) is Carbon's 8 bytes, checked by a `static_assert`: 8 bits of kind, 1 bit "space before", 23 bits of payload (a name's `NameId`, a number's `IntegerId`), a 32-bit byte offset. Token lengths sit in a vector beside them, for the underline.
- **Files:** `lexer.h` holds the class, `tokenize.cpp` the loop, `indentation.cpp` blocks and line joining, `names.cpp` names, `numbers.cpp` numbers, `symbols.cpp` operators and superscripts, `keywords.cpp` the keyword list.
- **Lines:** blank lines and comment lines give no tokens; every line ends with an end of line, the last one too, then the end of file. `\r\n` works; a lone CR is `lone-cr`.

## Blocks and brackets

- **Blocks** (`indentation.cpp`, Python's INDENT and DEDENT): a stack of open widths; a line indented deeper gives `blockStart`, a shallower one `blockEnd` per block left, all before the line's first token; blocks still open end at the end of the file. Blank and comment lines say nothing. A width matching no open block is `unmatched-indent`, the line then counting as the block it falls in. A tab is `tab`, once a line, and counts as 4 spaces.
- **Brackets join lines** (`docs/design/syntax.md`): each open bracket keeps its line's width. A line inside goes on if indented more or starting with a closing bracket; any other line ends the brackets opened on lines as deep or deeper, each an `unclosed-bracket` at the bracket plus one zero-length error token for the parser, and starts as a line of its own. A `\` ending a line is `backslash-continuation`; the lines still join, as meant.

## Names and keywords

- **Names** (`docs/design/names.md`): a body of `XID_Start` then `XID_Continue` characters, then subscripts (`₊ ₋` but not `₌ ₍ ₎`), then primes. ASCII names go straight to the interner; others have their look-alikes replaced and go through NFC (quick check first), the work in buffers reused for the whole file. A lone `_` is its own token.
- **Keywords:** each interned once when a file starts; a name's `NameId` indexes a table of kinds, so spotting one is a single lookup.

## Numbers, operators and superscripts

- **Numbers** (`docs/design/numbers.md`): the text runs over digits, letters, `_`, a dot unless a word or a second dot follows (`5.abs()`, `1..5`), and a sign after a base-10 `e`, so `0xFG` or `2x` is one mistake, not two tokens. Then it is read: a whole number in base 10, 16, 2 or 8 becomes a `u64` in `integers`; a decimal (a dot or an exponent) stays text, turned into a value once its type is known, so `0.1` as an `f32` is the nearest `f32`. Every other shape is `bad-number`, with the fix where there is one; past 2^64 - 1 is `number-too-large`.
- **Operators** (`symbols.cpp`): one list, longest first, so `//=` is one token. Each maths symbol is its keyboard twin's token (`≤` is `<=`, `∈` is `in`, `↦` is `=>`); `√` and `∞` are the names `sqrt` and `inf`; the minus sign `−` goes through the look-alike list, so `−=` is `-=`. `∂` and `∇` are `reserved-symbol`; Python's `**` is `wrong-operator`.
- **Superscripts** are a power: `^` with no text of its own, then the exponent from `unicode::superscriptBase`: a number with maybe a minus (`r⁻¹` is `r ^ - 1`) or one letter (`2ⁿ` is `2 ^ n`). Anything else is `bad-power` with the keyboard form (`^(n-1)`); a superscript with no power meaning (`º`) is `unexpected-character`.

## Mistakes

- **Mistakes** are an error token over the text plus a message, and lexing goes on: `unexpected-character` (a whole UTF-8 character), `invalid-utf8` (a run of bad bytes, one message), `bad-name-start` (`_x`, `ₙ`, `′`), `bad-name-end` (`x₁y`, `x′₀`, with the fix), `too-many-marks` (past 30 in a row), `apostrophe-for-prime` (`x'`), `number-too-large` (past 2⁶⁴ − 1). Blocks, brackets, numbers and symbols add their own, named above.
- **No mistake stops the lexer:** each is an error token (or, for a tab or an unmatched indent, which it fully recovers from, a message alone), so later layers see a complete token list and one run reports every mistake.

## Speed

`build/release/lex_speed.exe` lexes a generated file of everyday lines (names, numbers, operators, a block, a comment, a Greek name, `x²`), 15.3 MB and 4.5 million tokens, five times, and prints the best run. Measured Dec 2 2026 on a release build: **about 260 ms, 59 MB/s, 58 ns a token**, so a million lines lex in well under a second. The cost grows with the file's length, once; names outside ASCII alone touch the Unicode tables and NFC.

## Tests

`tests/lex_test.cpp` runs the lexer alone (`lexOnly`) on text and checks kinds, values, lengths and messages; each kind of message also has a `tests/messages/lex/` file, except `invalid-utf8` and `lone-cr`, whose bytes an editor would mangle (`docs/architecture/testing.md`).

- **Not yet:** Python's `%` and the bit operators, undecided, are unexpected characters. The parser reads neither blocks nor operators yet (the `parser` step).
