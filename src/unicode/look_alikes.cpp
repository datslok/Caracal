#include "unicode/look_alikes.h"

#include <array>

namespace unicode {

namespace {

struct LookAlike {
    char32_t from;
    char32_t to;
};

// The one home of the list; each entry is the user's decision, with its date (docs/design/syntax.md).
constexpr std::array lookAlikes{
    // The micro sign (AltGr+M on many keyboards) is Greek mu; Dec 2 2026.
    LookAlike{.from = U'\U000000B5', .to = U'\U000003BC'},
    // The minus sign, as in formulas pasted from a PDF, is the hyphen-minus; Dec 2 2026.
    LookAlike{.from = U'\U00002212', .to = U'-'},
};

} // namespace

char32_t withoutLookAlike(char32_t c) {
    for (const LookAlike& entry : lookAlikes) {
        if (entry.from == c) {
            return entry.to;
        }
    }
    return c;
}

} // namespace unicode
