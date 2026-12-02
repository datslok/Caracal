"""Tests of tools/unicode_data.py, which reads the UCD's files and works out each character's name class.

Run from the repo root: python -I tools/test_unicode_data.py
"""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import unicode_data  # noqa: E402
from unicode_data import NameClass, ScreenWidth, UcdError  # noqa: E402

CORE_PROPERTIES = """# DerivedCoreProperties.txt, cut down
0041..005A    ; XID_Start # L&  [26] LATIN CAPITAL LETTER A..LATIN CAPITAL LETTER Z
0030..0039    ; XID_Continue # Nd  [10] DIGIT ZERO..DIGIT NINE
0041..005A    ; XID_Continue # L&  [26]
005F          ; XID_Continue # Pc       LOW LINE
1D62          ; XID_Start # Lm       LATIN SUBSCRIPT SMALL LETTER I
1D62          ; XID_Continue # Lm
207F          ; XID_Start # Lm       SUPERSCRIPT LATIN SMALL LETTER N
207F          ; XID_Continue # Lm
0041          ; Lowercase # not a property read here

# @missing: 0000..10FFFF; Indic_Conjunct_Break; None
0915          ; InCB; Consonant # three fields: another property
"""

UNICODE_DATA = """0041;LATIN CAPITAL LETTER A;Lu;0;L;;;;;N;;;;0061;
00E9;LATIN SMALL LETTER E WITH ACUTE;Ll;0;L;0065 0301;;;;N;LATIN SMALL LETTER E ACUTE;;00C9;;00C9
00B2;SUPERSCRIPT TWO;No;0;EN;<super> 0032;;2;2;N;SUPERSCRIPT DIGIT TWO;;;;
1D62;LATIN SUBSCRIPT SMALL LETTER I;Lm;0;L;<sub> 0069;;;;N;;;;;
207F;SUPERSCRIPT LATIN SMALL LETTER N;Lm;0;L;<super> 006E;;;;N;;;;;
2080;SUBSCRIPT ZERO;No;0;EN;<sub> 0030;;0;0;N;SUBSCRIPT DIGIT ZERO;;;;
4E00;<CJK Ideograph, First>;Lo;0;L;;;;;N;;;;;
9FFF;<CJK Ideograph, Last>;Lo;0;L;;;;;N;;;;;
"""


class Ranges(unittest.TestCase):
    # A line is code points, then fields split at semicolons; comments and blank lines are skipped.
    def test_lines_are_read(self):
        lines = unicode_data.read_lines(CORE_PROPERTIES, "DerivedCoreProperties.txt")
        self.assertEqual(lines[0], ((0x41, 0x5A), ["XID_Start"]))
        self.assertEqual(lines[3], ((0x5F, 0x5F), ["XID_Continue"]))

    # One binary property of a file naming several: its code points, nothing of the others'.
    def test_a_binary_property_is_a_set(self):
        starts = unicode_data.binary_property(CORE_PROPERTIES, "DerivedCoreProperties.txt", "XID_Start")
        self.assertEqual(starts, set(range(0x41, 0x5B)) | {0x1D62, 0x207F})

    # A property the file never names is a mistake (a typo, or a file of another version), not an empty set.
    def test_a_property_never_named_is_refused(self):
        with self.assertRaises(UcdError):
            unicode_data.binary_property(CORE_PROPERTIES, "DerivedCoreProperties.txt", "XID_Begin")

    # Lines that aren't code points, then fields, are refused, naming the file and line.
    def test_bad_lines_are_refused(self):
        for line in ("0041 XID_Start", "41 ; XID_Start", "0041..0030 ; XID_Start", "110000 ; XID_Start"):
            with self.assertRaises(UcdError, msg=line) as caught:
                unicode_data.read_lines(line + "\n", "x.txt")
            self.assertIn("x.txt:1", str(caught.exception))


class Decompositions(unittest.TestCase):
    # UnicodeData.txt's sixth field: a tag in angle brackets for a compatibility decomposition, then the code points.
    def test_tagged_decompositions_are_read(self):
        tags = unicode_data.decomposition_tags(UNICODE_DATA, "UnicodeData.txt")
        self.assertEqual(tags, {0xB2: "super", 0x1D62: "sub", 0x207F: "super", 0x2080: "sub"})


class NameClasses(unittest.TestCase):
    def setUp(self):
        self.classes = unicode_data.name_classes(CORE_PROPERTIES, UNICODE_DATA)

    def test_one_class_for_every_code_point(self):
        self.assertEqual(len(self.classes), 0x110000)

    def test_letters_start_and_digits_continue(self):
        self.assertEqual(self.classes[ord("A")], NameClass.start)
        self.assertEqual(self.classes[ord("0")], NameClass.continuing)
        self.assertEqual(self.classes[ord("_")], NameClass.continuing)
        self.assertEqual(self.classes[ord(" ")], NameClass.other)

    # A subscript or superscript is one whatever Unicode says otherwise: ᵢ and ⁿ are XID_Start letters to Unicode.
    def test_subscripts_and_superscripts_win(self):
        self.assertEqual(self.classes[0x2080], NameClass.subscript)
        self.assertEqual(self.classes[0x1D62], NameClass.subscript)
        self.assertEqual(self.classes[0xB2], NameClass.superscript)
        self.assertEqual(self.classes[0x207F], NameClass.superscript)

    def test_primes(self):
        for prime in "′″‴⁗":
            self.assertEqual(self.classes[ord(prime)], NameClass.prime, prime)



# Superscripts with and without a power's meaning: ² and ⁿ, the minus ⁻ (whose decomposition is the minus sign), the
# bracket ⁽ (for the fix offered), the ordinal ª (Lo, not a modifier letter) and ™ (two letters).
SUPERSCRIPT_DATA = """00AA;FEMININE ORDINAL INDICATOR;Lo;0;L;<super> 0061;;;;N;;;;;
00B2;SUPERSCRIPT TWO;No;0;EN;<super> 0032;;2;2;N;SUPERSCRIPT DIGIT TWO;;;;
1D5D;MODIFIER LETTER SMALL BETA;Lm;0;L;<super> 03B2;;;;N;;;;;
03B2;GREEK SMALL LETTER BETA;Ll;0;L;;;;;N;;;0392;;0392
0032;DIGIT TWO;Nd;0;EN;;2;2;2;N;;;;;
006E;LATIN SMALL LETTER N;Ll;0;L;;;;;N;;;004E;;004E
207B;SUPERSCRIPT MINUS;Sm;0;ES;<super> 2212;;;;N;SUPERSCRIPT HYPHEN-MINUS;;;;
207D;SUPERSCRIPT LEFT PARENTHESIS;Ps;0;ON;<super> 0028;;;;Y;SUPERSCRIPT OPENING PARENTHESIS;;;;
207F;SUPERSCRIPT LATIN SMALL LETTER N;Lm;0;L;<super> 006E;;;;N;;;;;
2122;TRADE MARK SIGN;So;0;ON;<super> 0054 004D;;;;N;TRADEMARK;;;;
2080;SUBSCRIPT ZERO;No;0;EN;<sub> 0030;;0;0;N;SUBSCRIPT DIGIT ZERO;;;;
"""


class SuperscriptPowerTest(unittest.TestCase):
    """The plain character each superscript stands for in a power (the user's rules, docs/design/names.md)."""

    def test_digits_letters_and_signs_have_their_plain_character(self):
        bases = unicode_data.superscript_bases(SUPERSCRIPT_DATA)
        self.assertEqual(bases, {0xB2: ord("2"), 0x1D5D: 0x3B2, 0x207B: ord("-"), 0x207D: ord("("), 0x207F: ord("n")})

    def test_a_superscript_letter_must_stand_for_a_letter(self):
        data = "02B0;MODIFIER LETTER SMALL H;Lm;0;L;<super> 0032;;;;N;;;;;\n"
        with self.assertRaises(UcdError):
            unicode_data.superscript_bases(data)


# A cut-down UCD for NFC: A, a grave accent, À (A + grave), Ǹ-like chains, a singleton and an exclusion.
NFC_UNICODE_DATA = """0041;LATIN CAPITAL LETTER A;Lu;0;L;;;;;N;;;;0061;
0300;COMBINING GRAVE ACCENT;Mn;230;NSM;;;;;N;;;;;
0304;COMBINING MACRON;Mn;230;NSM;;;;;N;;;;;
0323;COMBINING DOT BELOW;Mn;220;NSM;;;;;N;;;;;
00C0;LATIN CAPITAL LETTER A WITH GRAVE;Lu;0;L;0041 0300;;;;N;;;;00E0;
01DE;LATIN CAPITAL LETTER A WITH GRAVE AND MACRON;Lu;0;L;00C0 0304;;;;N;;;;;
212B;ANGSTROM SIGN;Lu;0;L;00C5;;;;N;;;;00E5;
00C5;LATIN CAPITAL LETTER A WITH RING ABOVE;Lu;0;L;0041 030A;;;;N;;;;00E5;
030A;COMBINING RING ABOVE;Mn;230;NSM;;;;;N;;;;;
0958;DEVANAGARI LETTER QA;Lo;0;L;0915 093C;;;;N;;;;;
"""

NFC_PROPERTIES = """# DerivedNormalizationProps.txt, cut down
0958          ; Full_Composition_Exclusion
212B          ; Full_Composition_Exclusion
0958          ; NFC_QC; N
212B          ; NFC_QC; N
0300          ; NFC_QC; M
0304          ; NFC_QC; M
030A          ; NFC_QC; M
1161..1175    ; NFC_QC; M
11A8..11C2    ; NFC_QC; M
"""


class Normalization(unittest.TestCase):
    def setUp(self):
        self.data = unicode_data.normalization_data(NFC_UNICODE_DATA, NFC_PROPERTIES)

    # Decompositions are expanded all the way: Ǟ-like U+01DE is A + grave + macron, not À + macron.
    def test_decompositions_are_expanded_fully(self):
        self.assertEqual(self.data.decompositions[0x1DE], [0x41, 0x300, 0x304])
        self.assertEqual(self.data.decompositions[0x212B], [0x41, 0x30A])

    # Pairs come from two-character decompositions that aren't excluded; the singleton Å sign and QA never compose.
    def test_pairs_leave_out_exclusions(self):
        self.assertEqual(self.data.compositions[(0x41, 0x300)], 0xC0)
        self.assertEqual(self.data.compositions[(0xC0, 0x304)], 0x1DE)
        self.assertNotIn((0x915, 0x93C), self.data.compositions)
        self.assertEqual(self.data.compositions[(0x41, 0x30A)], 0xC5)

    def test_each_character_gets_its_class(self):
        a = self.data.classes[self.data.class_of[0x41]]
        self.assertEqual(a, unicode_data.NormalizationClass(0, unicode_data.QuickCheck.yes, False, True))
        grave = self.data.classes[self.data.class_of[0x300]]
        self.assertEqual(grave, unicode_data.NormalizationClass(230, unicode_data.QuickCheck.maybe, False, False))
        sign = self.data.classes[self.data.class_of[0x212B]]
        self.assertEqual(sign, unicode_data.NormalizationClass(0, unicode_data.QuickCheck.no, True, False))
        self.assertEqual(self.data.class_of[0x20], 0)

    # Class 0 is the plain character's, so the trie's long stretches of unassigned code points share it.
    def test_the_first_class_is_the_plain_one(self):
        self.assertEqual(self.data.classes[0], unicode_data.NormalizationClass(0, unicode_data.QuickCheck.yes, False,
                                                                               False))

    # The file's Maybe set must be what the pairs say (their second characters, and Hangul's vowels and finals):
    # a mismatch means a Unicode version this generator doesn't understand.
    def test_a_quick_check_the_pairs_dont_explain_is_refused(self):
        with self.assertRaises(UcdError):
            unicode_data.normalization_data(NFC_UNICODE_DATA, NFC_PROPERTIES.replace("0304          ; NFC_QC; M\n",
                                                                                      ""))
        with self.assertRaises(UcdError):
            unicode_data.normalization_data(NFC_UNICODE_DATA, NFC_PROPERTIES.replace(
                "212B          ; NFC_QC; N\n", ""))

    # A composite whose decomposition, expanded all the way, starts with a character that joins the one before is
    # Maybe too: Gurung Khema's U+16126 is U+16121 + U+1611F, and U+16121 is U+1611E + U+1611E.
    def test_a_chain_of_joining_composites_is_maybe(self):
        chain = """1611E;GURUNG KHEMA VOWEL SIGN AA;Mn;0;NSM;;;;;N;;;;;
1611F;GURUNG KHEMA VOWEL SIGN I;Mn;0;NSM;;;;;N;;;;;
16121;GURUNG KHEMA VOWEL SIGN U;Mn;0;NSM;1611E 1611E;;;;N;;;;;
16126;GURUNG KHEMA VOWEL SIGN O;Mn;0;NSM;16121 1611F;;;;N;;;;;
"""
        # The file always names Full_Composition_Exclusion: U+0000 stands in, with its No.
        properties = "0000 ; Full_Composition_Exclusion\n0000 ; NFC_QC; N\n"
        properties += "1611E..1611F ; NFC_QC; M\n16121 ; NFC_QC; M\n16126 ; NFC_QC; M\n"
        properties += "".join(f"{code_point:04X} ; NFC_QC; M\n" for code_point in unicode_data.HANGUL_VOWELS)
        properties += "".join(f"{code_point:04X} ; NFC_QC; M\n" for code_point in unicode_data.HANGUL_FINALS)
        data = unicode_data.normalization_data(chain, properties)
        self.assertEqual(data.classes[data.class_of[0x16126]].quick_check, unicode_data.QuickCheck.maybe)


class ScreenWidths(unittest.TestCase):
    """GCC's rules, character by character (docs/research/DIAGNOSTICS_FORMS.md)."""

    MARKS = """0041;LATIN CAPITAL LETTER A;Lu;0;L;;;;;N;;;;0061;
00AD;SOFT HYPHEN;Cf;0;BN;;;;;N;;;;;
0301;COMBINING ACUTE ACCENT;Mn;230;NSM;;;;;N;NON-SPACING ACUTE;;;;
20DD;COMBINING ENCLOSING CIRCLE;Me;0;NSM;;;;;N;ENCLOSING CIRCLE;;;;
"""
    IGNORABLE = """00AD          ; Default_Ignorable_Code_Point # Cf       SOFT HYPHEN
200D          ; Default_Ignorable_Code_Point # Cf       ZERO WIDTH JOINER
"""
    EAST_ASIAN = """0041..005A;Na  # Lu    [26] LATIN CAPITAL LETTER A..LATIN CAPITAL LETTER Z
00A1;A           # Po         INVERTED EXCLAMATION MARK
1100..115F;W     # Lo    [96] HANGUL CHOSEONG KIYEOK..HANGUL CHOSEONG FILLER
4E00..9FFF;W     # Lo  [20992] CJK UNIFIED IDEOGRAPH-4E00..CJK UNIFIED IDEOGRAPH-9FFF
FF01..FF60;F     # Po    [96] FULLWIDTH EXCLAMATION MARK..FULLWIDTH RIGHT WHITE PARENTHESIS
1F600..1F64F;W   # So    [80] GRINNING FACE..PERSON WITH FOLDED HANDS
"""
    HANGUL = """1100..115F    ; L # Lo  [96] HANGUL CHOSEONG KIYEOK..HANGUL CHOSEONG FILLER
1160..11A7    ; V # Lo  [72] HANGUL JUNGSEONG FILLER..HANGUL JUNGSEONG O-YAE
11A8..11FF    ; T # Lo  [88] HANGUL JONGSEONG KIYEOK..HANGUL JONGSEONG SSANGNIEUN
"""

    def setUp(self):
        self.widths = unicode_data.screen_widths(self.MARKS, self.IGNORABLE, self.EAST_ASIAN, self.HANGUL)

    def test_one_width_for_every_code_point(self):
        self.assertEqual(len(self.widths), 0x110000)

    def test_most_characters_take_one_place(self):
        for code_point in (ord("A"), 0xA1, 0x3B8, 0x10FFFF):
            self.assertEqual(self.widths[code_point], ScreenWidth.one, hex(code_point))

    def test_marks_and_ignorables_take_none_but_the_soft_hyphen(self):
        for code_point in (0x301, 0x20DD, 0x200D, 0x1160, 0x11A8):
            self.assertEqual(self.widths[code_point], ScreenWidth.zero, hex(code_point))
        self.assertEqual(self.widths[0xAD], ScreenWidth.one)

    def test_wide_and_fullwidth_take_two(self):
        for code_point in (0x4E00, 0x9FFF, 0xFF01, 0x1F600, 0x1100):
            self.assertEqual(self.widths[code_point], ScreenWidth.two, hex(code_point))


if __name__ == "__main__":
    unittest.main()
