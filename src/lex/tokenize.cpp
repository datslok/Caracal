#include "lex/lexer.h"

#include <cassert>
#include <format>
#include <stdexcept>

namespace lex {

namespace {

bool isDigit(char character) {
    return character >= '0' && character <= '9';
}

bool isAsciiLetter(char character) {
    return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z');
}

} // namespace

Lexer::Lexer(const source::SourceFiles& files, source::FileId file, base::Interner& names, const Options& options,
             diagnostics::Collector& collector)
    : files(files), text(files.text(file)), names(names), options(options), collector(collector), keywords(names) {
    result.file = file;
}

TokenizedFile Lexer::run() {
    while (offset < text.size()) {
        lexOne();
    }
    closeBracketsFrom(0);
    endLine();
    endOpenBlocks();
    add(TokenKind::endOfFile, 0, offset, 0);
    return std::move(result);
}

void Lexer::lexOne() {
    if (atLineStart) {
        atLineStart = false;
        tabReportedOnLine = false;
        if (openBrackets.empty()) {
            lexIndentation();
        } else {
            lexContinuedLine();
        }
        return;
    }
    const char character = text[offset];
    if (character == ' ') {
        spaceBefore = true;
        ++offset;
    } else if (character == '\t') {
        lexTab();
    } else if (character == '\r') {
        lexCarriageReturn();
    } else if (character == '\n') {
        lexLineEnd();
    } else if (character == '\\') {
        lexBackslash();
    } else if (character == '#') {
        skipComment();
    } else if (isDigit(character) || (character == '.' && offset + 1 < text.size() && isDigit(text[offset + 1]))) {
        lexNumber();
    } else if (isAsciiLetter(character) || character == '_') {
        lexName();
    } else if (character == '(') {
        lexBracket(TokenKind::leftParen, true);
    } else if (character == ')') {
        lexBracket(TokenKind::rightParen, false);
    } else if (character == '[') {
        lexBracket(TokenKind::leftSquare, true);
    } else if (character == ']') {
        lexBracket(TokenKind::rightSquare, false);
    } else if (character == '{') {
        lexBracket(TokenKind::leftCurly, true);
    } else if (character == '}') {
        lexBracket(TokenKind::rightCurly, false);
    } else {
        lexOther();
    }
}

// Past ASCII's fast cases: an operator, a character outside ASCII, or bytes that aren't UTF-8.
void Lexer::lexOther() {
    const unicode::DecodedCharacter character = characterAt(offset);
    if (!character.valid) {
        lexInvalidUtf8();
        return;
    }
    const unicode::NameClass nameClass = nameClassInLexer(character.codePoint);
    if (nameClass == unicode::NameClass::start) {
        lexName();
    } else if (nameClass == unicode::NameClass::subscript || nameClass == unicode::NameClass::prime) {
        lexBadNameStart(nameClass);
    } else if (nameClass == unicode::NameClass::superscript) {
        lexSuperscripts();
    } else {
        lexSymbol(character.codePoint, character.length);
    }
}

// Tabs are errors (docs/design/syntax.md), one message a line; the tab then counts as space.
void Lexer::lexTab() {
    if (!tabReportedOnLine) {
        report(diagnostics::Kind::tab, offset, 1, "tabs aren't allowed", {{.text = "use spaces"}});
        tabReportedOnLine = true;
    }
    spaceBefore = true;
    ++offset;
}

// CR LF ends a line as LF does; a lone CR is an error (the user's rule), almost always a broken file.
void Lexer::lexCarriageReturn() {
    if (text.substr(offset, 2) == "\r\n") {
        ++offset;
        return;
    }
    addError(diagnostics::Kind::loneCarriageReturn, offset, 1,
             "a lone CR isn't a line end; save the file with LF or CR LF line ends");
    ++offset;
}

// Inside brackets a line goes on to the next (the user's rule); elsewhere it ends.
void Lexer::lexLineEnd() {
    if (!openBrackets.empty()) {
        spaceBefore = true;
    } else {
        endLine();
    }
    atLineStart = true;
    ++offset;
}

// A closing bracket too many is left for the parser to report; it closes nothing, so the lines after it still end.
void Lexer::lexBracket(TokenKind kind, bool opens) {
    if (opens) {
        openBrackets.push_back({.offset = offset, .lineWidth = lineWidth});
    } else if (!openBrackets.empty()) {
        openBrackets.pop_back();
    }
    add(kind, 0, offset, 1);
    ++offset;
}

// Blank lines and comment lines give no end of line, so the parser never sees an empty statement.
void Lexer::endLine() {
    if (!result.tokens.empty() && lastKind() != TokenKind::endOfLine) {
        add(TokenKind::endOfLine, 0, offset, 0);
    }
    spaceBefore = false;
}

void Lexer::skipComment() {
    while (offset < text.size() && text[offset] != '\n') {
        ++offset;
    }
}

// A run of bad bytes is one message: a file saved in another encoding would otherwise give one per byte.
void Lexer::lexInvalidUtf8() {
    const std::uint32_t start = offset;
    while (offset < text.size() && !characterAt(offset).valid) {
        ++offset;
    }
    addError(diagnostics::Kind::invalidUtf8, start, offset - start, "this text isn't UTF-8; save the file as UTF-8");
}

// A `;` gets a help line: Python joins instructions with it, Caracal doesn't (docs/design/syntax.md).
void Lexer::lexUnexpected(std::uint32_t length) {
    const std::string_view written = text.substr(offset, length);
    std::vector<diagnostics::Help> help;
    if (written == ";") {
        help.push_back({.text = "one instruction goes on a line; start the next on a line of its own"});
    }
    addError(diagnostics::Kind::unexpectedCharacter, offset, length, std::format("unexpected character `{}`", written),
             std::move(help));
    offset += length;
}

TokenKind Lexer::lastKind() const {
    return kindFromEnd(1);
}

// The last token's kind for 1, the one before it for 2.
TokenKind Lexer::kindFromEnd(std::size_t count) const {
    return result.tokens[TokenIndex{.value = static_cast<std::uint32_t>(result.tokens.size() - count)}].kind();
}

void Lexer::add(TokenKind kind, std::uint32_t payload, std::uint32_t start, std::uint32_t length) {
    assert(kind != TokenKind::error);
    push(kind, payload, start, length);
}

// An error token, with the receipt of the message it stands for.
void Lexer::addErrorToken(diagnostics::Reported receipt, std::uint32_t start, std::uint32_t length) {
    result.errorReceipts.emplace(TokenIndex{.value = static_cast<std::uint32_t>(result.tokens.size())}, receipt);
    push(TokenKind::error, 0, start, length);
}

void Lexer::push(TokenKind kind, std::uint32_t payload, std::uint32_t start, std::uint32_t length) {
    if (payload >= Token::payloadLimit) {
        throw std::length_error("more names or numbers than a token's payload holds");
    }
    if (kind == TokenKind::thenKeyword || kind == TokenKind::elseKeyword) {
        countChoice(kind);
    }
    result.tokens.push(Token(kind, spaceBefore, payload, start));
    result.lengths.push(length);
    spaceBefore = false;
}

// The message, and an error token over its text so the layers after the lexer stay quiet about it.
void Lexer::addError(diagnostics::Kind kind, std::uint32_t start, std::uint32_t length, std::string message,
                     std::vector<diagnostics::Help> help) {
    addErrorToken(report(kind, start, length, std::move(message), std::move(help)).value(), start, length);
}

// A message with no token: for mistakes the lexer fully recovers from, as a tab, which counts as space.
std::optional<diagnostics::Reported> Lexer::report(diagnostics::Kind kind, std::uint32_t start, std::uint32_t length,
                                                   std::string message, std::vector<diagnostics::Help> help) {
    return collector.report(
        {.kind = kind, .span = span(start, length), .message = std::move(message), .help = std::move(help)});
}

base::Span Lexer::span(std::uint32_t start, std::uint32_t length) const {
    return {.start = files.position(result.file, start), .length = length};
}

unicode::DecodedCharacter Lexer::characterAt(std::uint32_t at) const {
    return unicode::decodeUtf8(text, at);
}

TokenizedFile tokenize(const source::SourceFiles& files, source::FileId file, base::Interner& names,
                       const Options& options, diagnostics::Collector& collector) {
    return Lexer(files, file, names, options, collector).run();
}

} // namespace lex
