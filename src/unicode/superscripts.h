#pragma once

// What a superscript stands for in a power: `²` is 2, `⁻` is -, `ⁿ` is n (the user's rules, docs/design/names.md).
namespace unicode {

// The plain character, or 0 for a superscript with no meaning in a power (`ª`, `™`) and for anything else.
char32_t superscriptBase(char32_t c);

} // namespace unicode
