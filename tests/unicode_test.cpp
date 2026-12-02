#include "test.h"

#include "unicode/look_alikes.h"
#include "unicode/name_class.h"
#include "unicode/screen_width.h"
#include "unicode/superscripts.h"

using unicode::NameClass;
using unicode::nameClass;
using unicode::withoutLookAlike;

// The user's list (docs/design/syntax.md): the micro sign is Greek mu, the minus sign is the hyphen-minus.
TEST(lookAlikesBecomeTheCharacterTheyLookLike) {
    CHECK(withoutLookAlike(U'\U000000B5') == U'\U000003BC');
    CHECK(withoutLookAlike(U'\U00002212') == U'-');
}

TEST(everythingElseIsItself) {
    CHECK(withoutLookAlike(U'\U000003BC') == U'\U000003BC');
    CHECK(withoutLookAlike(U'-') == U'-');
    CHECK(withoutLookAlike(U'a') == U'a');
    // Not on the list: Kelvin's sign is left to NFC, which already turns it into K.
    CHECK(withoutLookAlike(U'\U0000212A') == U'\U0000212A');
}

TEST(lettersOfEveryAlphabetStartNames) {
    CHECK(nameClass(U'a') == NameClass::start);
    CHECK(nameClass(U'Z') == NameClass::start);
    CHECK(nameClass(U'ö') == NameClass::start);
    CHECK(nameClass(U'θ') == NameClass::start);
    CHECK(nameClass(U'Δ') == NameClass::start);
    CHECK(nameClass(U'中') == NameClass::start);
}

// Past U+FFFF a lookup takes another path through the table: maths italic x and a rare Chinese character.
TEST(lettersPastTheFirst65536StartNames) {
    CHECK(nameClass(U'𝑥') == NameClass::start);
    CHECK(nameClass(U'𠀀') == NameClass::start);
    CHECK(nameClass(U'𝟎') == NameClass::continuing);
}

TEST(digitsAndUnderscoresContinueNames) {
    CHECK(nameClass(U'0') == NameClass::continuing);
    CHECK(nameClass(U'9') == NameClass::continuing);
    CHECK(nameClass(U'_') == NameClass::continuing);
    // A combining accent, as in e followed by U+0301.
    CHECK(nameClass(U'\U00000301') == NameClass::continuing);
}

// To Unicode ᵢ and ₙ are letters that may start a name; Caracal's table keeps them apart as subscripts.
TEST(subscriptsAreTheirOwnClass) {
    CHECK(nameClass(U'₀') == NameClass::subscript);
    CHECK(nameClass(U'₉') == NameClass::subscript);
    CHECK(nameClass(U'ₙ') == NameClass::subscript);
    CHECK(nameClass(U'ᵢ') == NameClass::subscript);
    CHECK(nameClass(U'ⱼ') == NameClass::subscript);
}

TEST(superscriptsAreTheirOwnClass) {
    CHECK(nameClass(U'²') == NameClass::superscript);
    CHECK(nameClass(U'⁰') == NameClass::superscript);
    CHECK(nameClass(U'⁻') == NameClass::superscript);
    CHECK(nameClass(U'ⁿ') == NameClass::superscript);
}

TEST(primesAreTheirOwnClass) {
    CHECK(nameClass(U'′') == NameClass::prime);
    CHECK(nameClass(U'″') == NameClass::prime);
    CHECK(nameClass(U'‴') == NameClass::prime);
    CHECK(nameClass(U'⁗') == NameClass::prime);
    CHECK(nameClass(U'\'') == NameClass::other);
}

TEST(symbolsSpacesAndEmojiAreNotNames) {
    CHECK(nameClass(U' ') == NameClass::other);
    CHECK(nameClass(U'≤') == NameClass::other);
    CHECK(nameClass(U'+') == NameClass::other);
    CHECK(nameClass(U'😀') == NameClass::other);
}

// Any number at all is safe to look up, including those past the last code point.
TEST(theEndsOfTheRangeAreSafe) {
    CHECK(nameClass(0x10FFFF) == NameClass::other);
    CHECK(nameClass(0x110000) == NameClass::other);
    CHECK(nameClass(0xFFFFFFFF) == NameClass::other);
}

// What a superscript stands for in a power (the user's rules, docs/design/names.md); nothing for the rest.
TEST(superscriptsStandForTheirPlainCharacter) {
    CHECK(unicode::superscriptBase(U'\U000000B2') == U'2');
    CHECK(unicode::superscriptBase(U'\U00002070') == U'0');
    CHECK(unicode::superscriptBase(U'\U0000207B') == U'-');
    CHECK(unicode::superscriptBase(U'\U0000207F') == U'n');
    CHECK(unicode::superscriptBase(U'\U00001D5D') == U'\U000003B2');
    CHECK(unicode::superscriptBase(U'\U000000AA') == 0);
    CHECK(unicode::superscriptBase(U'\U00002122') == 0);
    CHECK(unicode::superscriptBase(U'n') == 0);
}

// Unicode 18.0's own widths, as generated: what places a message's `^^^^` (docs/design/errors.md).
TEST(screenWidthsComeFromUnicodesData) {
    using unicode::ScreenWidth;
    using unicode::screenWidth;
    CHECK(screenWidth(U'a') == ScreenWidth::one);
    CHECK(screenWidth(U'\U000003B8') == ScreenWidth::one);  // θ
    CHECK(screenWidth(U'\U000000AD') == ScreenWidth::one);  // the soft hyphen shows
    CHECK(screenWidth(U'\U00000302') == ScreenWidth::zero); // a combining circumflex
    CHECK(screenWidth(U'\U0000200D') == ScreenWidth::zero); // the zero width joiner
    CHECK(screenWidth(U'\U00001161') == ScreenWidth::zero); // a Hangul vowel joins the syllable before
    CHECK(screenWidth(U'\U00004E2D') == ScreenWidth::two);  // 中
    CHECK(screenWidth(U'\U0000FF21') == ScreenWidth::two);  // a fullwidth A
    CHECK(screenWidth(U'\U0001F600') == ScreenWidth::two);  // an emoji
}
