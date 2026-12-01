# The lexer: text into tokens

How Carbon, Zig, Python, Rust, Swift, Julia and Nim turn source text into tokens, read on Dec 1 2026 for Caracal's `lex/` layer ([layout](../LAYOUT.md)) and phase 2's `caracal run fib.car`. Marked [checked] where Claude ran the check itself (Python 3.13 with Unicode 15.1, and the Unicode 18.0 data files); the rest is linked to the page or source file read.

## Carbon: a token is 8 bytes

Carbon's lexer fills a `TokenizedBuffer` ([header](https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/toolchain/lex/tokenized_buffer.h)):

- **A token is a small number,** a `TokenIndex` into a vector, never a pointer.
- **Each token's record is 8 bytes** ([token_info.h](https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/toolchain/lex/token_info.h)), enforced by a `static_assert`: 8 bits of kind, 1 bit "space before it", 23 bits of payload, and a 32-bit byte offset into the file. The payload's meaning depends on the kind: an identifier's interned number, a literal's value number, or the index of the matching bracket.
- **Values live elsewhere,** in shared value stores: `IdentifierId`, `IntId`, `RealId`, `StringLiteralValueId`. Each name is stored once.
- **Lines are a table,** `LineInfo { start, indent }`: where each line starts and where its first non-space character is. A token keeps only its byte offset; line and column are found from the table when asked.
- **Extra arrays built after lexing:** a flat array of kinds and one of "space before" flags, because "the lexer's token emission is hot enough that even a few extra instructions there cost more than the pass".
- **Brackets always match.** A missing bracket gets a "recovery" token, placed by a search that uses indentation as evidence, so "the lexer's output should always have matched brackets, even with invalid code" ([lex.md](https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/toolchain/docs/lex.md)).

How it is fast ([lex.cpp](https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/toolchain/lex/lex.cpp)):

- **A table of 256 functions,** one per first byte; each lexes its token and tail-calls the next (`[[clang::musttail]]`). Bytes with no handler go to the error handler.
- **SIMD line finding:** the source is scanned 64 bytes at a time for newlines and for bytes that end an identifier.
- **Non-ASCII names are not done yet:** a TODO says it "treats all non-ASCII characters as non-identifier characters".
- **A tab counts as one column** of indentation; a lone carriage return is an error, CR LF is fine.

**Speed goal:** a transcript summary of Chandler Carruth's C++Now 2023 talk gives 10 million lines a second for lexing and parsing (about 100 ns a line), 1 million for checking, 0.1 million for lowering ([summary](https://lilys.ai/notes/1048442), [video](https://www.youtube.com/watch?v=ZI198eFghJk)). Not checked against the slides; the [toolchain README](https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/toolchain/docs/README.md) gives no number.

## Zig: a state machine with no allocation

Zig's tokenizer ([tokenizer.zig](https://raw.githubusercontent.com/ziglang/zig/master/lib/std/zig/tokenizer.zig)):

- **A token is a kind and a byte range** (`tag`, `loc.start`, `loc.end`); the text is never copied.
- **No allocation:** the tokenizer holds the source and an index, and `next()` returns one token by value.
- **A state machine:** `next()` is one labeled `switch` over states (`start`, `identifier`, `string_literal`, `int`, …), jumping between them with `continue :state`.
- **The parser stores even less:** a tag and a 32-bit start per token; the end is found by lexing that token again when needed. It reserves room for source bytes / 8 tokens: "Empirically, the zig std lib has an 8:1 ratio of source bytes to token count" ([Ast.zig](https://raw.githubusercontent.com/ziglang/zig/master/lib/std/zig/Ast.zig)).
- **Names are ASCII only;** non-ASCII outside strings and comments is an error.
- **A number is one token,** any run of digits, letters, `_`, `.` and signed exponents; `0xz` lexes fine and is rejected later.

## Python: indentation becomes INDENT and DEDENT

From the [lexical analysis reference](https://docs.python.org/3/reference/lexical_analysis.html):

- **A stack of indentation widths,** starting with 0, strictly increasing. At the start of each logical line: equal to the top, nothing; larger, push it and emit one `INDENT`; smaller, it "*must* be one of the numbers occurring on the stack", and each larger number is popped with one `DEDENT`. At the end of the file, one `DEDENT` for each number above 0.
- **Inside brackets, lines join:** "The indentation of the continuation lines is not important. Blank continuation lines are allowed. There is no NEWLINE token between implicit continuation lines."
- **Blank and comment-only lines are skipped:** "A logical line that contains only spaces, tabs, formfeeds and possibly a comment, is ignored (i.e., no NEWLINE token is generated)."
- **Tabs** count to the next multiple of 8, and a file whose meaning depends on a tab's width raises `TabError`.

Its messages [checked], each the only error of the run, since Python stops at the first:

| Input | Message |
|---|---|
| dedent to a width not on the stack | `IndentationError: unindent does not match any outer indentation level` |
| indented for no reason | `unexpected indent` |
| `if x:` then no indented line | `expected an indented block after 'if' statement on line 1` |
| tabs and spaces mixed | `TabError: inconsistent use of tabs and spaces in indentation` |
| 101 levels deep | `too many levels of indentation` (`MAXINDENT` is 100, [source](https://chromium.googlesource.com/external/github.com/python/cpython/+/938ec030e90c5e53f1faac6fab1643f14e4f4a79/Parser/tokenizer.c)) |
| `"abc` then the line ends | `unterminated string literal (detected at line 1)` |
| `1__0`, `0x`, `1e` | `invalid decimal literal`, `invalid hexadecimal literal` |
| `0123` | `leading zeros in decimal integer literals are not permitted; use an 0o prefix for octal integers` |

**Nim differs:** the lexer emits no indentation tokens; it "annotates the following token with the preceding number of spaces", and the parser keeps the stack. "Indentation consists only of spaces; tabulators are not allowed", as in Caracal ([manual](https://nim-lang.org/docs/manual.html)).

## Unicode names

[UAX #31](https://www.unicode.org/reports/tr31/) (Unicode 18.0) defines a name as one `XID_Start` character, then any number of `XID_Continue`. Its rules:

- **Stable:** a name valid in one Unicode version stays valid in every later one; name characters never overlap `Pattern_Syntax` (operator characters such as `≤`).
- **Normalisation:** NFC for case-sensitive languages, NFKC for case-insensitive ones; "requiring NFC identifiers" is "the simplest way" to handle combining marks.
- **A Mathematical Compatibility Notation profile** (section 7.1) adds `∂`, `∇`, `∞` as starts, and subscript and superscript digits and signs as continues; a language using it "should conform … using NFC, not NFKC". It warns these characters "are discouraged in general use, as they are confusing to most readers".

What the data files say about Caracal's characters [checked]:

| Character | Category | In `XID_Continue`? | NFKC turns it into |
|---|---|---|---|
| `θ`, `Δ`, `ω` (Greek) | Ll, Lu | yes, and `XID_Start` | itself |
| `₀` … `₉` (U+2080–2089) | No | **no**; only the math profile's `ID_Compat_Math_Continue` | `0` … `9` |
| `ₙ`, `ᵢ` (subscript letters) | Lm | yes, and even `XID_Start` | `n`, `i` |
| `²`, `³` (superscripts) | No | no; math profile only | `2`, `3` |
| `∂`, `∇`, `∞` | Sm | no; math profile `ID_Compat_Math_Start` | itself |
| `≤`, `√`, `↦` | Sm | no | itself |
| `µ` (micro sign) | Ll | yes | `μ` (Greek mu) |

**So plain `XID_Continue` refuses `v₀` and `x₁`.** The user's subscript rule needs the math profile's continue set, or Julia's wider rule.

How each language decides:

| Language | Names | Normalisation |
|---|---|---|
| Python | `XID_Start`/`XID_Continue` plus `_`, both closed under NFKC | **NFKC** ([reference](https://docs.python.org/3/reference/lexical_analysis.html)) |
| Rust | `XID_Start` or `_`, then `XID_Continue`; Unicode 17.0; no ZWJ/ZWNJ | **NFC**: "Two identifiers are equal if their NFC forms are equal" ([reference](https://doc.rust-lang.org/reference/identifiers.html)) |
| C++23 | `XID_Start`, `XID_Continue` | a name not in NFC is an error; no normalising ([P1949](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2021/p1949r7.html)) |
| Julia | letters, `Sc`/`So` and some `Sm` to start; then digits, `Nd`/`No` (so `₀`), marks, `Sk`, primes | **NFC**, plus `µ`→`μ`, `ɛ`→`ε`, `·`→`⋅`, `−`→`-` ([manual](https://docs.julialang.org/en/v1/manual/variables/)) |
| Swift | a fixed list of ranges, not `XID`; includes U+2070–20CF (super- and subscripts) and `²` | *(not checked)* ([book](https://raw.githubusercontent.com/swiftlang/swift-book/main/TSPL.docc/ReferenceManual/LexicalStructure.md)) |
| Nim | any character above 127 counts as a letter | first letter case-sensitive, rest not, `_` ignored |
| Zig, Carbon (today) | ASCII only | none |

**NFKC breaks Caracal's subscripts [checked].** Python accepts `Δtₙ` and `xᵢ` but stores them as `Δtn` and `xi`, so `xᵢ` and `xi` are one variable; it rejects `x₁` outright, and under NFKC `x₁` would be `x1`. NFC changes none of Caracal's characters.

**What Python's error looks like:** `invalid character '%c' (U+%04X)`, naming the character and its code ([lexer.c](https://raw.githubusercontent.com/python/cpython/main/Parser/lexer/lexer.c)). Rust's lexer marks a name containing emoji as `InvalidIdent` and keeps going ([rustc_lexer](https://raw.githubusercontent.com/rust-lang/rust/master/compiler/rustc_lexer/src/lib.rs)).

### The tables, without outside code

- **Everyone generates them** from the Unicode data files: Rust's `unicode-ident` is a two-level trie of bitmaps, 10.4 KB, about 0.4 ns a lookup ([README](https://raw.githubusercontent.com/dtolnay/unicode-ident/master/README.md)).
- **LLVM's own `Support` library has no name tables.** `llvm/Support/Unicode.h` has `isPrintable`, `isFormatting`, `columnWidthUTF8` and name lookup, no `XID` and no normalisation ([header](https://raw.githubusercontent.com/llvm/llvm-project/main/llvm/include/llvm/Support/Unicode.h)).
- **The `XID` and math-profile tables are clang's,** in `clang/lib/Lex` (`GeneratedXIDStartRanges`, `GeneratedMathematicalNotationProfileIDStartRanges`, …), made by LLVM's `UnicodeCharSetsGenerator` from Unicode 18.0 ([how to update](https://llvm.org/docs/HowToUpdateUnicodeTables.html), [UnicodeCharSets.h](https://raw.githubusercontent.com/llvm/llvm-project/main/clang/lib/Lex/UnicodeCharSets.h)). Using them means linking clang's lexer library, which rule 12 doesn't cover.
- **LLVM does give the pieces:** `llvm::sys::UnicodeCharSet`, a sorted list of ranges searched by binary search ([UnicodeCharRanges.h](https://raw.githubusercontent.com/llvm/llvm-project/main/llvm/include/llvm/Support/UnicodeCharRanges.h)), and `ConvertUTF.h` to decode and validate UTF-8 ([header](https://raw.githubusercontent.com/llvm/llvm-project/main/llvm/include/llvm/Support/ConvertUTF.h)).
- **Size of the job [checked]:** Unicode 18.0's `DerivedCoreProperties.txt` lists `XID_Start` in 792 lines and `XID_Continue` in 1441; `PropList.txt` lists the math profile in 37. A script in `tools/` could write a C++ range table from them, checked into the repo, as LLVM does.
- **NFC without a library:** full normalising needs the composition tables. Only checking is small: `DerivedNormalizationProps.txt` has 124 lines of characters whose `NFC_QC` is No or Maybe [checked]; a name made only of other characters is already NFC.

## Numbers

- **Underscores between digits only** in Python: `_123`, `321_`, `123__321` are errors; `0x_1f` is fine. No leading zeros (`0123`). `1e3`, `10.` and `.001` are floats.
- **Carbon is stricter** ([numeric literals](https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/docs/design/lexical_conventions/numeric_literals.md)): lowercase prefixes, uppercase hex digits, digits on both sides of `.` (`0.` and `.3` aren't numbers, so `tuple.3` works), `e` only after a `.` (`3e10` is invalid), `p` for hex exponents.
- **Swift ignores underscores,** and its grammar even lets one end a number ([book](https://raw.githubusercontent.com/swiftlang/swift-book/main/TSPL.docc/ReferenceManual/LexicalStructure.md)).

**Keeping the exact value.** Carbon's literal is a view of the source text; its value is an exact `Real { mantissa, exponent, is_decimal }`: `123.456e7` becomes mantissa 123456, exponent 4, held in `APInt`s of any width, with no rounding at lex time. Underscores are dropped in a copy; the source is untouched ([numeric_literal.cpp](https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/toolchain/lex/numeric_literal.cpp)). Its messages: `misplaced digit separator in numeric literal`, `invalid digit 'x' in decimal numeric literal`.

**The conversion can be LLVM's:** `APFloat::convertFromString(text, roundingMode)` reads decimal and hex floats and reports inexact results ([APFloat.h](https://raw.githubusercontent.com/llvm/llvm-project/main/llvm/include/llvm/ADT/APFloat.h)); it doesn't mention underscores, so they come out first. Converting text straight to the final type avoids rounding twice: for some decimals, reading as an f64 and then cutting to an f32 gives a different f32 than reading it as an f32 directly *(from memory)*.

## Keeping going after an error

| Compiler | Bad character | Unterminated string | Afterwards |
|---|---|---|---|
| Zig | `invalid` token, skips to the newline | `invalid` at the newline | carries on from the next line |
| Carbon | `Error` token over the run of bad bytes, "encountered unrecognized characters" | `Error` token | carries on; brackets repaired |
| Rust (`rustc_lexer`) | `Unknown` token | `Str { terminated: false }` | no errors at all; the next layer reads the flags |
| Python | `invalid character '€' (U+20AC)` | `unterminated string literal` | stops: one error per run |

The pattern: **an error token covers the bad text, a message is recorded, and lexing goes on**, so later layers see a complete token list and one run reports every problem.

## What this means for Caracal

Choices inside the lexer that follow from the rules already decided (rule 8, build for scale; rule 9, deterministic; the [layout](../LAYOUT.md)):

- **Tokens as Carbon stores them,** 8 bytes each in a vector indexed by a small number: kind, "space before", payload, byte offset. A position stays one number, turned into line and column only for a message, by binary search over a table of line starts. Cost grows with the file's size, once.
- **Names interned** in `base/` as they're lexed; the token holds the number.
- **Python's indentation stack, emitting `INDENT` and `DEDENT`,** with Python's exceptions: blank and comment-only lines are skipped, and inside `( [ {` lines join and indentation is ignored. Nim's way, the width on each token, leaves the stack to the parser; Python's keeps the parser simpler, and Caracal's grammar is Python's.
- **Every lexing error is an error token plus a message,** never thrown (CLAUDE.md): a bad character, an unterminated string (it ends at the line's end), a dedent to a width not on the stack, a tab.
- **A tab:** one message per line ("tabs are not allowed; indent with spaces"), then counted as 4 spaces so the lines below don't cascade into indentation errors. Inside a line it is space with an error.
- **Numbers kept as text** (the token's byte range), checked for shape in the lexer, converted later by `APFloat`/`APInt` once the type is known, so `0.1` becomes the f32 nearest 0.1, never an f64 cut down.
- **`≤` and `<=` lex to the same token kind,** so nothing after the lexer knows which was written; the formatter can still see the text.
- **Unicode tables generated** by a script in `tools/` from the Unicode data files into a checked-in C++ range table, read through LLVM's `UnicodeCharSet` (pick one below), with the Unicode version written in the file. UTF-8 decoding through LLVM's `ConvertUTF`; invalid UTF-8 is an error token.
- **Speed:** a byte-dispatch table and an ASCII fast path for names first; SIMD only when measured (rule 5's exception).

### Options for the open choices

**Where the name tables come from** (pick one):

| Option | For | Against |
|---|---|---|
| Generate our own from the Unicode files *(recommended)* | Exactly the set the user picks; no new dependency; the version is ours to update | A script and a test to keep |
| Link clang's `clangLex` tables | Already made, maintained by LLVM | Needs the user's go (rule 12 says LLVM); pulls in clang; fixed to UAX #31 sets, not Caracal's |
| ASCII plus a hand-written list | Tiny | Misses most of Unicode; hand lists drift |

**Normalisation** (pick one):

| Option | For | Against |
|---|---|---|
| Require NFC, reject otherwise, as C++23 *(recommended)* | Only the 124-line quick-check table; no hidden rewriting; `v₀` stays `v₀` | A file pasted in decomposed form gets an error (the formatter can fix it) |
| Normalise to NFC, as Rust and Julia | Two spellings of `é` are one name, silently | Composition tables to generate and keep |
| NFKC, as Python | Folds look-alikes | `xᵢ` becomes `xi` and `x₁` becomes `x1`: breaks the subscript rule |

### Design questions for the user

One at a time, each with examples when asked:

- **Which characters may be in a name:** `XID_Start`/`XID_Continue` plus the math profile's subscripts (recommended), or Julia's wider set (currency, `Sm` symbols, primes like `v′`)?
- **Subscript letters at the start:** `ₙ` is an `XID_Start` letter, so `ₙ := 3` would be legal; allow it, or require a subscript only after a normal character (the rule says "may end a name")?
- **Superscripts `²`, `³`:** an error saying "write `x^2`" (recommended), part of a name (`x²` a variable, as in Swift), or a power?
- **`∂`, `∇`, `∞`:** allowed in names (the math profile, `∂f`), kept for future operators, or errors?
- **Normalisation:** require NFC, normalise to NFC, or NFKC (table above)?
- **Look-alikes:** should `µ` (micro) mean `μ` (Greek) and `−` (U+2212) mean `-`, as in Julia? Or an error naming the character?
- **`≤` and `<=` both work** (decided), but is a mix in one file a warning, or left to the formatter setting already noted in the syntax?
- **Number shapes:** may `.5` and `5.` be written (Python) or are digits needed on both sides (Carbon, which keeps `1..n` and `t.0` simple)? Is `3e10` a decimal number (Python) or an error (Carbon)?
- **Underscores in numbers:** between digits only, as Python (recommended)? In the decimal part and exponent too?
- **Hex, binary, octal:** `0x`, `0b`, `0o` lowercase only? Hex digits in either case? Hex floats (`0x1p-3`, exact powers of two)?
- **Leading zeros:** `0123` an error, as in Python?
- **Line endings:** CR LF accepted as a newline, a lone CR an error (Carbon)?
