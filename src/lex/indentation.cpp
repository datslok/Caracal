#include "lex/lexer.h"

#include <algorithm>
#include <format>

namespace lex {

namespace {

// What a tab counts as, so the lines below a tabbed one don't cascade into indentation errors.
constexpr std::uint32_t tabWidth = 4;

// "0 or 4", "0, 4 or 8": the widths a line could have lined up with.
std::string widthChoices(std::vector<std::uint32_t> widths) {
    std::ranges::sort(widths);
    std::string choices;
    for (std::size_t index = 0; index < widths.size(); ++index) {
        if (index > 0) {
            choices += index + 1 == widths.size() ? " or " : ", ";
        }
        choices += std::to_string(widths[index]);
    }
    return choices;
}

} // namespace

// A line's leading spaces, measured; blank lines and comment lines say nothing about blocks.
void Lexer::lexIndentation() {
    const std::uint32_t lineStart = offset;
    std::uint32_t width = 0;
    skipIndentation(width);
    if (isBlankFrom(offset)) {
        return;
    }
    lineWidth = width;
    if (continuesLineAbove(width)) {
        joinLineAbove(width, lineStart);
        return;
    }
    startOrEndBlocks(width, lineStart);
}

// A line inside brackets goes on if indented more than the innermost bracket's line, or if it starts by closing
// one (the user's rule). Any other line ends the brackets it doesn't belong to, then starts as a line of its own.
void Lexer::lexContinuedLine() {
    const std::uint32_t lineStart = offset;
    std::uint32_t width = 0;
    skipIndentation(width);
    if (isBlankFrom(offset)) {
        return;
    }
    lineWidth = width;
    const char first = text[offset];
    if (first == ')' || first == ']' || first == '}' || width > openBrackets.back().lineWidth) {
        return;
    }
    closeBracketsFrom(width);
    if (openBrackets.empty()) {
        endLine();
        startOrEndBlocks(width, lineStart);
    }
}

// Each bracket opened on a line indented width or more is never closed: a message at it, and one error token
// standing for the missing closing brackets, so the parser adds no second message.
void Lexer::closeBracketsFrom(std::uint32_t width) {
    std::optional<diagnostics::Reported> closed;
    while (!openBrackets.empty() && openBrackets.back().lineWidth >= width) {
        const std::uint32_t at = openBrackets.back().offset;
        closed = report(diagnostics::Kind::unclosedBracket, at, 1, std::format("this `{}` is never closed", text[at]),
                        {{.text = "close it, or indent the next line more"}});
        openBrackets.pop_back();
    }
    if (closed) {
        addErrorToken(*closed, offset, 0);
    }
}

// Spaces and tabs at a line's start, adding up width; returns where they end.
std::uint32_t Lexer::skipIndentation(std::uint32_t& width) {
    const std::uint32_t lineStart = offset;
    while (offset < text.size() && (text[offset] == ' ' || text[offset] == '\t')) {
        if (text[offset] == '\t') {
            lexTab();
            width += tabWidth;
        } else {
            ++offset;
            ++width;
        }
    }
    spaceBefore = offset > lineStart;
    return offset;
}

// Nothing but a comment or the line's end from here.
bool Lexer::isBlankFrom(std::uint32_t at) const {
    return at == text.size() || text[at] == '\n' || text[at] == '#' || text.substr(at, 2) == "\r\n";
}

// Python's rule: deeper starts one block; shallower ends blocks until a width matches, and a width that matches
// none is an error, the line then counting as part of the block it falls in.
void Lexer::startOrEndBlocks(std::uint32_t width, std::uint32_t lineStart) {
    if (width > blockWidths.back()) {
        checkHeaderIndent(width);
        statement = {};
        blockWidths.push_back(width);
        add(TokenKind::blockStart, 0, offset, 0);
        return;
    }
    statement = {};
    std::vector<std::uint32_t> choices = blockWidths;
    while (width < blockWidths.back()) {
        blockWidths.pop_back();
        add(TokenKind::blockEnd, 0, offset, 0);
    }
    if (width != blockWidths.back()) {
        report(diagnostics::Kind::unmatchedIndent, lineStart, offset - lineStart,
               std::format("indented {} spaces, which lines up with no block around it", width),
               {{.text = std::format("use {}", widthChoices(std::move(choices)))}});
    }
}

void Lexer::endOpenBlocks() {
    while (blockWidths.size() > 1) {
        blockWidths.pop_back();
        add(TokenKind::blockEnd, 0, offset, 0);
    }
}

// A backslash ending a line is an error (the user's rule, docs/design/lines.md). The lines still join, as the
// writer meant, so the next line gives no second message; a backslash anywhere else is just unexpected.
void Lexer::lexBackslash() {
    std::uint32_t after = offset + 1;
    while (after < text.size() && text[after] == ' ') {
        ++after;
    }
    const bool endsLine = after == text.size() || text[after] == '\n' || text.substr(after, 2) == "\r\n";
    if (!endsLine) {
        lexUnexpected(1);
        return;
    }
    addError(diagnostics::Kind::backslashContinuation, offset, 1, "a `\\` doesn't join lines",
             {{.text = "wrap the expression in `( )`"}});
    const std::size_t lineEnd = text.find('\n', after);
    offset = lineEnd == std::string_view::npos ? static_cast<std::uint32_t>(text.size())
                                               : static_cast<std::uint32_t>(lineEnd + 1);
    spaceBefore = true;
}

} // namespace lex
