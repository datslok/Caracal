#include "lex/lexer.h"

namespace lex {

std::string_view spelling(TokenKind kind) {
    switch (kind) {
    case TokenKind::leftParen:
        return "(";
    case TokenKind::rightParen:
        return ")";
    case TokenKind::leftSquare:
        return "[";
    case TokenKind::rightSquare:
        return "]";
    case TokenKind::leftCurly:
        return "{";
    case TokenKind::rightCurly:
        return "}";
    case TokenKind::underscore:
        return "_";
    default:
        break;
    }
    const std::string_view symbol = operatorSpelling(kind);
    return symbol.empty() ? keywordSpelling(kind) : symbol;
}

} // namespace lex
