#include "lex/lexer.h"

#include <algorithm>
#include <format>
#include <limits>
#include <optional>

namespace lex {

namespace {

bool isDigit(char character) {
    return character >= '0' && character <= '9';
}

bool isAsciiLetter(char character) {
    return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z');
}

// A letter, `_` or any character outside ASCII: what may follow a dot in a method call (`5.abs()`).
bool startsWord(char character) {
    return isAsciiLetter(character) || character == '_' || static_cast<unsigned char>(character) >= 0x80;
}

struct Base {
    unsigned radix;
    char prefix;
    std::string_view name;
    std::string_view example;
};

constexpr Base bases[] = {
    {.radix = 16, .prefix = 'x', .name = "hexadecimal", .example = "0x1F"},
    {.radix = 2, .prefix = 'b', .name = "binary", .example = "0b1010"},
    {.radix = 8, .prefix = 'o', .name = "octal", .example = "0o17"},
};

const Base* baseOf(std::string_view run) {
    if (run.size() < 2 || run[0] != '0') {
        return nullptr;
    }
    const char prefix = static_cast<char>(run[1] | 0x20);
    for (const Base& base : bases) {
        if (base.prefix == prefix) {
            return &base;
        }
    }
    return nullptr;
}

int digitValue(char character) {
    if (isDigit(character)) {
        return character - '0';
    }
    const char lower = static_cast<char>(character | 0x20);
    return lower >= 'a' && lower <= 'z' ? lower - 'a' + 10 : -1;
}

// Underscores only between two digits (the user's rule): never first, last or two in a row.
bool underscoresBetweenDigits(std::string_view digits) {
    return digits.empty() || (digits.front() != '_' && digits.back() != '_' && !digits.contains("__"));
}

std::string withoutUnderscores(std::string_view digits) {
    std::string kept;
    for (const char character : digits) {
        if (character != '_') {
            kept += character;
        }
    }
    return kept;
}

// The digits' value, or nothing past 2^64 - 1.
std::optional<std::uint64_t> valueOf(std::string_view digits, unsigned radix) {
    std::uint64_t value = 0;
    for (const char character : digits) {
        if (character == '_') {
            continue;
        }
        const auto digit = static_cast<std::uint64_t>(digitValue(character));
        if (value > (std::numeric_limits<std::uint64_t>::max() - digit) / radix) {
            return std::nullopt;
        }
        value = value * radix + digit;
    }
    return value;
}

// What a number's text turned out to be: a whole number with its value, a decimal, or a mistake with its message.
struct Number {
    TokenKind kind = TokenKind::error;
    std::string message;
    // A whole number's digits, underscores and all, and their radix.
    std::string_view digits;
    unsigned radix = 10;
};

Number bad(std::string message) {
    return {.kind = TokenKind::error, .message = std::move(message), .digits = {}, .radix = 10};
}

Number wholeNumber(std::string_view digits, unsigned radix) {
    return {.kind = TokenKind::integer, .message = {}, .digits = digits, .radix = radix};
}

Number readPrefixed(std::string_view run, const Base& base) {
    if (run[1] != base.prefix) {
        return bad(std::format("a number's prefix is lowercase: write `0{}{}`", base.prefix, run.substr(2)));
    }
    const std::string_view digits = run.substr(2);
    if (digits.empty()) {
        return bad(std::format("`{}` needs digits after it, as in `{}`", run, base.example));
    }
    if (digits.contains('.')) {
        return bad("only base 10 has decimals: write this one in base 10");
    }
    for (const char character : digits) {
        const int digit = digitValue(character);
        if (character != '_' && (digit < 0 || digit >= static_cast<int>(base.radix))) {
            if (!isDigit(character) && !isAsciiLetter(character)) {
                return bad(std::format("`{}` isn't a number", run));
            }
            return bad(std::format("`{}` isn't a {} digit", character, base.name));
        }
    }
    if (!underscoresBetweenDigits(digits)) {
        return bad("an underscore goes between two digits, as in `1_000`");
    }
    return wholeNumber(digits, base.radix);
}

std::string_view takeDigits(std::string_view run, std::size_t& at) {
    const std::size_t start = at;
    while (at < run.size() && (isDigit(run[at]) || run[at] == '_')) {
        ++at;
    }
    return run.substr(start, at - start);
}

// Base 10: whole digits, then maybe a dot and digits, then maybe an exponent; the rules of
// docs/design/numbers.md checked in the order a reader would spot them.
Number readDecimal(std::string_view run) {
    if (run.front() == '.') {
        return bad(std::format("a decimal needs a digit before its dot: write `0{}`", run));
    }
    std::size_t at = 0;
    const std::string_view whole = takeDigits(run, at);
    std::string_view fraction;
    bool hasDot = false;
    if (at < run.size() && run[at] == '.') {
        hasDot = true;
        ++at;
        fraction = takeDigits(run, at);
        if (fraction.empty()) {
            return bad(std::format("a decimal needs a digit after its dot: write `{}.0`", whole));
        }
    }
    std::string_view exponent;
    bool hasExponent = false;
    if (at < run.size() && (run[at] == 'e' || run[at] == 'E')) {
        std::size_t afterE = at + 1;
        if (afterE < run.size() && (run[afterE] == '+' || run[afterE] == '-')) {
            ++afterE;
        }
        exponent = takeDigits(run, afterE);
        if (!exponent.empty()) {
            hasExponent = true;
            at = afterE;
        } else if (hasDot) {
            return bad("an exponent needs digits, as in `1.5e3`");
        }
    }
    const std::string_view rest = run.substr(at);
    if (!rest.empty()) {
        if (startsWord(rest.front())) {
            return bad(std::format("a number can't run into a name: write `{} * {}`", run.substr(0, at), rest));
        }
        return bad(std::format("`{}` isn't a number", run));
    }
    if (!underscoresBetweenDigits(whole) || !underscoresBetweenDigits(fraction) ||
        !underscoresBetweenDigits(exponent)) {
        return bad("an underscore goes between two digits, as in `1_000`");
    }
    const std::string wholeDigits = withoutUnderscores(whole);
    if (wholeDigits.size() > 1 && wholeDigits.front() == '0') {
        const std::size_t firstNonZero = std::min(wholeDigits.find_first_not_of('0'), wholeDigits.size() - 1);
        return bad(std::format("a number can't start with 0, which C reads as octal: write `{}{}`",
                               wholeDigits.substr(firstNonZero), run.substr(whole.size())));
    }
    if (hasDot || hasExponent) {
        return {.kind = TokenKind::decimal, .message = {}, .digits = {}, .radix = 10};
    }
    return wholeNumber(whole, 10);
}

} // namespace

// Where a number's text ends: digits, letters and `_` (so `0xFG` and `2x` are one mistake, not two tokens), a dot
// unless a word or another dot follows (`5.abs()`, `1..5`), and a sign right after a base-10 exponent's `e`.
std::uint32_t Lexer::numberEnd(std::uint32_t at) const {
    const std::uint32_t start = at;
    const bool prefixed = baseOf(text.substr(start, 2)) != nullptr;
    while (at < text.size()) {
        const char character = text[at];
        const bool hasNext = at + 1 < text.size();
        if (isDigit(character) || isAsciiLetter(character) || character == '_') {
            ++at;
        } else if (static_cast<unsigned char>(character) >= 0x80 && continuesName(at)) {
            at += characterAt(at).length;
        } else if (character == '.' && !(hasNext && (text[at + 1] == '.' || startsWord(text[at + 1])))) {
            ++at;
        } else if ((character == '+' || character == '-') && !prefixed && at > start &&
                   (text[at - 1] == 'e' || text[at - 1] == 'E') && hasNext && isDigit(text[at + 1])) {
            ++at;
        } else {
            break;
        }
    }
    return at;
}

// A whole number's value, or the message past 2^64 - 1; also for a superscript power's digits (symbols.cpp).
void Lexer::lexWholeValue(std::string_view digits, unsigned radix, std::uint32_t start, std::uint32_t length) {
    const std::optional<std::uint64_t> value = valueOf(digits, radix);
    if (!value) {
        addError(diagnostics::Kind::numberDoesntFit, start, length,
                 std::format("`{}` is too large for an i64; the largest is 9223372036854775807",
                             text.substr(start, length)));
        return;
    }
    add(TokenKind::integer, result.integers.push(*value).value, start, length);
}

bool Lexer::continuesName(std::uint32_t at) const {
    const unicode::DecodedCharacter character = characterAt(at);
    const unicode::NameClass nameClass = nameClassInLexer(character.codePoint);
    return character.valid && (nameClass == unicode::NameClass::start || nameClass == unicode::NameClass::continuing);
}

void Lexer::lexNumber() {
    const std::uint32_t start = offset;
    offset = numberEnd(offset);
    const std::string_view run = text.substr(start, offset - start);
    const Base* base = baseOf(run);
    const Number number = base != nullptr ? readPrefixed(run, *base) : readDecimal(run);
    if (number.kind == TokenKind::error) {
        addError(diagnostics::Kind::badNumber, start, offset - start, number.message);
    } else if (number.kind == TokenKind::integer) {
        lexWholeValue(number.digits, number.radix, start, offset - start);
    } else {
        add(TokenKind::decimal, 0, start, offset - start);
    }
}

} // namespace lex
