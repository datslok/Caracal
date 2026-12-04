#include "parse/parser.h"

namespace parse {

namespace {

bool isAssignment(lex::TokenKind kind) {
    switch (kind) {
    case lex::TokenKind::equal:
    case lex::TokenKind::plusEqual:
    case lex::TokenKind::minusEqual:
    case lex::TokenKind::starEqual:
    case lex::TokenKind::slashEqual:
    case lex::TokenKind::slashSlashEqual:
    case lex::TokenKind::caretEqual:
    case lex::TokenKind::atEqual:
    case lex::TokenKind::percentEqual:
        return true;
    default:
        return false;
    }
}

} // namespace

// The line's first token picks its kind, a keyword or a name followed by `:=`, `:` or a function's brackets.
bool Parser::parseStatement() {
    switch (kind()) {
    case lex::TokenKind::ifKeyword:
        return parseIf();
    case lex::TokenKind::elifKeyword:
    case lex::TokenKind::elseKeyword:
        return parseClause();
    case lex::TokenKind::whileKeyword:
        return parseWhile();
    case lex::TokenKind::forKeyword:
        return parseFor();
    case lex::TokenKind::returnKeyword:
        return parseReturn();
    case lex::TokenKind::breakKeyword:
        return parseBare(NodeKind::breakStatement);
    case lex::TokenKind::continueKeyword:
        return parseBare(NodeKind::continueStatement);
    case lex::TokenKind::constKeyword:
        return parseConst();
    case lex::TokenKind::name:
        break;
    default:
        return parseExpressionLine();
    }
    const lex::TokenKind next = kindAt(current + 1);
    if (next == lex::TokenKind::colonEqual) {
        return parseDefinition();
    }
    if (next == lex::TokenKind::colon) {
        return parseTypedDefinition();
    }
    if (next == lex::TokenKind::leftParen && startsFunction()) {
        return parseFunction();
    }
    return parseExpressionLine();
}

bool Parser::parseIf() {
    const lex::TokenIndex keyword = here();
    take(NodeKind::ifStart);
    if (!parseExpression() || !endHeader(keyword)) {
        return false;
    }
    opens.push_back({.kind = Opened::ifChain, .token = keyword});
    return openBlock(Opened::ifBlock, keyword);
}

// An `elif` or `else` line, joining the if chain just above it.
bool Parser::parseClause() {
    const lex::TokenIndex keyword = here();
    const bool isElse = kind() == lex::TokenKind::elseKeyword;
    if (opens.empty() || opens.back().kind != Opened::ifChain) {
        fail(diagnostics::Kind::misplacedClause, "`" + std::string(lex::spelling(kind())) +
                                                     "` needs an `if` line just above its block, at the same indent");
        return false;
    }
    take(isElse ? NodeKind::elseStart : NodeKind::elifStart);
    if (!isElse && !parseExpression()) {
        return false;
    }
    if (!endHeader(keyword)) {
        return false;
    }
    return openBlock(isElse ? Opened::elseBlock : Opened::elifBlock, keyword);
}

bool Parser::parseWhile() {
    const lex::TokenIndex keyword = here();
    take(NodeKind::whileStart);
    if (!parseExpression() || !endHeader(keyword)) {
        return false;
    }
    return openBlock(Opened::whileBlock, keyword);
}

bool Parser::parseFor() {
    const lex::TokenIndex keyword = here();
    take(NodeKind::forStart);
    if (kind() != lex::TokenKind::name) {
        fail(diagnostics::Kind::expectedName, "expected the loop's name after `for`, as in `for i in 1 .. n:`");
        return false;
    }
    take(NodeKind::bindingName);
    if (kind() != lex::TokenKind::inKeyword) {
        fail(diagnostics::Kind::expectedIn, "expected `in` after the loop's name, as in `for i in 1 .. n:`");
        return false;
    }
    ++current;
    if (!parseExpression() || !endHeader(keyword)) {
        return false;
    }
    return openBlock(Opened::forBlock, keyword);
}

bool Parser::parseReturn() {
    const lex::TokenIndex keyword = here();
    ++current;
    if (kind() == lex::TokenKind::endOfLine) {
        add(NodeKind::returnNothing, keyword);
        return endLine();
    }
    if (!parseExpression()) {
        return false;
    }
    add(NodeKind::returnValue, keyword);
    return endLine();
}

bool Parser::parseBare(NodeKind nodeKind) {
    take(nodeKind);
    return endLine();
}

// `x := value`
bool Parser::parseDefinition(NodeKind nodeKind) {
    definedName = here();
    take(NodeKind::bindingName);
    const lex::TokenIndex define = here();
    ++current;
    if (!parseExpression()) {
        return false;
    }
    add(nodeKind, define);
    return endLine();
}

// `const g := value` or `const h: Type = value`; the keyword makes no node, the definition's kind says it.
bool Parser::parseConst() {
    ++current;
    if (kind() != lex::TokenKind::name) {
        fail(diagnostics::Kind::expectedName, "expected the const's name after `const`, as in `const g := 9.81`");
        return false;
    }
    const lex::TokenKind next = kindAt(current + 1);
    if (next == lex::TokenKind::colonEqual) {
        return parseDefinition(NodeKind::constDefinition);
    }
    if (next == lex::TokenKind::colon) {
        return parseTypedDefinition(NodeKind::typedConstDefinition);
    }
    definedName = here();
    ++current;
    fail(diagnostics::Kind::expectedEqual, "a const needs `:=` and its value, as in `const g := 9.81`");
    return false;
}

// `x: Type = value`
bool Parser::parseTypedDefinition(NodeKind nodeKind) {
    definedName = here();
    take(NodeKind::bindingName);
    const lex::TokenIndex colon = here();
    ++current;
    if (!parseExpression()) {
        return false;
    }
    add(NodeKind::typeAnnotation, colon);
    if (kind() != lex::TokenKind::equal) {
        fail(diagnostics::Kind::expectedEqual, "expected `=` and a value after the type, as in `speed: f32 = 5.5`");
        return false;
    }
    const lex::TokenIndex equal = here();
    ++current;
    if (!parseExpression()) {
        return false;
    }
    add(nodeKind, equal);
    return endLine();
}

// Whether a line starting `name(` defines a function: its brackets are followed by `->` or `:=`. Looking ahead costs
// one more pass over the brackets, once per line, so parsing still grows with the tokens.
bool Parser::startsFunction() const {
    int depth = 0;
    std::uint32_t index = current + 1;
    while (true) {
        const lex::TokenKind token = kindAt(index);
        if (token == lex::TokenKind::leftParen) {
            ++depth;
        } else if (token == lex::TokenKind::rightParen) {
            --depth;
        } else if (token == lex::TokenKind::endOfLine || token == lex::TokenKind::endOfFile) {
            return false;
        }
        ++index;
        if (depth == 0) {
            const lex::TokenKind after = kindAt(index);
            return after == lex::TokenKind::arrow || after == lex::TokenKind::colonEqual;
        }
    }
}

// A line that may not be a body on its header's line: another header.
bool Parser::startsHeader() const {
    switch (kind()) {
    case lex::TokenKind::ifKeyword:
    case lex::TokenKind::elifKeyword:
    case lex::TokenKind::elseKeyword:
    case lex::TokenKind::whileKeyword:
    case lex::TokenKind::forKeyword:
        return true;
    case lex::TokenKind::name:
        return kindAt(current + 1) == lex::TokenKind::leftParen && startsFunction();
    default:
        return false;
    }
}

// Whether the rest of the line changes something, with `=` or `+=` and the like, rather than giving a value.
bool Parser::changesSomething() const {
    for (std::uint32_t index = current;; ++index) {
        const lex::TokenKind token = kindAt(index);
        if (token == lex::TokenKind::endOfLine || token == lex::TokenKind::endOfFile) {
            return false;
        }
        if (isAssignment(token)) {
            return true;
        }
    }
}

// `name(parameters) -> Type :=` then a value on the line, an instruction on the line (a block of that one line,
// giving nothing), or a block below it.
bool Parser::parseFunction() {
    definedName = here();
    take(NodeKind::functionStart);
    take(NodeKind::parametersStart);
    while (kind() != lex::TokenKind::rightParen) {
        if (!parseParameter()) {
            return false;
        }
        if (kind() == lex::TokenKind::comma) {
            ++current;
        } else if (kind() != lex::TokenKind::rightParen) {
            fail(diagnostics::Kind::expectedClosingBracket, "expected `,` or `)` after a parameter");
            return false;
        }
    }
    take(NodeKind::parameters);
    if (kind() == lex::TokenKind::arrow) {
        const lex::TokenIndex arrow = here();
        ++current;
        if (!parseExpression()) {
            return false;
        }
        add(NodeKind::returnType, arrow);
    }
    if (kind() != lex::TokenKind::colonEqual) {
        fail(diagnostics::Kind::expectedEqual, "expected `:=` after the return type, then the function's body");
        return false;
    }
    const lex::TokenIndex define = here();
    ++current;
    if (kind() == lex::TokenKind::endOfLine || startsHeader() || changesSomething()) {
        return openBlock(Opened::functionBlock, define);
    }
    if (!parseExpression()) {
        return false;
    }
    add(NodeKind::function, define);
    return endLine();
}

// `x` or `x: Type`
bool Parser::parseParameter() {
    if (kind() != lex::TokenKind::name) {
        fail(diagnostics::Kind::expectedName, "expected a parameter's name, as in `x` or `x: f64`");
        return false;
    }
    take(NodeKind::bindingName);
    if (kind() != lex::TokenKind::colon) {
        add(NodeKind::parameter, lex::TokenIndex{.value = current - 1});
        return true;
    }
    const lex::TokenIndex colon = here();
    ++current;
    if (!parseExpression()) {
        return false;
    }
    add(NodeKind::typeAnnotation, colon);
    add(NodeKind::typedParameter, colon);
    return true;
}

// An expression on its own, or the target of `=` or `+=` and the like, then the value.
bool Parser::parseExpressionLine() {
    const lex::TokenIndex first = here();
    if (!parseExpression()) {
        return false;
    }
    if (!isAssignment(kind())) {
        add(NodeKind::expressionStatement, first);
        return endLine();
    }
    const lex::TokenIndex assign = here();
    ++current;
    if (!parseExpression()) {
        return false;
    }
    add(NodeKind::assignment, assign);
    return endLine();
}

} // namespace parse
