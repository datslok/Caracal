"""Reads the Unicode Character Database's files (tools/fetch_ucd.py downloads them) and works out what Caracal's
tables hold (docs/architecture/unicode.md). tools/generate_unicode.py writes the result as C++.

Each reader takes a file's text and its name, for messages: a line it can't read stops the build, naming file and line.
"""

import re
from dataclasses import dataclass
from enum import IntEnum

CODE_POINT_LIMIT = 0x110000

# `0041..005A ; XID_Start # comment` or `00E9;LATIN SMALL LETTER E WITH ACUTE;Ll;...`: code points in upper-case hex,
# four to six digits, then fields.
LINE = re.compile(r"^([0-9A-F]{4,6})(?:\.\.([0-9A-F]{4,6}))?\s*;(.*)$")

# The primes a name may end with, as Julia allows (the user's rule, docs/design/names.md): ′ ″ ‴ ⁗.
PRIMES = (0x2032, 0x2033, 0x2034, 0x2057)

# Hangul's vowels and final consonants, which join the syllable before them by arithmetic, not by the pair table
# (Unicode's chapter 3, §3.12); the C++ handles Hangul in code (src/unicode/nfc.cpp).
HANGUL_VOWELS = range(0x1161, 0x1176)
HANGUL_FINALS = range(0x11A8, 0x11C3)

# A normalization class is stored in the trie's one byte.
MOST_CLASSES = 256


class UcdError(Exception):
    pass


class NameClass(IntEnum):
    """What a character can be in a name. Unicode's sets (XID_Start, XID_Continue) and the decompositions tagged
    <sub> and <super> decide; the lexer applies Caracal's rules to them (a subscript or prime only ends a name)."""

    other = 0
    start = 1
    continuing = 2
    subscript = 3
    superscript = 4
    prime = 5


class ScreenWidth(IntEnum):
    """How many places a character takes in a terminal, for placing a message's `^^^^` (docs/design/errors.md)."""

    zero = 0
    one = 1
    two = 2


def read_lines(text, source):
    """Each data line as ((first, last), [fields]), comments and blank lines skipped, fields stripped."""
    lines = []
    for number, line in enumerate(text.splitlines(), start=1):
        content = line.split("#", 1)[0].strip()
        if not content:
            continue
        match = LINE.match(content)
        if match is None:
            raise UcdError(f"{source}:{number}: not code points, then fields: {line}")
        first = int(match.group(1), 16)
        last = int(match.group(2) or match.group(1), 16)
        if last < first or last >= CODE_POINT_LIMIT:
            raise UcdError(f"{source}:{number}: not a range of code points: {line}")
        lines.append(((first, last), [field.strip() for field in match.group(3).split(";")]))
    return lines


def binary_property(text, source, name):
    """The code points of one binary property in a file naming several (DerivedCoreProperties.txt). Lines of three
    fields are another kind of property in the same file, and are skipped."""
    code_points = set()
    for (first, last), fields in read_lines(text, source):
        if fields == [name]:
            code_points.update(range(first, last + 1))
    if not code_points:
        raise UcdError(f"{source}: never names {name}")
    return code_points


def decomposition_tags(text, source):
    """{code point: tag} for UnicodeData.txt's decompositions with a tag (`<super> 0032` gives "super"). Ranges written
    as First and Last lines have no decomposition, so reading each line alone is enough."""
    tags = {}
    for (first, _), fields in read_lines(text, source):
        decomposition = fields[4] if len(fields) > 4 else ""
        if decomposition.startswith("<"):
            tags[first] = decomposition[1 : decomposition.index(">")]
    return tags


def name_classes(core_properties_text, unicode_data_text):
    """A NameClass for every code point. Subscripts, superscripts and primes win over Unicode's sets: to Unicode ᵢ and
    ⁿ are letters that may start a name."""
    classes = [NameClass.other] * CODE_POINT_LIMIT
    for code_point in binary_property(core_properties_text, "DerivedCoreProperties.txt", "XID_Continue"):
        classes[code_point] = NameClass.continuing
    for code_point in binary_property(core_properties_text, "DerivedCoreProperties.txt", "XID_Start"):
        classes[code_point] = NameClass.start
    tagged = {"sub": NameClass.subscript, "super": NameClass.superscript}
    for code_point, tag in decomposition_tags(unicode_data_text, "UnicodeData.txt").items():
        if tag in tagged:
            classes[code_point] = tagged[tag]
    for prime in PRIMES:
        classes[prime] = NameClass.prime
    return classes


def screen_widths(unicode_data_text, core_properties_text, east_asian_width_text, hangul_text):
    """A ScreenWidth for every code point, by GCC's rules (contrib/unicode/gen_wcwidth.py, read in
    docs/research/DIAGNOSTICS_FORMS.md): none for combining marks (Mn, Me), default-ignorables but the soft hyphen,
    which shows, and Hangul's vowels and finals, which join the syllable before them; two for East Asian Wide and
    Fullwidth; one for everything else, ambiguous and unassigned included. Emoji sequences wait for strings."""
    widths = [ScreenWidth.one] * CODE_POINT_LIMIT
    for (first, last), fields in read_lines(east_asian_width_text, "EastAsianWidth.txt"):
        if fields[0] in ("W", "F"):
            widths[first : last + 1] = [ScreenWidth.two] * (last + 1 - first)
    zero = set()
    for (first, _), fields in read_lines(unicode_data_text, "UnicodeData.txt"):
        if fields[1] in ("Mn", "Me"):
            zero.add(first)
    ignorable = binary_property(core_properties_text, "DerivedCoreProperties.txt", "Default_Ignorable_Code_Point")
    zero.update(ignorable - {0xAD})
    for (first, last), fields in read_lines(hangul_text, "HangulSyllableType.txt"):
        if fields[0] in ("V", "T"):
            zero.update(range(first, last + 1))
    for code_point in zero:
        widths[code_point] = ScreenWidth.zero
    return widths


# Superscript signs and what they stand for in a power: ⁻ decomposes to the minus sign U+2212, which is the
# hyphen-minus (the user's look-alike rule); ⁺ ⁼ ⁽ ⁾ only let a message offer the exact fix (`x^(n+1)`).
SUPERSCRIPT_SIGNS = {0x2212: ord("-"), ord("+"): ord("+"), ord("="): ord("="), ord("("): ord("("), ord(")"): ord(")")}


def superscript_bases(unicode_data_text):
    """{superscript: the plain character it stands for in a power} (docs/design/names.md): digits, the signs above,
    and modifier letters (category Lm), so the ordinals ª and º, plain letters (Lo), are left out. A modifier letter
    standing for anything but one letter (by the same file, not Python's own older Unicode) is a Unicode this script
    doesn't understand, and stops the build."""
    bases = {}
    fields_of = unicode_data_fields(unicode_data_text)
    for code_point, fields in fields_of.items():
        decomposition = fields[4] if len(fields) > 4 else ""
        if not decomposition.startswith("<super> "):
            continue
        parts = [int(part, 16) for part in decomposition.split()[1:]]
        category = fields[1]
        if len(parts) != 1:
            continue
        plain = parts[0]
        if category == "Lm":
            if not fields_of.get(plain, ["", "Cn"])[1].startswith("L"):
                raise UcdError(f"UnicodeData.txt: superscript letter {code_point:04X} stands for {plain:04X}")
            bases[code_point] = plain
        elif ord("0") <= plain <= ord("9"):
            bases[code_point] = plain
        elif plain in SUPERSCRIPT_SIGNS:
            bases[code_point] = SUPERSCRIPT_SIGNS[plain]
    return bases


class QuickCheck(IntEnum):
    """NFC_QC: yes never joins the character before, maybe may, no never appears in NFC (UAX #15 §9)."""

    yes = 0
    maybe = 1
    no = 2


@dataclass(frozen=True)
class NormalizationClass:
    """What NFC needs to know of a character; characters alike share one row of the class table."""

    combining_class: int
    quick_check: QuickCheck
    decomposes: bool
    combines_forward: bool


@dataclass
class NormalizationData:
    # The class table's rows, the plain character's first, then in the order code points first use them.
    classes: list
    # Each code point's row in classes.
    class_of: list
    # {code point: its canonical decomposition, expanded all the way}; Hangul syllables are left to the code.
    decompositions: dict
    # {(first, second): composite} for the primary composites (UAX #15 D114), Hangul aside.
    compositions: dict


def unicode_data_fields(text):
    """{code point: fields} for UnicodeData.txt's lines; First and Last lines of a range are read as two lines, which
    is enough as ranges have no decomposition and combining class 0."""
    return {first: fields for (first, _), fields in read_lines(text, "UnicodeData.txt")}


def canonical_decompositions(fields_of):
    """{code point: [code points]} as written, compatibility decompositions (those with a <tag>) left out."""
    written = {}
    for code_point, fields in fields_of.items():
        decomposition = fields[4]
        if decomposition and not decomposition.startswith("<"):
            written[code_point] = [int(part, 16) for part in decomposition.split()]
    return written


def expanded(code_point, written):
    if code_point not in written:
        return [code_point]
    return [part for first in written[code_point] for part in expanded(first, written)]


def quick_check_values(properties_text):
    """{code point: QuickCheck} for NFC_QC's No and Maybe lines of DerivedNormalizationProps.txt; others are Yes."""
    values = {"N": QuickCheck.no, "M": QuickCheck.maybe}
    quick_checks = {}
    for (first, last), fields in read_lines(properties_text, "DerivedNormalizationProps.txt"):
        if len(fields) == 2 and fields[0] == "NFC_QC":
            for code_point in range(first, last + 1):
                quick_checks[code_point] = values[fields[1]]
    return quick_checks


def check_quick_checks(quick_checks, exclusions, compositions, written):
    """No must be exactly the excluded characters and Maybe exactly those that may join one before: a pair's second
    character, Hangul's vowels and finals, and composites whose decomposition starts with one of those (12 in
    Unicode 18.0, as U+113C5). What the pairs say must be what the file says, or this is a Unicode the generator
    doesn't understand."""
    noes = {code_point for code_point, value in quick_checks.items() if value == QuickCheck.no}
    maybes = {code_point for code_point, value in quick_checks.items() if value == QuickCheck.maybe}
    joining = {second for _, second in compositions} | set(HANGUL_VOWELS) | set(HANGUL_FINALS)
    # Fully expanded: U+16126 is U+16121 + U+1611F, and U+16121 is U+1611E + U+1611E.
    starts_joining = {code_point for code_point in written if expanded(code_point, written)[0] in joining}
    joining |= starts_joining - exclusions
    if noes != exclusions:
        raise UcdError(f"NFC_QC No differs from Full_Composition_Exclusion at {sorted(noes ^ exclusions)[:5]}")
    if maybes != joining:
        raise UcdError(f"NFC_QC Maybe differs from the pairs' second characters at {sorted(maybes ^ joining)[:5]}")


def normalization_data(unicode_data_text, properties_text):
    fields_of = unicode_data_fields(unicode_data_text)
    written = canonical_decompositions(fields_of)
    exclusions = binary_property(properties_text, "DerivedNormalizationProps.txt", "Full_Composition_Exclusion")
    compositions = {
        tuple(parts): code_point
        for code_point, parts in written.items()
        if len(parts) == 2 and code_point not in exclusions
    }
    quick_checks = quick_check_values(properties_text)
    check_quick_checks(quick_checks, exclusions, compositions, written)
    firsts = {first for first, _ in compositions}
    plain = NormalizationClass(0, QuickCheck.yes, False, False)
    classes = [plain]
    row_of = {plain: 0}
    class_of = [0] * CODE_POINT_LIMIT
    for code_point in sorted(set(fields_of) | set(quick_checks)):
        fields = fields_of.get(code_point)
        row = NormalizationClass(
            combining_class=int(fields[2]) if fields else 0,
            quick_check=quick_checks.get(code_point, QuickCheck.yes),
            decomposes=code_point in written,
            combines_forward=code_point in firsts,
        )
        if row not in row_of:
            row_of[row] = len(classes)
            classes.append(row)
        class_of[code_point] = row_of[row]
    if len(classes) > MOST_CLASSES:
        raise UcdError(f"{len(classes)} normalization classes; a byte holds {MOST_CLASSES}")
    decompositions = {code_point: expanded(code_point, written) for code_point in sorted(written)}
    return NormalizationData(classes, class_of, decompositions, compositions)
