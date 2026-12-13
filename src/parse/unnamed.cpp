#include "parse/parser.h"

#include <algorithm>
#include <format>

// Unnamed functions, `x => x^2`, `(x, y) => x + y` and `() => 4` (docs/design/function-values.md). `=>` waits on the
// expression's stack until its value ends, so everything after it belongs to the function.

namespace parse {

// Whether the name or `(` here starts one. The look stops at the next bracket, so no token is looked at by two.
bool Parser::startsUnnamed() const {
    if (kind() == lex::TokenKind::name) {
        return kindAt(current + 1) == lex::TokenKind::fatArrow;
    }
    for (std::uint32_t index = current + 1;; ++index) {
        switch (kindAt(index)) {
        case lex::TokenKind::rightParen:
            return kindAt(index + 1) == lex::TokenKind::fatArrow;
        case lex::TokenKind::leftParen:
        case lex::TokenKind::leftSquare:
        case lex::TokenKind::leftCurly:
        case lex::TokenKind::endOfLine:
        case lex::TokenKind::endOfFile:
            return false;
        default:
            break;
        }
    }
}

// Its inputs and the `=>`; the body is then read as the rest of the expression.
bool Parser::parseUnnamedStart() {
    const Pending* before = pending.empty() ? nullptr : &pending.back();
    if (before && (isOperator(*before) || isChoice(*before))) {
        const std::string_view text = before->kind == Pending::Kind::choiceThen ? "then"
                                      : before->kind == Pending::Kind::choiceElse
                                          ? "else"
                                          : lex::spelling(tokens.tokens[before->token].kind());
        fail(diagnostics::Kind::bracketsNeeded, std::format("an unnamed function after `{}` needs brackets", text),
             {{.text = "write `(x => ...)`"}});
        return false;
    }
    const lex::TokenIndex first = here();
    add(NodeKind::unnamedStart, first);
    add(NodeKind::parametersStart, first);
    if (kind() == lex::TokenKind::name) {
        parseInput();
        add(NodeKind::parameters, first);
    } else {
        ++current;
        while (kind() != lex::TokenKind::rightParen) {
            if (kind() != lex::TokenKind::name) {
                fail(diagnostics::Kind::expectedName, "expected an input's name, as in `(x, y) => x + y`");
                return false;
            }
            parseInput();
            if (kind() == lex::TokenKind::colon) {
                fail(diagnostics::Kind::notBuiltYet, "an unnamed function's input takes no type yet");
                return false;
            }
            if (kind() == lex::TokenKind::comma && kindAt(current + 1) == lex::TokenKind::name) {
                ++current;
            } else if (kind() != lex::TokenKind::rightParen) {
                fail(diagnostics::Kind::expectedClosingBracket, "expected `,` and a name, or `)`, after an input");
                return false;
            }
        }
        take(NodeKind::parameters);
    }
    pending.push_back({.kind = Pending::Kind::mapsTo, .token = here()});
    ++current;
    if (kind() == lex::TokenKind::endOfLine) {
        // The user's rule: one value, never a block.
        fail(diagnostics::Kind::expectedExpression, "an unnamed function is one value, on the same line",
             {{.text = "give a longer one a name, as in `f(x) :=`, with its lines below"}});
        return false;
    }
    return true;
}

void Parser::parseInput() {
    const lex::TokenIndex name = here();
    take(NodeKind::bindingName);
    add(NodeKind::parameter, name);
}

// `x => total += x`: told here, where the `+=` can't be read.
bool Parser::reportedChangeInUnnamed() {
    if (!isAssignment(kind()) || !std::ranges::contains(pending, Pending::Kind::mapsTo, &Pending::kind)) {
        return false;
    }
    fail(diagnostics::Kind::outerCantChange, "an unnamed function gives a value; it can't change a variable",
         {{.text = "give the new value back and change the variable outside, or use a `for` loop"}});
    return true;
}

} // namespace parse
