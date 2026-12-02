#include "lex/lexer.h"

#include "unicode/look_alikes.h"
#include "unicode/nfc.h"
#include "unicode/normalization.h"

#include <algorithm>
#include <format>

namespace lex {

using unicode::NameClass;

namespace {

// Unicode's stream-safe limit (UAX #15 §13); the user's choice, docs/design/names.md. NFC sorts each run of marks,
// so the cap keeps that work in step with the file's length.
constexpr std::uint32_t mostMarksInARow = 30;

// The primes in order, for the fix offered for `x'`, `x''` and so on: ′ ″ ‴ ⁗.
constexpr std::string_view primesByCount[] = {"\U00002032", "\U00002033", "\U00002034", "\U00002057"};

bool isBody(NameClass nameClass) {
    return nameClass == NameClass::start || nameClass == NameClass::continuing;
}

NameClass asciiNameClass(char character) {
    if ((character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z')) {
        return NameClass::start;
    }
    if ((character >= '0' && character <= '9') || character == '_') {
        return NameClass::continuing;
    }
    return NameClass::other;
}

struct NameCharacter {
    NameClass nameClass = NameClass::other;
    std::uint32_t length = 1;
    bool isMark = false;
};

NameCharacter nameCharacterAt(std::string_view text, std::uint32_t at) {
    const auto first = static_cast<unsigned char>(text[at]);
    if (first < 0x80) {
        return {.nameClass = asciiNameClass(text[at]), .length = 1, .isMark = false};
    }
    const unicode::DecodedCharacter character = unicode::decodeUtf8(text, at);
    if (!character.valid) {
        return {};
    }
    return {.nameClass = nameClassInLexer(character.codePoint),
            .length = character.length,
            .isMark = unicode::normalizationClass(character.codePoint).combiningClass != 0};
}

// A name read up to its end, and what is wrong with it: a name has a body, then subscripts, then primes.
struct NameScan {
    std::uint32_t end = 0;
    // Where a letter or digit follows a subscript or prime (`x₁y`), and which of the two came before it.
    std::uint32_t bodyAfterEnd = 0;
    NameClass endBeforeBody = NameClass::other;
    bool subscriptAfterPrime = false;
    std::uint32_t mostMarks = 0;
    bool asciiOnly = true;
};

NameScan scanName(std::string_view text, std::uint32_t start) {
    NameScan scan;
    NameClass part = NameClass::start;
    std::uint32_t marksInARow = 0;
    std::uint32_t at = start;
    while (at < text.size()) {
        const NameCharacter character = nameCharacterAt(text, at);
        if (character.nameClass == NameClass::other || character.nameClass == NameClass::superscript) {
            break;
        }
        if (isBody(character.nameClass)) {
            if (part != NameClass::start && scan.bodyAfterEnd == 0) {
                scan.bodyAfterEnd = at;
                scan.endBeforeBody = part;
            }
        } else if (character.nameClass == NameClass::subscript) {
            scan.subscriptAfterPrime = scan.subscriptAfterPrime || part == NameClass::prime;
            part = part == NameClass::prime ? part : NameClass::subscript;
        } else {
            part = NameClass::prime;
        }
        marksInARow = character.isMark ? marksInARow + 1 : 0;
        scan.mostMarks = std::max(scan.mostMarks, marksInARow);
        scan.asciiOnly = scan.asciiOnly && character.length == 1;
        at += character.length;
    }
    scan.end = at;
    return scan;
}

// The fix for a subscript after a prime: the name's characters sorted into body, subscripts, primes (`x′₀` is
// written `x₀′`). Only on that mistake's path, so no name pays for it.
std::string reorderedName(std::string_view name) {
    std::string parts[3];
    for (std::uint32_t at = 0; at < name.size();) {
        const NameCharacter character = nameCharacterAt(name, at);
        const std::size_t part = isBody(character.nameClass) ? 0 : character.nameClass == NameClass::subscript ? 1 : 2;
        parts[part] += name.substr(at, character.length);
        at += character.length;
    }
    return parts[0] + parts[1] + parts[2];
}

} // namespace

NameClass nameClassInLexer(char32_t codePoint) {
    // ₌ ₍ ₎: the subscript signs kept out of names; ₊ and ₋ stay in.
    if (codePoint >= U'\U0000208C' && codePoint <= U'\U0000208E') {
        return NameClass::other;
    }
    return unicode::nameClass(codePoint);
}

void Lexer::lexName() {
    const std::uint32_t start = offset;
    const NameScan scan = scanName(text, start);
    offset = scan.end;
    const std::uint32_t length = scan.end - start;
    const std::string_view written = text.substr(start, length);
    if (written == "_") {
        add(TokenKind::underscore, 0, start, length);
    } else if (written.front() == '_') {
        addError(diagnostics::Kind::badNameStart, start, length, "a name starts with a letter, not `_`",
                 {{.text = "for a hidden name, use `private`"}});
    } else if (scan.bodyAfterEnd != 0) {
        const std::string_view first = text.substr(start, scan.bodyAfterEnd - start);
        const std::string_view rest = text.substr(scan.bodyAfterEnd, scan.end - scan.bodyAfterEnd);
        const std::string_view what = scan.endBeforeBody == NameClass::subscript ? "subscript" : "prime";
        const std::string product = std::format("{} * {}", first, rest);
        addError(diagnostics::Kind::badNameEnd, start, length,
                 std::format("a {} ends a name, so `{}` isn't one", what, written),
                 {{.text = std::format("for a product, write `{}`", product),
                   .fix = diagnostics::Fix{.edits = {{.span = span(start, length), .text = product}}}}});
    } else if (scan.subscriptAfterPrime) {
        const std::string reordered = reorderedName(written);
        addError(diagnostics::Kind::badNameEnd, start, length, "a prime comes after a subscript",
                 {{.text = std::format("write `{}`", reordered),
                   .fix = diagnostics::Fix{.edits = {{.span = span(start, length), .text = reordered}}}}});
    } else if (scan.mostMarks > mostMarksInARow) {
        addError(diagnostics::Kind::tooManyMarks, start, length,
                 std::format("{} marks in a row; a name allows at most {}", scan.mostMarks, mostMarksInARow));
    } else if (offset < text.size() && text[offset] == '\'') {
        lexApostrophes(start, offset);
    } else {
        const base::NameId name = internName(written, scan.asciiOnly);
        const TokenKind kind = scan.asciiOnly ? keywords.kindOf(name) : TokenKind::name;
        add(kind, kind == TokenKind::name ? name.value : 0, start, length);
    }
}

// A subscript or prime where a name would start: `ₙ := 3` is almost always a typo (the user's rule).
void Lexer::lexBadNameStart(NameClass startClass) {
    const std::uint32_t start = offset;
    offset = skipNameCharacters(offset);
    const std::string_view message = startClass == NameClass::subscript
                                         ? "a name starts with a letter; a subscript only ends one, as in `x\U00002080`"
                                         : "a name starts with a letter; a prime only ends one, as in `x\U00002032`";
    addError(diagnostics::Kind::badNameStart, start, offset - start, std::string(message));
}

// `x'` typed for `x′`: one error, and the name read as `x′` from then on, so the fix is sure (Clang's rule). Past
// four apostrophes no prime stands for them, and the name is an error.
void Lexer::lexApostrophes(std::uint32_t nameStart, std::uint32_t nameEnd) {
    offset = nameEnd;
    while (offset < text.size() && text[offset] == '\'') {
        ++offset;
    }
    const std::uint32_t count = offset - nameEnd;
    const std::string_view message = "a prime is `\U00002032`, not `'`";
    if (count > std::size(primesByCount)) {
        addError(diagnostics::Kind::apostropheForPrime, nameStart, offset - nameStart, std::string(message));
        return;
    }
    const std::string primed =
        std::string(text.substr(nameStart, nameEnd - nameStart)) + std::string(primesByCount[count - 1]);
    report(diagnostics::Kind::apostropheForPrime, nameStart, offset - nameStart, std::string(message),
           {{.text = std::format("write `{}`", primed),
             .fix = diagnostics::Fix{.sureness = diagnostics::Sureness::sure,
                                     .edits = {{.span = span(nameStart, offset - nameStart), .text = primed}}}}});
    add(TokenKind::name, internName(primed, false).value, nameStart, offset - nameStart);
}

std::uint32_t Lexer::skipNameCharacters(std::uint32_t at) const {
    while (at < text.size()) {
        const NameCharacter character = nameCharacterAt(text, at);
        if (character.nameClass == NameClass::other || character.nameClass == NameClass::superscript) {
            break;
        }
        at += character.length;
    }
    return at;
}

// A name outside ASCII is stored with its look-alikes replaced and in NFC, so names that look the same are the same
// (the user's rules); ASCII names, nearly all of them, skip both.
base::NameId Lexer::internName(std::string_view written, bool asciiOnly) {
    if (asciiOnly) {
        return names.intern(written);
    }
    decoded.clear();
    for (std::uint32_t at = 0; at < written.size();) {
        const unicode::DecodedCharacter character = unicode::decodeUtf8(written, at);
        decoded += unicode::withoutLookAlike(character.codePoint);
        at += character.length;
    }
    const std::u32string* inNfc = &decoded;
    if (unicode::quickCheckNfc(decoded) != unicode::QuickCheck::yes) {
        unicode::toNfc(decoded, normalized);
        inNfc = &normalized;
    }
    encoded.clear();
    for (const char32_t codePoint : *inNfc) {
        unicode::appendUtf8(codePoint, encoded);
    }
    return names.intern(encoded);
}

} // namespace lex
