#include "test.h"

#include "process_helpers.h"

#include "unicode/nfc.h"

#include <cstdint>
#include <set>
#include <string>
#include <string_view>
#include <vector>

using unicode::QuickCheck;
using unicode::quickCheckNfc;

namespace {

std::u32string nfc(std::u32string_view text) {
    std::u32string result;
    unicode::toNfc(text, result);
    return result;
}

std::filesystem::path ucdFolder() {
    return repoFolder() / "build" / "third_party" / "UCD";
}

std::vector<std::string_view> split(std::string_view text, char separator) {
    std::vector<std::string_view> parts;
    while (true) {
        const std::size_t end = text.find(separator);
        parts.push_back(text.substr(0, end));
        if (end == std::string_view::npos) {
            return parts;
        }
        text.remove_prefix(end + 1);
    }
}

char32_t hexCodePoint(std::string_view hex) {
    return static_cast<char32_t>(std::stoul(std::string(hex), nullptr, 16));
}

// "1E0A 0323" as the code points it names.
std::u32string codePoints(std::string_view hexList) {
    std::u32string text;
    for (std::string_view hex : split(hexList, ' ')) {
        if (!hex.empty()) {
            text += hexCodePoint(hex);
        }
    }
    return text;
}

// One line of NormalizationTest.txt: source; NFC; NFD; NFKC; NFKD.
struct TestLine {
    std::u32string columns[5];
    int part = 0;
    int lineNumber = 0;
};

std::vector<TestLine> unicodesTestLines() {
    std::vector<TestLine> lines;
    int part = -1;
    int lineNumber = 0;
    for (std::string_view line : split(bytesOf(ucdFolder() / "NormalizationTest.txt"), '\n')) {
        ++lineNumber;
        if (line.starts_with("@Part")) {
            part = line[5] - '0';
        }
        if (line.empty() || line[0] == '#' || line[0] == '@') {
            continue;
        }
        const std::vector<std::string_view> fields = split(line, ';');
        TestLine parsed = {.part = part, .lineNumber = lineNumber};
        for (int column = 0; column < 5; ++column) {
            parsed.columns[column] = codePoints(fields[column]);
        }
        lines.push_back(std::move(parsed));
    }
    return lines;
}

// Every code point UnicodeData.txt assigns, ranges written as First and Last lines included.
std::vector<char32_t> assignedCodePoints() {
    std::vector<char32_t> assigned;
    char32_t rangeStart = 0;
    for (std::string_view line : split(bytesOf(ucdFolder() / "UnicodeData.txt"), '\n')) {
        if (line.empty()) {
            continue;
        }
        const std::vector<std::string_view> fields = split(line, ';');
        const char32_t codePoint = hexCodePoint(fields[0]);
        if (fields[1].ends_with(", First>")) {
            rangeStart = codePoint;
        } else if (fields[1].ends_with(", Last>")) {
            for (char32_t inside = rangeStart; inside <= codePoint; ++inside) {
                assigned.push_back(inside);
            }
        } else {
            assigned.push_back(codePoint);
        }
    }
    return assigned;
}

} // namespace

TEST(aLetterAndItsAccentBecomeOneCharacter) {
    CHECK_EQUAL(nfc(U"e\U00000301"), std::u32string(U"\U000000E9"));
    CHECK_EQUAL(nfc(U"gro\U00000308\U000000DFe"), std::u32string(U"gr\U000000F6\U000000DFe"));
}

TEST(textAlreadyInNfcIsUnchanged) {
    CHECK_EQUAL(nfc(U"velocity"), std::u32string(U"velocity"));
    CHECK_EQUAL(nfc(U"\U000003B8\U00002080"), std::u32string(U"\U000003B8\U00002080"));
    CHECK_EQUAL(nfc(U""), std::u32string());
}

// The Ångström sign is a second spelling of Å: it never survives NFC.
TEST(aSingletonBecomesTheCharacterItStandsFor) {
    CHECK_EQUAL(nfc(U"\U0000212B"), std::u32string(U"\U000000C5"));
}

// Marks are put in Unicode's order before composing: a dot below comes before an acute, whichever was typed first.
TEST(marksAreOrderedThenComposed) {
    CHECK_EQUAL(nfc(U"a\U00000301\U00000323"), std::u32string(U"\U00001EA1\U00000301"));
    CHECK_EQUAL(nfc(U"a\U00000323\U00000301"), std::u32string(U"\U00001EA1\U00000301"));
}

// Hangul is composed by arithmetic: the jamo G, A and final G make the syllable GAG.
TEST(hangulJamoBecomeOneSyllable) {
    CHECK_EQUAL(nfc(U"\U00001100\U00001161\U000011A8"), std::u32string(U"\U0000AC01"));
    CHECK_EQUAL(nfc(U"\U00001100\U00001161"), std::u32string(U"\U0000AC00"));
    CHECK_EQUAL(nfc(U"\U0000AC00\U000011A8"), std::u32string(U"\U0000AC01"));
    CHECK_EQUAL(nfc(U"\U0000AC01"), std::u32string(U"\U0000AC01"));
}

// The buffer the caller keeps is cleared first, never added to.
TEST(theResultIsClearedFirst) {
    std::u32string result = U"left over";
    unicode::toNfc(U"x", result);
    CHECK_EQUAL(result, std::u32string(U"x"));
}

TEST(theQuickCheckSaysYesNoOrMaybe) {
    CHECK(quickCheckNfc(U"velocity") == QuickCheck::yes);
    CHECK(quickCheckNfc(U"\U000000E9") == QuickCheck::yes);
    CHECK(quickCheckNfc(U"e\U00000301") == QuickCheck::maybe);
    CHECK(quickCheckNfc(U"\U0000212B") == QuickCheck::no);
    // Marks out of Unicode's order are never NFC.
    CHECK(quickCheckNfc(U"a\U00000301\U00000323") == QuickCheck::no);
}

// Unicode's own test, all six parts: c2 == NFC(c1) == NFC(c2) == NFC(c3), and c4 == NFC(c4) == NFC(c5). The quick
// check must never say yes where NFC changes the text.
TEST(unicodesNormalizationTestPasses) {
    const std::vector<TestLine> lines = unicodesTestLines();
    REQUIRE(lines.size() > 19000);
    std::set<int> parts;
    for (const TestLine& line : lines) {
        parts.insert(line.part);
        const std::u32string(&c)[5] = line.columns;
        const std::string where = "NormalizationTest.txt line " + std::to_string(line.lineNumber);
        const bool holds =
            nfc(c[0]) == c[1] && nfc(c[1]) == c[1] && nfc(c[2]) == c[1] && nfc(c[3]) == c[3] && nfc(c[4]) == c[3];
        if (!holds) {
            test::recordFailure(where, 0, "NFC differs from Unicode's");
        }
        for (const std::u32string& column : c) {
            if (quickCheckNfc(column) == QuickCheck::yes && nfc(column) != column) {
                test::recordFailure(where, 0, "the quick check says yes, but NFC changes it");
            }
        }
    }
    CHECK_EQUAL(parts, (std::set<int>{0, 1, 2, 3, 4, 5}));
}

// Unicode's rule beside its test: every assigned character not in Part 1 is its own NFC.
TEST(everyOtherCharacterIsItsOwnNfc) {
    std::set<char32_t> inPartOne;
    for (const TestLine& line : unicodesTestLines()) {
        if (line.part == 1) {
            inPartOne.insert(line.columns[0][0]);
        }
    }
    const std::vector<char32_t> assigned = assignedCodePoints();
    REQUIRE(assigned.size() > 290000);
    int wrong = 0;
    for (char32_t codePoint : assigned) {
        const std::u32string alone(1, codePoint);
        if (!inPartOne.contains(codePoint) && nfc(alone) != alone && ++wrong <= 5) {
            test::recordFailure("UnicodeData.txt", 0, std::format("U+{:04X} isn't its own NFC", +codePoint));
        }
    }
    CHECK_EQUAL(wrong, 0);
}
