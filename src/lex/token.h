#pragma once

#include "base/index.h"

#include <cstdint>
#include <string_view>

namespace lex {

enum class TokenKind : std::uint8_t {
    name,
    // A lone `_`, kept for "don't care" (docs/design/names.md).
    underscore,
    integer,
    // A number with a dot or an exponent, kept as its text until its type is known.
    decimal,
    leftParen,
    rightParen,
    leftSquare,
    rightSquare,
    leftCurly,
    rightCurly,
    // Operators and punctuation, each maths symbol lexed as its keyboard twin (lex/symbols.cpp).
    colon,
    colonEqual,
    equal,
    plusEqual,
    minusEqual,
    starEqual,
    slashEqual,
    slashSlashEqual,
    caretEqual,
    atEqual,
    arrow,
    fatArrow,
    dotDot,
    dotDotLess,
    lessDotDot,
    lessDotDotLess,
    dot,
    comma,
    plus,
    minus,
    star,
    slash,
    slashSlash,
    caret,
    at,
    equalEqual,
    notEqual,
    less,
    greater,
    lessEqual,
    greaterEqual,
    percent,
    percentEqual,
    endOfLine,
    // Indenting further starts a block, indenting less ends one, as Python's INDENT and DEDENT.
    blockStart,
    blockEnd,
    endOfFile,
    // Text the lexer couldn't make sense of; a message has been reported for it.
    error,
    // The keywords, in lex/keywords.cpp's order.
    ifKeyword,
    thenKeyword,
    elifKeyword,
    elseKeyword,
    forKeyword,
    inKeyword,
    whileKeyword,
    doKeyword,
    breakKeyword,
    continueKeyword,
    returnKeyword,
    andKeyword,
    orKeyword,
    notKeyword,
    // The two values of a bool (docs/design/names.md).
    trueKeyword,
    falseKeyword,
    constKeyword,
    mutKeyword,
    structKeyword,
    interfaceKeyword,
    privateKeyword,
    useKeyword,
    importKeyword,
    fromKeyword,
    attemptKeyword,
    tryKeyword,
    exceptKeyword,
    raisesKeyword,
    testKeyword,
    sharedKeyword,
    weakKeyword,
    whereKeyword,
    lastKeyword,
    byKeyword,
    keepKeyword,
    lookKeyword,
    sliceKeyword,
    implementsKeyword,
    thisTypeKeyword,
    checkKeyword,
    nothingKeyword,
    eachKeyword,
};

constexpr bool isKeyword(TokenKind kind) {
    return kind >= TokenKind::ifKeyword;
}

// How a symbol or keyword is written (`+`, `and`), for messages; empty for names, numbers and the rest.
std::string_view spelling(TokenKind kind);

// An operator between two values, the parser's `binaryGroup`: a line may go on after or before it (long_lines.cpp).
bool isBinaryOperator(TokenKind kind);

using TokenIndex = base::Index<struct TokenTag>;
using IntegerId = base::Index<struct IntegerTag>;

/*
 * One token in 8 bytes, as Carbon stores them (docs/research/LEXER.md): its kind, whether space came before it, a
 * payload whose meaning depends on the kind (a name's NameId, an integer's IntegerId) and its byte offset in the file.
 * Small records in one vector keep lexing and parsing fast.
 */
class Token {
public:
    static constexpr std::uint32_t payloadLimit = 1u << 23;

    Token(TokenKind kind, bool spaceBefore, std::uint32_t payload, std::uint32_t offset)
        : kindBits(static_cast<std::uint32_t>(kind)), spaceBits(spaceBefore ? 1 : 0), payloadBits(payload),
          offsetInFile(offset) {}

    TokenKind kind() const {
        return static_cast<TokenKind>(kindBits);
    }

    bool spaceBefore() const {
        return spaceBits != 0;
    }

    std::uint32_t payload() const {
        return payloadBits;
    }

    std::uint32_t offset() const {
        return offsetInFile;
    }

private:
    std::uint32_t kindBits : 8;
    std::uint32_t spaceBits : 1;
    std::uint32_t payloadBits : 23;
    std::uint32_t offsetInFile;
};

static_assert(sizeof(Token) == 8);

} // namespace lex
