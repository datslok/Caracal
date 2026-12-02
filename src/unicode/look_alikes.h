#pragma once

// True look-alikes are the same character (the user's rule, docs/design/syntax.md): a small fixed list, each entry
// added by the user's decision, as Julia keeps one. NFC already joins characters Unicode calls the same (Kelvin's
// sign and K); this list is for those it keeps apart.
namespace unicode {

// The character c looks like, or c itself when it's not on the list.
char32_t withoutLookAlike(char32_t c);

} // namespace unicode
