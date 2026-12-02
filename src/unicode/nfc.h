#pragma once

#include "unicode/normalization.h"

#include <string>
#include <string_view>

// NFC, so that names that look the same are the same (the user's rule, docs/design/syntax.md); how it works:
// docs/research/NFC.md and docs/architecture/unicode.md.
namespace unicode {

// Whether text is NFC as it stands: yes and no are certain, maybe needs toNfc to tell (UAX #15 §9). One lookup a
// character, so a name is checked before any work is done on it.
QuickCheck quickCheckNfc(std::u32string_view text);

// text in NFC, written into result, which is cleared first: a caller that keeps result allocates nothing once it
// has grown to the longest name.
void toNfc(std::u32string_view text, std::u32string& result);

} // namespace unicode
