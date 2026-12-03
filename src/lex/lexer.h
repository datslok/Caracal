#pragma once

// The lexer's insides, shared by its source files, one idea each: tokenize.cpp the loop, names.cpp names,
// numbers.cpp numbers, symbols.cpp operators and superscripts, indentation.cpp blocks and line joining. Everything else
// uses lex/tokenized_file.h.

#include "lex/keywords.h"
#include "lex/tokenized_file.h"
#include "unicode/name_class.h"
#include "unicode/utf8.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace lex {

// Each kind's text in its own list, empty when the kind isn't there: symbols.cpp, keywords.cpp.
std::string_view operatorSpelling(TokenKind kind);
std::string_view keywordSpelling(TokenKind kind);

class Lexer {
public:
    Lexer(const source::SourceFiles& files, source::FileId file, base::Interner& names, const Options& options,
          diagnostics::Collector& collector);

    TokenizedFile run();

private:
    // tokenize.cpp
    void lexOne();
    void lexOther();
    void lexTab();
    void lexCarriageReturn();
    void lexLineEnd();
    void lexBracket(TokenKind kind, bool opens);
    void endLine();
    void skipComment();
    void lexInvalidUtf8();
    void lexUnexpected(std::uint32_t length);
    TokenKind lastKind() const;
    void add(TokenKind kind, std::uint32_t payload, std::uint32_t start, std::uint32_t length);
    void addError(diagnostics::Kind kind, std::uint32_t start, std::uint32_t length, std::string message,
                  std::vector<diagnostics::Help> help = {});
    // A stretch of this file as a span, for messages and their fixes.
    base::Span span(std::uint32_t start, std::uint32_t length) const;
    void report(diagnostics::Kind kind, std::uint32_t start, std::uint32_t length, std::string message,
                std::vector<diagnostics::Help> help = {});
    unicode::DecodedCharacter characterAt(std::uint32_t at) const;

    // indentation.cpp
    void lexIndentation();
    void startOrEndBlocks(std::uint32_t width, std::uint32_t lineStart);
    void endOpenBlocks();
    void lexBackslash();
    std::uint32_t skipIndentation(std::uint32_t& width);
    bool isBlankFrom(std::uint32_t at) const;
    void lexContinuedLine();
    void closeBracketsFrom(std::uint32_t width);

    // numbers.cpp
    void lexNumber();
    void lexWholeValue(std::string_view digits, unsigned radix, std::uint32_t start, std::uint32_t length);
    bool continuesName(std::uint32_t at) const;

    // symbols.cpp
    void lexSymbol(char32_t codePoint, std::uint32_t length);
    void lexOperator(char first, std::uint32_t firstLength);
    void lexSuperscripts();
    std::uint32_t numberEnd(std::uint32_t at) const;

    // names.cpp
    void lexName();
    void lexBadNameStart(unicode::NameClass startClass);
    void lexApostrophes(std::uint32_t nameStart, std::uint32_t nameEnd);
    std::uint32_t skipNameCharacters(std::uint32_t at) const;
    base::NameId internName(std::string_view text, bool asciiOnly);

    const source::SourceFiles& files;
    std::string_view text;
    base::Interner& names;
    const Options& options;
    diagnostics::Collector& collector;
    Keywords keywords;
    TokenizedFile result;
    std::uint32_t offset = 0;
    bool spaceBefore = false;
    // Widths of the open blocks, innermost last; the file itself is the block at 0.
    std::vector<std::uint32_t> blockWidths{0};
    // Open ( [ {, innermost last: inside them lines join, if indented more than the bracket's own line.
    struct OpenBracket {
        std::uint32_t offset;
        std::uint32_t lineWidth;
    };
    std::vector<OpenBracket> openBrackets;
    // How far the current line is indented.
    std::uint32_t lineWidth = 0;
    bool atLineStart = true;
    // A tab gives one message a line, not one each.
    bool tabReportedOnLine = false;
    // Reused for each name outside ASCII, so a file allocates only for its longest one.
    std::u32string decoded;
    std::u32string normalized;
    std::string encoded;
};

// What a character may be in a name: the Unicode table, less the subscript signs ₌ ₍ ₎, which the user kept out
// of names (docs/design/names.md).
unicode::NameClass nameClassInLexer(char32_t codePoint);

} // namespace lex
