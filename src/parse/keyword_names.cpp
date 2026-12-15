#include "parse/parser.h"

#include <format>

// A keyword written where a name goes (the user's choice, docs/design/names.md): told only when what follows it could
// follow a name, since the word may be meant as the keyword it is, as in `import math`.

namespace parse {

namespace {

// `=`, `+=` and the like: the line changes what is before it.
bool changesValue(lex::TokenKind kind) {
    switch (kind) {
    case lex::TokenKind::equal:
    case lex::TokenKind::plusEqual:
    case lex::TokenKind::minusEqual:
    case lex::TokenKind::starEqual:
    case lex::TokenKind::slashEqual:
    case lex::TokenKind::slashSlashEqual:
    case lex::TokenKind::percentEqual:
    case lex::TokenKind::caretEqual:
    case lex::TokenKind::atEqual:
        return true;
    default:
        return false;
    }
}

// `else:`, `try:` and `except:` are whole headers, so a `:` after one gives it no type.
bool isWholeHeader(lex::TokenKind kind) {
    return kind == lex::TokenKind::elseKeyword || kind == lex::TokenKind::tryKeyword ||
           kind == lex::TokenKind::exceptKeyword;
}

bool mayFollowName(lex::TokenKind kind) {
    switch (kind) {
    case lex::TokenKind::colonEqual:
    case lex::TokenKind::colon:
    case lex::TokenKind::comma:
    case lex::TokenKind::dot:
    case lex::TokenKind::rightParen:
    case lex::TokenKind::leftSquare:
    case lex::TokenKind::rightSquare:
    case lex::TokenKind::endOfLine:
        return true;
    default:
        return changesValue(kind) || lex::isBinaryOperator(kind);
    }
}

// Between two values, or around a choice's condition: after one, or in its place, a value is missing, not a name.
bool joinsValues(lex::TokenKind kind) {
    return lex::isBinaryOperator(kind) || kind == lex::TokenKind::ifKeyword || kind == lex::TokenKind::thenKeyword ||
           kind == lex::TokenKind::elseKeyword;
}

} // namespace

// `last := 3`, `test: f64 = 2.0`, `keep += 1`, `test(x) := x`: a line that defines or changes a keyword. Not
// `const := 3`, which forgot its name.
bool Parser::failIfKeywordNamed() {
    if (!lex::isKeyword(kind()) || kind() == lex::TokenKind::constKeyword) {
        return false;
    }
    const lex::TokenKind next = kindAt(current + 1);
    const bool typed = next == lex::TokenKind::colon && !isWholeHeader(kind());
    const bool defined = next == lex::TokenKind::colonEqual || definesFunctionHere();
    if (!typed && !defined && !changesValue(next)) {
        return false;
    }
    fail(diagnostics::Kind::expectedName, std::format("expected a name before `{}`", lex::spelling(next)));
    return true;
}

// `test(x) := x` or `test(x) -> f64 := x`. A header's `then` or `do` first, or Python's `:`, means another line, as
// `if (x) -> f64 > 2 then y := 3`; and `return (x) -> f64` has no `:=` at all.
bool Parser::definesFunctionHere() const {
    std::uint32_t index = afterBlanks();
    if (kindAt(index) != lex::TokenKind::leftParen) {
        return false;
    }
    index = afterBrackets(index);
    while (kindAt(index) != lex::TokenKind::colonEqual) {
        const lex::TokenKind here = kindAt(index);
        if (here == lex::TokenKind::colon || here == lex::TokenKind::thenKeyword || here == lex::TokenKind::doKeyword ||
            here == lex::TokenKind::endOfLine || here == lex::TokenKind::endOfFile) {
            return false;
        }
        ++index;
    }
    return true;
}

// Whether the keyword here, where the message expected something else, was meant as a name.
bool Parser::usedAsName(diagnostics::Kind expected) const {
    if (!lex::isKeyword(kind())) {
        return false;
    }
    const lex::TokenKind next = kindAt(current + 1);
    if (expected == diagnostics::Kind::expectedName) {
        return mayFollowName(next) || next == lex::TokenKind::leftParen;
    }
    return expected == diagnostics::Kind::expectedExpression && mayFollowName(next) && !joinsValues(kind());
}

std::vector<diagnostics::Help> Parser::keywordHelp(diagnostics::Kind expected) const {
    if (!usedAsName(expected)) {
        return {};
    }
    return {{.text = std::format("`{}` is a keyword, so it can't be a name", lex::spelling(kind()))}};
}

} // namespace parse
