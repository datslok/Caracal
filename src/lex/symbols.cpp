#include "lex/lexer.h"

#include "unicode/look_alikes.h"
#include "unicode/superscripts.h"

#include <algorithm>
#include <array>
#include <format>

namespace lex {

namespace {

struct Operator {
    std::string_view text;
    TokenKind kind;
};

// Every operator, longest first, so `//=` wins over `//` and `/`.
constexpr std::array operators{
    Operator{.text = "<..<", .kind = TokenKind::lessDotDotLess},
    Operator{.text = "//=", .kind = TokenKind::slashSlashEqual},
    Operator{.text = "<..", .kind = TokenKind::lessDotDot},
    Operator{.text = "..<", .kind = TokenKind::dotDotLess},
    Operator{.text = ":=", .kind = TokenKind::colonEqual},
    Operator{.text = "==", .kind = TokenKind::equalEqual},
    Operator{.text = "=>", .kind = TokenKind::fatArrow},
    Operator{.text = "+=", .kind = TokenKind::plusEqual},
    Operator{.text = "-=", .kind = TokenKind::minusEqual},
    Operator{.text = "->", .kind = TokenKind::arrow},
    Operator{.text = "*=", .kind = TokenKind::starEqual},
    Operator{.text = "/=", .kind = TokenKind::slashEqual},
    Operator{.text = "//", .kind = TokenKind::slashSlash},
    Operator{.text = "^=", .kind = TokenKind::caretEqual},
    Operator{.text = "@=", .kind = TokenKind::atEqual},
    Operator{.text = "%=", .kind = TokenKind::percentEqual},
    Operator{.text = "!=", .kind = TokenKind::notEqual},
    Operator{.text = "<=", .kind = TokenKind::lessEqual},
    Operator{.text = ">=", .kind = TokenKind::greaterEqual},
    Operator{.text = "..", .kind = TokenKind::dotDot},
    Operator{.text = ":", .kind = TokenKind::colon},
    Operator{.text = "=", .kind = TokenKind::equal},
    Operator{.text = "+", .kind = TokenKind::plus},
    Operator{.text = "-", .kind = TokenKind::minus},
    Operator{.text = "*", .kind = TokenKind::star},
    Operator{.text = "/", .kind = TokenKind::slash},
    Operator{.text = "^", .kind = TokenKind::caret},
    Operator{.text = "@", .kind = TokenKind::at},
    Operator{.text = "%", .kind = TokenKind::percent},
    Operator{.text = "<", .kind = TokenKind::less},
    Operator{.text = ">", .kind = TokenKind::greater},
    Operator{.text = ".", .kind = TokenKind::dot},
    Operator{.text = ",", .kind = TokenKind::comma},
};

struct MathsSymbol {
    char32_t symbol;
    TokenKind kind;
    // For a symbol that stands for a name: √ is sqrt, ∞ is inf.
    std::string_view name;
};

// The maths symbols and their keyboard twins (docs/design/names.md); the one home of the list.
constexpr std::array mathsSymbols{
    MathsSymbol{.symbol = U'\U00002264', .kind = TokenKind::lessEqual, .name = ""},
    MathsSymbol{.symbol = U'\U00002265', .kind = TokenKind::greaterEqual, .name = ""},
    MathsSymbol{.symbol = U'\U00002260', .kind = TokenKind::notEqual, .name = ""},
    MathsSymbol{.symbol = U'\U00002208', .kind = TokenKind::inKeyword, .name = ""},
    MathsSymbol{.symbol = U'\U000021A6', .kind = TokenKind::fatArrow, .name = ""},
    MathsSymbol{.symbol = U'\U0000221A', .kind = TokenKind::name, .name = "sqrt"},
    MathsSymbol{.symbol = U'\U0000221E', .kind = TokenKind::name, .name = "inf"},
};

// ∂ and ∇, kept for the derivative and the gradient (the user's choice, docs/design/names.md).
constexpr std::array reservedSymbols{U'\U00002202', U'\U00002207'};

// The longest operator that first and the text after it start with, or none.
const Operator* longestOperator(char first, std::string_view after) {
    // Three after the first: the longest operator, `<..<`, has four.
    const std::string window = first + std::string(after.substr(0, 3));
    const auto found =
        std::ranges::find_if(operators, [&](const Operator& candidate) { return window.starts_with(candidate.text); });
    return found != operators.end() ? &*found : nullptr;
}

bool isAsciiDigit(char32_t c) {
    return c >= U'0' && c <= U'9';
}

// `-` then digits, or digits: a superscript power that is a number (`²`, `⁻¹`).
bool isNumberPower(std::u32string_view plain) {
    const std::u32string_view digits = !plain.empty() && plain.front() == U'-' ? plain.substr(1) : plain;
    return !digits.empty() && std::ranges::all_of(digits, isAsciiDigit);
}

bool isSign(char32_t c) {
    return c == U'-' || c == U'+' || c == U'=' || c == U'(' || c == U')';
}

// The keyboard form offered for a superscript power that isn't one: `^max`, `^(n-1)`, `^-n`.
std::string keyboardPower(std::u32string_view plain) {
    std::string text;
    for (const char32_t c : plain) {
        unicode::appendUtf8(c, text);
    }
    const bool bracketed = plain.front() == U'(' && plain.back() == U')';
    const bool needsBrackets = !bracketed && std::ranges::any_of(plain.substr(1), isSign);
    return needsBrackets ? "^(" + text + ")" : "^" + text;
}

} // namespace

// A character with no meaning in a name or a number: a maths symbol, a reserved one, or an operator, the minus
// sign `−` read as `-` (the user's look-alike rule).
void Lexer::lexSymbol(char32_t codePoint, std::uint32_t length) {
    for (const MathsSymbol& symbol : mathsSymbols) {
        if (symbol.symbol == codePoint) {
            const std::uint32_t payload = symbol.name.empty() ? 0 : names.intern(symbol.name).value;
            add(symbol.kind, payload, offset, length);
            offset += length;
            return;
        }
    }
    if (std::ranges::contains(reservedSymbols, codePoint)) {
        addError(diagnostics::Kind::reservedSymbol, offset, length,
                 std::format("`{}` is kept for a future maths operator", text.substr(offset, length)));
        offset += length;
        return;
    }
    const char32_t plain = unicode::withoutLookAlike(codePoint);
    if (plain >= 0x80) {
        lexUnexpected(length);
        return;
    }
    lexOperator(static_cast<char>(plain), length);
}

// The longest operator starting with first, which takes firstLength bytes of the text (3 for `−`).
void Lexer::lexOperator(char first, std::uint32_t firstLength) {
    const std::string_view after = text.substr(offset + firstLength);
    if (first == '*' && after.starts_with('*')) {
        // Read as `^` from then on, so the fix is sure (Clang's rule).
        report(diagnostics::Kind::wrongOperator, offset, firstLength + 1, "a power is written `^`, not `**`",
               {{.text = "write `^`",
                 .fix = diagnostics::Fix{.sureness = diagnostics::Sureness::sure,
                                         .edits = {{.span = span(offset, firstLength + 1), .text = "^"}}}}});
        add(TokenKind::caret, 0, offset, firstLength + 1);
        offset += firstLength + 1;
        return;
    }
    if (const Operator* found = longestOperator(first, after)) {
        const auto length = static_cast<std::uint32_t>(firstLength + found->text.size() - 1);
        add(found->kind, 0, offset, length);
        offset += length;
        return;
    }
    lexUnexpected(firstLength);
}

// The kind of the operator or maths symbol here, read without adding a token.
std::optional<TokenKind> Lexer::symbolAhead() const {
    const unicode::DecodedCharacter character = characterAt(offset);
    if (!character.valid) {
        return std::nullopt;
    }
    const auto symbol = std::ranges::find(mathsSymbols, character.codePoint, &MathsSymbol::symbol);
    if (symbol != mathsSymbols.end()) {
        return symbol->kind;
    }
    const char32_t plain = unicode::withoutLookAlike(character.codePoint);
    const Operator* found =
        plain < 0x80 ? longestOperator(static_cast<char>(plain), text.substr(offset + character.length)) : nullptr;
    return found != nullptr ? std::optional(found->kind) : std::nullopt;
}

// A run of superscripts is a power, `^` then its exponent (the user's rules): a number with maybe a minus (`²`,
// `⁻¹`) or one letter (`ⁿ`). The `^` takes no text, so a message about it points at the superscript.
void Lexer::lexSuperscripts() {
    const std::uint32_t start = offset;
    std::u32string plain;
    std::uint32_t firstLength = 0;
    bool meaningless = false;
    while (offset < text.size()) {
        const unicode::DecodedCharacter character = characterAt(offset);
        if (!character.valid || nameClassInLexer(character.codePoint) != unicode::NameClass::superscript) {
            break;
        }
        const char32_t base = unicode::superscriptBase(character.codePoint);
        meaningless = meaningless || base == 0;
        plain += base;
        firstLength = firstLength == 0 ? character.length : firstLength;
        offset += character.length;
    }
    const std::uint32_t length = offset - start;
    const std::string_view written = text.substr(start, length);
    if (meaningless) {
        addError(diagnostics::Kind::unexpectedCharacter, start, length,
                 std::format("unexpected character `{}`", written));
    } else if (isNumberPower(plain)) {
        add(TokenKind::caret, 0, start, 0);
        std::uint32_t digitsStart = start;
        std::string digits;
        if (plain.front() == U'-') {
            add(TokenKind::minus, 0, start, firstLength);
            digitsStart += firstLength;
        }
        for (const char32_t c : plain) {
            if (c != U'-') {
                digits += static_cast<char>(c);
            }
        }
        lexWholeValue(digits, 10, digitsStart, offset - digitsStart);
    } else if (plain.size() == 1 && !isSign(plain.front())) {
        add(TokenKind::caret, 0, start, 0);
        std::string letter;
        unicode::appendUtf8(plain.front(), letter);
        add(TokenKind::name, internName(letter, plain.front() < 0x80).value, start, length);
    } else {
        const std::string power = keyboardPower(plain);
        addError(diagnostics::Kind::badPower, start, length, "a superscript power is a number or one letter",
                 {{.text = std::format("write `{}`", power),
                   .fix = diagnostics::Fix{.edits = {{.span = span(start, length), .text = power}}}}});
    }
}

} // namespace lex

namespace lex {

std::string_view operatorSpelling(TokenKind kind) {
    for (const Operator& candidate : operators) {
        if (candidate.kind == kind) {
            return candidate.text;
        }
    }
    return {};
}

} // namespace lex
