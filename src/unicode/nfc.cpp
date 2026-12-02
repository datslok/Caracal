#include "unicode/nfc.h"

#include <algorithm>
#include <utility>

namespace unicode {

namespace {

// Hangul's syllables are arithmetic, not table data (Unicode's chapter 3, §3.12).
constexpr char32_t syllableBase = 0xAC00;
constexpr char32_t leadingBase = 0x1100;
constexpr char32_t vowelBase = 0x1161;
constexpr char32_t trailingBase = 0x11A7;
constexpr char32_t leadingCount = 19;
constexpr char32_t vowelCount = 21;
constexpr char32_t trailingCount = 28;
constexpr char32_t syllablesPerLeading = vowelCount * trailingCount;
constexpr char32_t syllableCount = leadingCount * syllablesPerLeading;

bool isSyllable(char32_t codePoint) {
    return codePoint >= syllableBase && codePoint < syllableBase + syllableCount;
}

std::uint8_t combiningClass(char32_t codePoint) {
    return normalizationClass(codePoint).combiningClass;
}

void decomposeSyllable(char32_t syllable, std::u32string& result) {
    const char32_t index = syllable - syllableBase;
    result += leadingBase + index / syllablesPerLeading;
    result += vowelBase + index % syllablesPerLeading / trailingCount;
    // A remainder of 0 means no final consonant: U+11A7 is none.
    if (index % trailingCount != 0) {
        result += trailingBase + index % trailingCount;
    }
}

void decompose(char32_t codePoint, std::u32string& result) {
    if (isSyllable(codePoint)) {
        decomposeSyllable(codePoint, result);
        return;
    }
    if (!normalizationClass(codePoint).decomposes) {
        result += codePoint;
        return;
    }
    // The table is sorted by code point; decompositions are expanded all the way when generated.
    const auto found = std::ranges::lower_bound(decompositions, codePoint, {}, &Decomposition::codePoint);
    result.append(decomposedCodePoints.subspan(found->start, found->length).begin(),
                  decomposedCodePoints.subspan(found->start, found->length).end());
}

// Unicode's canonical order (D108): marks swap while the one before has a higher class; equal classes keep their
// order and a starter (class 0) never moves. Runs of marks are short, so an insertion sort.
void orderMarks(std::u32string& text) {
    for (std::size_t index = 1; index < text.size(); ++index) {
        const std::uint8_t ownClass = combiningClass(text[index]);
        if (ownClass == 0) {
            continue;
        }
        for (std::size_t place = index; place > 0 && combiningClass(text[place - 1]) > ownClass; --place) {
            std::swap(text[place - 1], text[place]);
        }
    }
}

// The primary composite of two characters (UAX #15 D114), or 0 when they don't compose.
char32_t composite(char32_t first, char32_t second) {
    const bool isLeading = first >= leadingBase && first < leadingBase + leadingCount;
    if (isLeading && second >= vowelBase && second < vowelBase + vowelCount) {
        return syllableBase + ((first - leadingBase) * vowelCount + (second - vowelBase)) * trailingCount;
    }
    // A syllable without a final consonant, then a final consonant: U+11A7 itself is none.
    const bool hasNoFinal = isSyllable(first) && (first - syllableBase) % trailingCount == 0;
    if (hasNoFinal && second > trailingBase && second < trailingBase + trailingCount) {
        return first + (second - trailingBase);
    }
    if (!normalizationClass(first).combinesForward) {
        return 0;
    }
    const auto found = std::ranges::lower_bound(compositions, std::pair{first, second}, {}, [](const Composition& row) {
        return std::pair{row.first, row.second};
    });
    if (found == compositions.end() || found->first != first || found->second != second) {
        return 0;
    }
    return found->composite;
}

// Canonical composition (D117), in place: each character joins the last starter unless something between blocks
// it, one of class 0 or of a class at least its own (D115). A composite may compose again, so the starter is read
// anew each time.
void compose(std::u32string& text) {
    std::size_t starter = std::u32string::npos;
    std::size_t kept = 0;
    for (const char32_t character : text) {
        const std::uint8_t ownClass = combiningClass(character);
        if (starter != std::u32string::npos) {
            const std::uint8_t lastClass = combiningClass(text[kept - 1]);
            const bool blocked = kept - 1 != starter && (lastClass == 0 || lastClass >= ownClass);
            const char32_t joined = blocked ? 0 : composite(text[starter], character);
            if (joined != 0) {
                text[starter] = joined;
                continue;
            }
        }
        if (ownClass == 0) {
            starter = kept;
        }
        text[kept++] = character;
    }
    text.resize(kept);
}

} // namespace

QuickCheck quickCheckNfc(std::u32string_view text) {
    QuickCheck result = QuickCheck::yes;
    std::uint8_t lastClass = 0;
    for (const char32_t character : text) {
        const NormalizationClass& found = normalizationClass(character);
        if (found.combiningClass != 0 && lastClass > found.combiningClass) {
            return QuickCheck::no;
        }
        if (found.quickCheck == QuickCheck::no) {
            return QuickCheck::no;
        }
        if (found.quickCheck == QuickCheck::maybe) {
            result = QuickCheck::maybe;
        }
        lastClass = found.combiningClass;
    }
    return result;
}

void toNfc(std::u32string_view text, std::u32string& result) {
    result.clear();
    for (const char32_t character : text) {
        decompose(character, result);
    }
    orderMarks(result);
    compose(result);
}

} // namespace unicode
