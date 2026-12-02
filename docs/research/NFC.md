# NFC: how to build it compactly and correctly

How Unicode's NFC works and how Julia, Rust, Go and ICU store its data, read on Dec 2 2026 for the `unicode-tables` step: names that look the same are the same (the user's rule, [syntax](../design/syntax.md)). Every number marked *measured* came from a script Claude ran on Unicode 18.0's own files (`UnicodeData.txt`, `DerivedNormalizationProps.txt`, `NormalizationTest.txt`).

**Others do it:** Rust normalizes names to NFC, "two identifiers are equal if their NFC forms are equal" ([reference](https://doc.rust-lang.org/reference/identifiers.html)); Julia too, plus a few look-alikes such as µ→μ and −→- ([manual](https://docs.julialang.org/en/v1/manual/variables/)). A name stays a name under NFC, and the reverse ([UAX #31 §5.1.3](https://www.unicode.org/reports/tr31/)). Specs read: [UAX #15 rev. 58](https://www.unicode.org/reports/tr15/) and [chapter 3 of Unicode 18.0](https://www.unicode.org/versions/Unicode18.0.0/core-spec/chapter-3/), §3.11 and §3.12.

## The algorithm

NFC is canonical decomposition, then canonical composition ([UAX #15 §1.2](https://www.unicode.org/reports/tr15/)).

- **Decompose fully:** apply the canonical `Decomposition_Mapping` again and again until nothing more decomposes (D68). Compatibility mappings (a `<tag>` in `UnicodeData.txt`'s sixth field) are not used.
- **Hangul is arithmetic, not data** (§3.12): `SBase=AC00, LBase=1100, VBase=1161, TBase=11A7, LCount=19, VCount=21, TCount=28, NCount=588, SCount=11172`. To decompose: `SIndex = s - SBase`, `L = LBase + SIndex / NCount`, `V = VBase + (SIndex % NCount) / TCount`, and `T = TBase + SIndex % TCount` only when that remainder is not 0.
- **Canonical ordering** (D108, D109): swap neighbours `<A, B>` while `ccc(A) > ccc(B) > 0`. A stable bubble sort inside each run of marks; a starter (ccc 0) never moves.
- **Canonical composition** (D117), for each character C after the first:
  - Find the last starter L before C.
  - If C is not blocked from L and a *primary composite* P is canonically equivalent to `<L, C>`, L becomes P and C goes.
  - **Blocked** (D115): some B between them has `ccc(B) = 0` or `ccc(B) >= ccc(C)`. In ordered text, the character just before C is enough to look at.
  - **Primary composite** (D114): a character with a canonical decomposition that is not `Full_Composition_Exclusion`, plus the Hangul syllables (L+V gives LV, LV+T gives LVT for T in 11A8..11C2).
- **Exclusions:** UAX #15 §5 names four kinds (script-specific, added after composition was fixed, singletons, decompositions starting with a mark). `Full_Composition_Exclusion` in [DerivedNormalizationProps.txt](https://www.unicode.org/Public/UCD/latest/ucd/DerivedNormalizationProps.txt) covers all four; `CompositionExclusions.txt` only two.
- **Quick check** ([UAX #15 §9](https://www.unicode.org/reports/tr15/), Table 9): `NFC_QC` No means the character can't be in NFC, Maybe that it may join the one before, Yes that it never does. Text with no No, no Maybe and marks in order is already NFC; Maybe needs the full run. Only the stretch between stable characters (Yes and ccc 0) needs normalizing.
- **Limits** (UAX #15 §9, §13): NFC never makes text more than 3 times longer. The Stream-Safe format caps a run of marks at 30, with U+034F between longer runs; Go uses `maxNonStarters = 30` ([composition.go](https://github.com/golang/text/blob/master/unicode/norm/composition.go)).
- **Stable** (§3, §11.1): normalized text of assigned characters stays normalized in every later version. Unassigned code points are not name characters, so the lexer refuses them first.

## Unicode 18.0 in numbers (measured)

| Fact | Value |
|---|---|
| Canonical decompositions | 2,081, of which 1,035 are singletons; at most 2 code points as written |
| Fully expanded | 1: 1,017 · 2: 795 · 3: 233 · 4: 36 (U+1F82); 3,450 code points in all; 285 need more than one step |
| Decompositions starting with a mark | 4: U+0344, U+0F73, U+0F75, U+0F81 |
| Composition pairs, Hangul aside | 961: 391 different first characters, 72 second; in 33 the second is a starter (U+09C7 + U+09BE) |
| Composites that compose again | 137 (Ü + ◌̄ → Ǖ) |
| ccc not 0 | 1,002 code points, 55 values; the lowest U+0300 |
| `NFC_QC` | No: 1,120, exactly the `Full_Composition_Exclusion` set · Maybe: 132; none below U+0300 |
| Maybe characters that are composites themselves | 12 (U+113C5, U+113C7, U+113C8, U+16121–16128, U+16D68), new scripts since Unicode 16 |
| Different (ccc, `NFC_QC`, decomposes, combines forward) | 72 |
| Highest code point that isn't inert | U+2FA1D |

## How others store it

| Implementation | Per character | Decompositions | Composition pairs | Size |
|---|---|---|---|---|
| [utf8proc](https://github.com/JuliaStrings/utf8proc) (Julia) | Two-stage table into 8,555 records also holding case, width and bidi ([utf8proc.c](https://github.com/JuliaStrings/utf8proc/blob/master/utf8proc.c)) | Sequences of 16-bit units, expanded at run time | Each starter's sorted slice of second characters, scanned in order | 137 KB, every property ([data](https://github.com/JuliaStrings/utf8proc/blob/master/utf8proc_data.c)) |
| [unicode-normalization](https://github.com/unicode-rs/unicode-normalization) (Rust, 18.0) | Minimal perfect hash for ccc's 1,002 keys | Fully expanded: hash → start and length in 3,450 characters | Perfect hash of `(c1 << 16) \| c2` for 928 pairs, a `match` for 33 above the first 65,536 ([tables.rs](https://github.com/unicode-rs/unicode-normalization/blob/master/src/tables.rs)) | ccc 6.0 KB, pairs 9.3 KB, decompositions 34.6 KB |
| [Go x/text/unicode/norm](https://github.com/golang/text/tree/master/unicode/norm) (17.0) | Trie over UTF-8 bytes of 16-bit values: ccc as 6 bits through a 56-entry table, quick-check flags ([forminfo.go](https://github.com/golang/text/blob/master/unicode/norm/forminfo.go)) | UTF-8 strings with a length and their marks' ccc | A hash map unpacked at start | 58 KB with NFKC ([tables](https://github.com/golang/text/blob/master/unicode/norm/tables17.0.0.go)) |
| [ICU4C](https://github.com/unicode-org/icu/blob/main/icu4c/source/common/normalizer2impl.h) | A UCPTrie of 16-bit values whose ranges say the kind (`minYesNo`, `minMaybeNo`…) | 16-bit `extraData` | Per starter, sorted by second character ([design](https://unicode-org.github.io/icu/design/normalization/custom.html)) | 36 KB for NFC and NFD ([nfc.nrm](https://github.com/unicode-org/icu/blob/main/icu4c/source/data/in/nfc.nrm)); format 5 added "MaybeNo" for composites that join backward |
| [ICU4X](https://github.com/unicode-org/icu4x/blob/main/components/normalizer/src/provider.rs) | A 32-bit trie: two-character decompositions inline, else an offset | As before, special cases in code | A 16-bit trie from first character into pair lists | Not measured |
| Zig | No normalizer in its standard library ([unicode.zig](https://codeberg.org/ziglang/zig/src/branch/master/lib/std/unicode.zig)) | | | |

## The test file

[NormalizationTest.txt](https://www.unicode.org/Public/UCD/latest/ucd/NormalizationTest.txt) lines are `source; NFC; NFD; NFKC; NFKD` (c1 to c5). NFC must give `c2 == toNFC(c1) == toNFC(c2) == toNFC(c3)` and `c4 == toNFC(c4) == toNFC(c5)`. Unicode 18.0 has six parts: Part0 specific cases, Part1 each character, Part2 canonical order, Part3 starter + starter compositions, Part4 canonical closures, Part5 chained compositions. Every assigned code point not in Part1 (ranges written as First and Last lines included) must be its own NFC.

## Pitfalls

- **Expand fully when generating:** a one-level table fails Part1 at U+1F82, which takes three steps to four code points.
- **Look again after each composition:** 137 composites compose again (Part4, Part5).
- **Composites may join backward:** the 12 above; never assume a composite is `NFC_QC` Yes.
- **A starter as the second character** is blocked by anything between (Part3).
- **Exclusions from `Full_Composition_Exclusion`,** never `CompositionExclusions.txt` alone: its 1,035 singletons and 4 mark-led decompositions would recompose.
- **Hangul T:** `TIndex` must be above 0 (U+11A7 is no trailing consonant); LV+T only when the syllable has no T yet.
- **Equal classes keep their order** (Part2).
- **Runs of marks are unbounded** unless capped; a fixed buffer needs the cap or a fallback.
- **ASCII is not inert** (`<` + U+0338 gives ≮), but everything below U+0300 has `NFC_QC` Yes and ccc 0: a name of such characters is already NFC.

## What this means for Caracal

- **One trie, Ocelot's,** whose byte is a class: an index into a table of at most 256 rows of (ccc, quick check, decomposes, combines forward); 72 rows in 18.0, the generator stops past 256. About 14 KB *measured* (everything from U+30000 one value).
- **Decompositions:** the 2,081 code points sorted, each with an offset and length into the 3,450 fully expanded ones, found by binary search; Hangul in code. About 26 KB.
- **Pairs:** the 961, sorted by `first << 21 | second`, found by binary search. About 11.5 KB. No hash, so no seed (rule 9); cost grows with the log of the table, paid only on the slow path.
- **Per name:** all bytes below 0x80, nothing to do; else the quick check, one lookup a character; only on Maybe or No the full run into a reused buffer. Cost grows with the length of non-ASCII names.
- **Checks in the generator:** ccc from `UnicodeData.txt` equals `DerivedCombiningClass.txt`; `NFC_QC` worked out from the pairs equals the file's; at most 256 classes; expansions at most 4.
- **Tests:** every line of the six parts; every other assigned code point its own NFC; the quick check never says Yes where NFC changes the text. Plants: no blocked rule (Part2, Part3), one-level expansion (Part1), no look again (Part4, Part5), `TIndex` 0 accepted (Hangul).
- **Open for the user:** a cap on runs of marks in a name (an error past 30, Unicode's stream-safe limit), or no cap and a growing buffer.
