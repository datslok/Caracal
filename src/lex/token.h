#pragma once

#include "base/index.h"

#include <cstdint>

namespace lex {

enum class TokenKind : std::uint8_t {
    name,
    integer,
    leftParen,
    rightParen,
    endOfLine,
    endOfFile,
    // Text the lexer couldn't make sense of; a message has been reported for it.
    error,
};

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
