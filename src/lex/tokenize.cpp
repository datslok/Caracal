#include "lex/tokenized_file.h"

#include <format>
#include <limits>
#include <string_view>

namespace lex {

namespace {

bool isDigit(char character) {
    return character >= '0' && character <= '9';
}

bool isNameStart(char character) {
    return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') || character == '_';
}

bool isNamePart(char character) {
    return isNameStart(character) || isDigit(character);
}

// The bytes of the UTF-8 character starting here: one for a stray byte, so lexing always moves on.
std::uint32_t characterLength(std::string_view text, std::uint32_t offset) {
    const auto first = static_cast<unsigned char>(text[offset]);
    std::uint32_t length = first >= 0xF0 ? 4 : first >= 0xE0 ? 3 : first >= 0xC0 ? 2 : 1;
    while (offset + length > text.size()) {
        --length;
    }
    return length;
}

class Lexer {
public:
    Lexer(const source::SourceFiles& files, source::FileId file, base::Interner& names,
          diagnostics::Collector& collector)
        : files(files), text(files.text(file)), names(names), collector(collector) {
        result.file = file;
    }

    TokenizedFile run() {
        while (offset < text.size()) {
            lexOne();
        }
        endLine();
        add(TokenKind::endOfFile, 0, offset, 0);
        return std::move(result);
    }

private:
    void lexOne() {
        const char character = text[offset];
        if (character == ' ' || character == '\r') {
            spaceBefore = true;
            ++offset;
        } else if (character == '\n') {
            endLine();
            ++offset;
        } else if (character == '#') {
            while (offset < text.size() && text[offset] != '\n') {
                ++offset;
            }
        } else if (isDigit(character)) {
            lexInteger();
        } else if (isNameStart(character)) {
            lexName();
        } else if (character == '(' || character == ')') {
            add(character == '(' ? TokenKind::leftParen : TokenKind::rightParen, 0, offset, 1);
            ++offset;
        } else {
            lexUnexpected();
        }
    }

    // Blank lines and comment lines give no end of line, so the parser never sees an empty statement.
    void endLine() {
        if (!result.tokens.empty() && lastKind() != TokenKind::endOfLine) {
            add(TokenKind::endOfLine, 0, offset, 0);
        }
        spaceBefore = false;
    }

    void lexName() {
        const std::uint32_t start = offset;
        while (offset < text.size() && isNamePart(text[offset])) {
            ++offset;
        }
        const base::NameId name = names.intern(text.substr(start, offset - start));
        add(TokenKind::name, name.value, start, offset - start);
    }

    void lexInteger() {
        const std::uint32_t start = offset;
        std::uint64_t value = 0;
        bool tooLarge = false;
        while (offset < text.size() && isDigit(text[offset])) {
            const std::uint64_t digit = static_cast<std::uint64_t>(text[offset] - '0');
            if (value > (std::numeric_limits<std::uint64_t>::max() - digit) / 10) {
                tooLarge = true;
            }
            value = value * 10 + digit;
            ++offset;
        }
        const std::uint32_t length = offset - start;
        if (tooLarge) {
            report(diagnostics::Kind::numberTooLarge, start, length,
                   std::format("`{}` is too large for an i64; the largest is 9223372036854775807",
                               text.substr(start, length)));
            add(TokenKind::error, 0, start, length);
            return;
        }
        add(TokenKind::integer, result.integers.push(value).value, start, length);
    }

    void lexUnexpected() {
        const std::uint32_t length = characterLength(text, offset);
        report(diagnostics::Kind::unexpectedCharacter, offset, length,
               std::format("unexpected character `{}`", text.substr(offset, length)));
        add(TokenKind::error, 0, offset, length);
        offset += length;
    }

    TokenKind lastKind() const {
        return result.tokens[TokenIndex{.value = static_cast<std::uint32_t>(result.tokens.size() - 1)}].kind();
    }

    void add(TokenKind kind, std::uint32_t payload, std::uint32_t start, std::uint32_t length) {
        if (payload >= Token::payloadLimit) {
            throw std::length_error("more names or numbers than a token's payload holds");
        }
        result.tokens.push(Token(kind, spaceBefore, payload, start));
        result.lengths.push(length);
        spaceBefore = false;
    }

    void report(diagnostics::Kind kind, std::uint32_t start, std::uint32_t length, std::string message) {
        collector.report({.kind = kind,
                          .span = base::Span{.start = files.position(result.file, start), .length = length},
                          .message = std::move(message)});
    }

    const source::SourceFiles& files;
    std::string_view text;
    base::Interner& names;
    diagnostics::Collector& collector;
    TokenizedFile result;
    std::uint32_t offset = 0;
    bool spaceBefore = false;
};

} // namespace

TokenizedFile tokenize(const source::SourceFiles& files, source::FileId file, base::Interner& names,
                       diagnostics::Collector& collector) {
    return Lexer(files, file, names, collector).run();
}

} // namespace lex
