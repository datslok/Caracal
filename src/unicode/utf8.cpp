#include "unicode/utf8.h"

namespace unicode {

namespace {

struct Lead {
    std::uint32_t length;
    char32_t bits;
    // The second byte's range, narrower than 0x80..0xBF after E0, ED, F0 and F4 (Unicode's table 3-7).
    unsigned char secondLow;
    unsigned char secondHigh;
};

// What a first byte says; a length of 0 for a byte that never starts a character.
Lead leadOf(unsigned char byte) {
    if (byte < 0x80) {
        return {.length = 1, .bits = byte, .secondLow = 0, .secondHigh = 0};
    }
    if (byte >= 0xC2 && byte <= 0xDF) {
        return {.length = 2, .bits = byte & 0x1Fu, .secondLow = 0x80, .secondHigh = 0xBF};
    }
    if (byte >= 0xE0 && byte <= 0xEF) {
        const unsigned char low = byte == 0xE0 ? 0xA0 : 0x80;
        const unsigned char high = byte == 0xED ? 0x9F : 0xBF;
        return {.length = 3, .bits = byte & 0x0Fu, .secondLow = low, .secondHigh = high};
    }
    if (byte >= 0xF0 && byte <= 0xF4) {
        const unsigned char low = byte == 0xF0 ? 0x90 : 0x80;
        const unsigned char high = byte == 0xF4 ? 0x8F : 0xBF;
        return {.length = 4, .bits = byte & 0x07u, .secondLow = low, .secondHigh = high};
    }
    return {.length = 0, .bits = 0, .secondLow = 0, .secondHigh = 0};
}

} // namespace

DecodedCharacter decodeUtf8(std::string_view text, std::size_t offset) {
    const Lead lead = leadOf(static_cast<unsigned char>(text[offset]));
    if (lead.length == 0 || offset + lead.length > text.size()) {
        return {};
    }
    char32_t codePoint = lead.bits;
    for (std::uint32_t index = 1; index < lead.length; ++index) {
        const auto byte = static_cast<unsigned char>(text[offset + index]);
        const unsigned char low = index == 1 ? lead.secondLow : 0x80;
        const unsigned char high = index == 1 ? lead.secondHigh : 0xBF;
        if (byte < low || byte > high) {
            return {};
        }
        codePoint = (codePoint << 6) | (byte & 0x3Fu);
    }
    return {.codePoint = codePoint, .length = lead.length, .valid = true};
}

void appendUtf8(char32_t codePoint, std::string& text) {
    if (codePoint < 0x80) {
        text += static_cast<char>(codePoint);
        return;
    }
    if (codePoint < 0x800) {
        text += static_cast<char>(0xC0 | (codePoint >> 6));
    } else if (codePoint < 0x10000) {
        text += static_cast<char>(0xE0 | (codePoint >> 12));
        text += static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
    } else {
        text += static_cast<char>(0xF0 | (codePoint >> 18));
        text += static_cast<char>(0x80 | ((codePoint >> 12) & 0x3F));
        text += static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
    }
    text += static_cast<char>(0x80 | (codePoint & 0x3F));
}

} // namespace unicode
