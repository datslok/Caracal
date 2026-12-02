# Unicode

Covers: `src/unicode/`, `tools/fetch.py`, `tools/fetch_ucd.py`, `tools/code_point_trie.py`, `tools/unicode_data.py`, `tools/generate_unicode.py`, `tools/test_fetch.py`, `tools/test_code_point_trie.py`, `tools/test_unicode_data.py`, `tools/test_generate_unicode.py`, `tests/utf8_test.cpp`, `tests/unicode_test.cpp`

What the lexer needs to know about a character, from tables generated out of Unicode's own data files, as Ocelot does. Why generated, and why NFC: `docs/design/names.md` and `docs/design/building.md` (the download); how NFC works and how others store it: `docs/research/NFC.md`.

## The download

`tools/fetch_ucd.py <folder>` downloads Unicode 18.0's `UCD.zip` (5.7 MB) into `<folder>/UCD`, which CMake runs at configure time into `build/third_party/`, shared by every build folder (`src/unicode/CMakeLists.txt`).

- **Pinned:** the version and the zip's SHA-256 live in `fetch_ucd.py` only, the same as Ocelot's; a download with another checksum is refused before it is unpacked (rule 9).
- **Once:** a stamp, `caracal-version.txt`, names the version unpacked; a later configure with the same version downloads nothing. The stamp is written last, so a run stopped half-way leaves none.
- **Untrusted until checked:** zip names leaving the folder (`..`, a drive, an absolute path) are refused. The download has a 60 s timeout (rule 11).
- **Needs the internet** the first time, and Python at configure and build time.

## The code point trie

One byte for each of the 1,114,112 code points, stored in blocks of 64 shared between identical stretches: Ocelot's `tools/code_point_trie.py` and `src/unicode/code_point_trie.h`, copied as they are (Ocelot's `docs/architecture/unicode.md` has the layout). A lookup is two memory reads below U+10000, three above, and none from `highStart` on; any number at all is safe to look up.

## The generator

`tools/generate_unicode.py <UCD folder> <output folder>` writes each table as a header and a source into `build/<preset>/generated/unicode/`, included as `"unicode/name_class.h"`. `tools/unicode_data.py` reads the UCD's files and works out the values; a line it can't read stops the build, naming file and line. The generated source asserts the C++ reader's layout is the one the trie was built for.

## Name classes

`unicode::nameClass(c)` says what a character can be in a name, from `DerivedCoreProperties.txt` and `UnicodeData.txt`:

| Class | Characters | Examples |
|---|---|---|
| `start` | `XID_Start` | `a`, `ö`, `θ`, `中`, `𝑥` |
| `continuing` | `XID_Continue` but not `XID_Start` | `0`, `_`, a combining accent |
| `subscript` | decompositions tagged `<sub>` (68) | `₀`, `ₙ`, `ᵢ`, `ⱼ`, `₊` |
| `superscript` | decompositions tagged `<super>` (308) | `²`, `⁻`, `ⁿ`, `ª`, `™` |
| `prime` | the four primes | `′`, `″`, `‴`, `⁗` |
| `other` | everything else | ` `, `≤`, `+`, `😀`, `'` |

- **Subscripts, superscripts and primes win** over Unicode's sets: to Unicode `ᵢ` and `ⁿ` are letters that may start a name.
- **The table describes; the lexer decides.** What may start, end or sit inside a name (a subscript only at the end, `ⁿ` and `₊` in names or not) is the lexer's rule.
- **Size:** a 22.5 KB trie (measured).

## Screen widths

How many places a character takes in a terminal, so a message's `^^^^` lines up under what it points at (`docs/design/errors.md`); `unicode::screenWidth`, generated from `UnicodeData.txt`, `DerivedCoreProperties.txt`, `EastAsianWidth.txt` and `HangulSyllableType.txt`, all in the pinned zip.

- **GCC's rules,** character by character (`docs/research/DIAGNOSTICS_FORMS.md`): none for combining marks (Mn, Me: the hat of `x̂` in a name), for default-ignorables but the soft hyphen, and for Hangul's vowels and finals, which join the syllable before; two for East Asian Wide and Fullwidth (Chinese, emoji); one for the rest, ambiguous and unassigned included.
- **Not yet:** Rust's rules for emoji sequences (a heart with a variation selector, families joined by ZWJ), which need a string's characters together; they come with strings.
- **Size:** a 14.2 KB trie (measured).

## NFC

`unicode::toNfc(text, result)` and `unicode::quickCheckNfc(text)` (`src/unicode/nfc.h`) work on code points. The research's design, unchanged:

- **One trie of classes:** each code point's byte picks a row of a table of 72 (ccc, quick check, decomposes, combines forward). The generator stops past 256 rows.
- **Decompositions:** 2,081 code points sorted, each pointing into 3,450 fully expanded ones, found by binary search. **Pairs:** 961 sorted by first, then second character, found by binary search. No hash, so no seed (rule 9). Hangul is arithmetic in `nfc.cpp`.
- **The run:** decompose, put marks in Unicode's order (an insertion sort that never swaps equal classes), compose in place, the starter read anew after each composite.
- **The quick check:** one lookup a character. Yes and no are certain; maybe needs `toNfc`. The lexer skips both for a name of ASCII alone (`docs/research/NFC.md`).
- **Checked when generated:** `NFC_QC` No must equal `Full_Composition_Exclusion`, and Maybe exactly the characters the pairs say may join one before: second characters, Hangul's vowels and finals, and composites whose decomposition, expanded all the way, starts with one (Gurung Khema's U+16126 is U+16121 + U+1611F, U+16121 being U+1611E twice). A mismatch is a Unicode the generator doesn't understand, and the build stops.
- **Tested on Unicode's own file:** every line of `NormalizationTest.txt`'s six parts, every other assigned character its own NFC, and the quick check never yes where NFC changes the text; about 1.1 s in a debug build.
- **Size:** 54 KB (measured): an 11.8 KB trie, 16.6 KB of decompositions, the 13.8 KB of code points they point into, 11.5 KB of pairs.

## Look-alikes

`unicode::withoutLookAlike(c)` (`src/unicode/look_alikes.h`) gives the character from the user's list: `µ` is `μ`, `−` is `-` (`docs/design/names.md`). The list lives in one array in `look_alikes.cpp`, each entry with its decision's date; NFC already joins the characters Unicode calls the same (Kelvin's sign and `K`).

## Superscript powers

`unicode::superscriptBase(c)` (`src/unicode/superscripts.h`) gives the plain character a superscript stands for in a power, or 0: `²` is `2`, `⁻` is `-` (its decomposition is the minus sign, a look-alike of `-`), `ⁿ` is `n`, `ᵝ` is `β`. `unicode_data.superscript_bases` takes `<super>` decompositions of one character: digits, the signs `⁻ ⁺ ⁼ ⁽ ⁾` (the last four only for the fix a message offers), and modifier letters (Lm), so the ordinals `ª` and `º` (Lo) stay out. A modifier letter standing for anything but a letter, by the UCD's own categories (Python's Unicode may be older), stops the build. 287 pairs sorted by superscript, found by binary search.

## UTF-8

`unicode::decodeUtf8(text, offset)` and `appendUtf8(c, text)` (`src/unicode/utf8.h`), written by hand (rule 12). Only Unicode's well-formed sequences decode (its table 3-7): an overlong form, a surrogate, a value past U+10FFFF or a sequence cut short is invalid, one byte long, so a reader always moves on.

## Cost

Building the tables takes about a second of Python when a UCD file or the generator changes. In the compiler they are read-only data, read only for characters outside ASCII.
