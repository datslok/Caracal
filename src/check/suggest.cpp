#include "check/suggest.h"

#include "unicode/utf8.h"

#include <algorithm>
#include <limits>
#include <vector>

namespace check {

namespace {

std::u32string codePoints(std::string_view text) {
    std::u32string result;
    for (std::size_t offset = 0; offset < text.size();) {
        const unicode::DecodedCharacter character = unicode::decodeUtf8(text, offset);
        result.push_back(character.codePoint);
        offset += character.length;
    }
    return result;
}

// Only ASCII letters fold: names are checked and NFC-normalised by the lexer, and full Unicode case folding would be
// a table of its own for a hint.
bool sameIgnoringCase(std::string_view first, std::string_view second) {
    auto lower = [](char letter) {
        return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter;
    };
    return first.size() == second.size() &&
           std::equal(first.begin(), first.end(), second.begin(),
                      [&](char left, char right) { return lower(left) == lower(right); });
}

} // namespace

std::size_t suggestionLimit(std::size_t characters) {
    // One letter gets no guess: every other one-letter name would be one edit away.
    return characters < 2 ? 0 : std::max<std::size_t>(characters, 3) / 3;
}

std::size_t editDistance(std::string_view first, std::string_view second) {
    const std::u32string a = codePoints(first);
    const std::u32string b = codePoints(second);
    // Three rows of the table: two back, one back and this one, as a swap looks two rows back.
    std::vector<std::size_t> twoBack(b.size() + 1);
    std::vector<std::size_t> previous(b.size() + 1);
    std::vector<std::size_t> current(b.size() + 1);
    for (std::size_t column = 0; column <= b.size(); ++column) {
        previous[column] = column;
    }
    for (std::size_t row = 1; row <= a.size(); ++row) {
        current[0] = row;
        for (std::size_t column = 1; column <= b.size(); ++column) {
            const std::size_t change = a[row - 1] == b[column - 1] ? 0 : 1;
            current[column] = std::min({previous[column] + 1, current[column - 1] + 1, previous[column - 1] + change});
            const bool swapped = row > 1 && column > 1 && a[row - 1] == b[column - 2] && a[row - 2] == b[column - 1];
            if (swapped) {
                current[column] = std::min(current[column], twoBack[column - 2] + 1);
            }
        }
        std::swap(twoBack, previous);
        std::swap(previous, current);
    }
    return previous[b.size()];
}

std::optional<std::size_t> closestName(std::string_view typed, std::span<const std::string_view> candidates) {
    for (std::size_t index = 0; index < candidates.size(); ++index) {
        if (sameIgnoringCase(typed, candidates[index])) {
            return index;
        }
    }
    const std::size_t limit = suggestionLimit(codePoints(typed).size());
    std::optional<std::size_t> best;
    std::size_t bestDistance = std::numeric_limits<std::size_t>::max();
    for (std::size_t index = 0; index < candidates.size(); ++index) {
        const std::size_t distance = editDistance(typed, candidates[index]);
        if (distance <= limit && distance < bestDistance) {
            best = index;
            bestDistance = distance;
        }
    }
    return best;
}

} // namespace check
