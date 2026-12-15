#include "lex/lexer.h"

#include <algorithm>
#include <array>
#include <format>

// A line going on to the next without brackets (the user's rules, docs/design/lines.md): the next line is indented
// more, and an operator ends the first or starts the next. Joined here, so the parser sees one line.

namespace lex {

namespace {

// The words that may start a line going on from the one above.
constexpr std::array joiningWords{TokenKind::andKeyword, TokenKind::orKeyword,   TokenKind::inKeyword,
                                  TokenKind::byKeyword,  TokenKind::thenKeyword, TokenKind::elseKeyword};

// Whether a value may end here, so an operator after it stands between two values. A mistake counts as one, so it
// gives no second message.
bool endsValue(TokenKind kind) {
    switch (kind) {
    case TokenKind::name:
    case TokenKind::integer:
    case TokenKind::decimal:
    case TokenKind::rightParen:
    case TokenKind::rightSquare:
    case TokenKind::rightCurly:
    case TokenKind::trueKeyword:
    case TokenKind::falseKeyword:
    case TokenKind::thisTypeKeyword:
    case TokenKind::error:
        return true;
    default:
        return false;
    }
}

} // namespace

bool isBinaryOperator(TokenKind kind) {
    switch (kind) {
    case TokenKind::arrow:
    case TokenKind::dotDot:
    case TokenKind::dotDotLess:
    case TokenKind::lessDotDot:
    case TokenKind::lessDotDotLess:
    case TokenKind::plus:
    case TokenKind::minus:
    case TokenKind::star:
    case TokenKind::slash:
    case TokenKind::slashSlash:
    case TokenKind::caret:
    case TokenKind::percent:
    case TokenKind::equalEqual:
    case TokenKind::notEqual:
    case TokenKind::less:
    case TokenKind::greater:
    case TokenKind::lessEqual:
    case TokenKind::greaterEqual:
    case TokenKind::inKeyword:
    case TokenKind::andKeyword:
    case TokenKind::orKeyword:
    case TokenKind::byKeyword:
        return true;
    default:
        return false;
    }
}

// Whether the line starting here, indented by width, goes on from the one above.
bool Lexer::continuesLineAbove(std::uint32_t width) const {
    if (width <= blockWidths.back() || result.tokens.size() < 2 || lastKind() != TokenKind::endOfLine) {
        return false;
    }
    const TokenKind above = kindFromEnd(2);
    if (isBinaryOperator(above) || above == TokenKind::notKeyword) {
        return true;
    }
    if (!endsValue(above)) {
        return false;
    }
    const std::optional<TokenKind> first = joiningTokenAhead();
    // An `else` with no `if c then a` before it is a misplaced line of its own.
    return first && (*first != TokenKind::elseKeyword || statement.openChoices > 0);
}

// The operator, `then` or `else` the line starts with, if any, read without adding a token.
std::optional<TokenKind> Lexer::joiningTokenAhead() const {
    const std::string_view word = text.substr(offset, skipNameCharacters(offset) - offset);
    if (word.empty()) {
        const std::optional<TokenKind> symbol = symbolAhead();
        return symbol && isBinaryOperator(*symbol) ? symbol : std::nullopt;
    }
    const auto found = std::ranges::find(joiningWords, word, keywordSpelling);
    return found != joiningWords.end() ? std::optional(*found) : std::nullopt;
}

// Takes back the end of the line above.
void Lexer::joinLineAbove(std::uint32_t width, std::uint32_t lineStart) {
    result.tokens.truncate(result.tokens.size() - 1);
    result.lengths.truncate(result.lengths.size() - 1);
    spaceBefore = true;
    if (!statement.leastIndented || width < statement.leastIndented->width) {
        statement.leastIndented = JoinedLine{.offset = lineStart, .width = width};
    }
}

// A long `if` line's rest is indented more than its block, so the two can't be mistaken (the user's rule). A header
// ends with `then`, `do`, a function's `:=`, or Python's `:`, which the parser reports.
void Lexer::checkHeaderIndent(std::uint32_t blockWidth) {
    const TokenKind last = result.tokens.size() >= 2 ? kindFromEnd(2) : TokenKind::endOfLine;
    const bool header = last == TokenKind::thenKeyword || last == TokenKind::doKeyword ||
                        last == TokenKind::colonEqual || last == TokenKind::colon;
    if (!header || !statement.leastIndented || statement.leastIndented->width > blockWidth) {
        return;
    }
    report(diagnostics::Kind::continuedLineIndent, statement.leastIndented->offset, statement.leastIndented->width,
           "indent this more than the block below", {{.text = std::format("use {} spaces", blockWidth + indentStep)}});
}

// Counts the `then` still waiting for their `else`; an `else` starting a line is a header.
void Lexer::countChoice(TokenKind kind) {
    if (result.tokens.empty()) {
        return;
    }
    const TokenKind before = lastKind();
    if (before == TokenKind::endOfLine || before == TokenKind::blockStart || before == TokenKind::blockEnd) {
        return;
    }
    if (kind == TokenKind::thenKeyword) {
        ++statement.openChoices;
    } else if (kind == TokenKind::elseKeyword && statement.openChoices > 0) {
        --statement.openChoices;
    }
}

} // namespace lex
