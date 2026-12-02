#include "test.h"

#include "unicode/utf8.h"

#include <string>

using unicode::appendUtf8;
using unicode::decodeUtf8;

TEST(oneToFourBytesDecodeToTheirCharacter) {
    const std::string text = "a\U000000E9\U000003B8\U00004E2D\U0001D465";
    const auto letter = decodeUtf8(text, 0);
    CHECK(letter.codePoint == U'a');
    CHECK_EQUAL(letter.length, 1);
    CHECK(decodeUtf8(text, 1).codePoint == U'\U000000E9');
    CHECK(decodeUtf8(text, 3).codePoint == U'\U000003B8');
    const auto chinese = decodeUtf8(text, 5);
    CHECK(chinese.codePoint == U'\U00004E2D');
    CHECK_EQUAL(chinese.length, 3);
    const auto italic = decodeUtf8(text, 8);
    CHECK(italic.codePoint == U'\U0001D465');
    CHECK_EQUAL(italic.length, 4);
    CHECK(italic.valid);
}

// Unicode's table 3-7 of well-formed sequences: each of these is one bad byte, so the lexer moves on by one.
TEST(badBytesAreInvalidOneByteAtATime) {
    const std::string bad[] = {
        "\x80",             // a continuation byte alone
        "\xC0\xAF",         // an overlong '/'
        "\xE0\x80\xAF",     // overlong in three bytes
        "\xED\xA0\x80",     // a surrogate, U+D800
        "\xF4\x90\x80\x80", // past U+10FFFF
        "\xF5\x80\x80\x80", // a byte UTF-8 never uses
        "\xE4\xB8",         // cut short at the end of the text
        "\xE4\x41",         // cut short by an ASCII letter
        "\xE4\xB8\xFF",     // a third byte that is no continuation
    };
    for (const std::string& text : bad) {
        const auto decoded = decodeUtf8(text, 0);
        CHECK(!decoded.valid);
        CHECK_EQUAL(decoded.length, 1);
    }
}

TEST(theEdgesOfEachLengthAreValid) {
    const std::string edges[] = {"\x7F",         "\xC2\x80",         "\xDF\xBF",        "\xE0\xA0\x80",
                                 "\xEF\xBF\xBF", "\xF0\x90\x80\x80", "\xF4\x8F\xBF\xBF"};
    for (const std::string& text : edges) {
        const auto decoded = decodeUtf8(text, 0);
        CHECK(decoded.valid);
        CHECK_EQUAL(decoded.length, text.size());
    }
}

TEST(appendingWritesUtf8) {
    std::string text;
    appendUtf8(U'a', text);
    appendUtf8(U'\U000000E9', text);
    appendUtf8(U'\U00004E2D', text);
    appendUtf8(U'\U0001D465', text);
    CHECK_EQUAL(text, "a\U000000E9\U00004E2D\U0001D465");
}
