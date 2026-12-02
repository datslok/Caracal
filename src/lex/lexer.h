#pragma once

// The lexer's insides, shared by its source files (one idea each: tokenize.cpp the loop, names.cpp names);
// everything else uses lex/tokenized_file.h.

#include "lex/keywords.h"
#include "lex/tokenized_file.h"
#include "unicode/name_class.h"
#include "unicode/utf8.h"

#include <cstdint>
#include <string>
#include <string_view>

namespace lex {

class Lexer {
public:
    Lexer(const source::SourceFiles& files, source::FileId file, base::Interner& names,
          diagnostics::Collector& collector);

    TokenizedFile run();

private:
    // tokenize.cpp
    void lexOne();
    void lexOther();
    void endLine();
    void skipComment();
    void lexInteger();
    void lexInvalidUtf8();
    void lexUnexpected(std::uint32_t length);
    TokenKind lastKind() const;
    void add(TokenKind kind, std::uint32_t payload, std::uint32_t start, std::uint32_t length);
    void addError(diagnostics::Kind kind, std::uint32_t start, std::uint32_t length, std::string message);
    unicode::DecodedCharacter characterAt(std::uint32_t at) const;

    // names.cpp
    void lexName();
    void lexBadNameStart(unicode::NameClass startClass);
    void lexApostrophes(std::uint32_t nameStart, std::uint32_t nameEnd);
    std::uint32_t skipNameCharacters(std::uint32_t at) const;
    base::NameId internName(std::string_view text, bool asciiOnly);

    const source::SourceFiles& files;
    std::string_view text;
    base::Interner& names;
    diagnostics::Collector& collector;
    Keywords keywords;
    TokenizedFile result;
    std::uint32_t offset = 0;
    bool spaceBefore = false;
    // Reused for each name outside ASCII, so a file allocates only for its longest one.
    std::u32string decoded;
    std::u32string normalized;
    std::string encoded;
};

// What a character may be in a name: the Unicode table, less the subscript signs ₌ ₍ ₎, which the user kept out
// of names (docs/design/names.md).
unicode::NameClass nameClassInLexer(char32_t codePoint);

} // namespace lex
