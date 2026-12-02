#include "unicode/superscripts.h"

#include "unicode/superscript_bases.h"

#include <algorithm>

namespace unicode {

// A few hundred pairs, found by binary search; read only for a superscript after a value.
char32_t superscriptBase(char32_t c) {
    const auto found = std::ranges::lower_bound(superscriptBases, c, {}, &SuperscriptBase::superscript);
    return found != superscriptBases.end() && found->superscript == c ? found->base : 0;
}

} // namespace unicode
