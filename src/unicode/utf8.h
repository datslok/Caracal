#pragma once

#include <cstdint>
#include <string>
#include <string_view>

// UTF-8 read and written by hand: a few lines, where a library would be outside code (CLAUDE.md rule 12).
namespace unicode {

struct DecodedCharacter {
    char32_t codePoint = 0;
    // The bytes it takes; 1 for an invalid byte, so a reader always moves on.
    std::uint32_t length = 1;
    bool valid = false;
};

// The character starting at offset, which is inside text. Only Unicode's well-formed sequences (its table 3-7) are
// valid: no overlong forms, no surrogates, nothing past U+10FFFF.
DecodedCharacter decodeUtf8(std::string_view text, std::size_t offset);

// codePoint, which is a valid character, added to the end of text.
void appendUtf8(char32_t codePoint, std::string& text);

} // namespace unicode
