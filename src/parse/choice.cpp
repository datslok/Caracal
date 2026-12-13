#include "parse/parser.h"

#include <format>

// `if c then a else b` (docs/design/syntax.md): looser than every operator, but a side with one other than a sign or a
// power needs brackets, and so does a choice after one, so `if c then a else b + 1` is never misread (the user's rule).

namespace parse {

namespace {

bool needsBracketsInChoice(Group group) {
    return group != Group::sign && group != Group::power;
}

} // namespace

// Whether the line's `if` picks a value, so a `then` outside brackets comes before any `:`. The look ends at the first
// of them, so parsing still grows with the tokens.
bool Parser::startsChoice() const {
    int depth = 0;
    for (std::uint32_t index = current + 1;; ++index) {
        switch (kindAt(index)) {
        case lex::TokenKind::leftParen:
        case lex::TokenKind::leftSquare:
            ++depth;
            break;
        case lex::TokenKind::rightParen:
        case lex::TokenKind::rightSquare:
            --depth;
            break;
        case lex::TokenKind::thenKeyword:
            if (depth <= 0) {
                return true;
            }
            break;
        case lex::TokenKind::colon:
            if (depth <= 0) {
                return false;
            }
            break;
        case lex::TokenKind::endOfLine:
        case lex::TokenKind::endOfFile:
            return false;
        default:
            break;
        }
    }
}

// The operator waiting in the value just read that needs brackets there: the first, which binds loosest.
const Pending* Parser::looseOperator() const {
    const Pending* loosest = nullptr;
    for (auto entry = pending.rbegin(); entry != pending.rend() && isOperator(*entry); ++entry) {
        if (needsBracketsInChoice(entry->group)) {
            loosest = &*entry;
        }
    }
    return loosest;
}

// At an `if` where a value starts.
bool Parser::parseChoiceIf() {
    const Pending* before = pending.empty() ? nullptr : &pending.back();
    if (before && isOperator(*before)) {
        const std::string_view symbol = lex::spelling(tokens.tokens[before->token].kind());
        const bool sign = before->group == Group::sign;
        const char* example = sign                                    ? "{}(if a then b else c)"
                              : before->kind == Pending::Kind::prefix ? "{} (if a then b else c)"
                                                                      : "a {} (if b then c else d)";
        fail(diagnostics::Kind::bracketsNeeded, std::format("an `if` after `{}` needs brackets", symbol),
             {{.text = "write `" + std::vformat(example, std::make_format_args(symbol)) + "`"}});
        return false;
    }
    if (before && (before->kind == Pending::Kind::choiceIf || before->kind == Pending::Kind::choiceThen)) {
        const bool inCondition = before->kind == Pending::Kind::choiceIf;
        fail(diagnostics::Kind::bracketsNeeded,
             std::format("an `if` inside the {} of another needs brackets", inCondition ? "condition" : "first value"),
             {{.text = inCondition ? "write `if (if a then b else c) then d else e`"
                                   : "write `if a then (if b then c else d) else e`"}});
        return false;
    }
    pending.push_back({.kind = Pending::Kind::choiceIf, .token = here()});
    ++current;
    return true;
}

// Whether the value just read is this part of an open choice, or the end of it.
bool Parser::insideChoice(Pending::Kind part) const {
    auto entry = pending.rbegin();
    while (entry != pending.rend() && isOperator(*entry)) {
        ++entry;
    }
    return entry != pending.rend() && entry->kind == part;
}

void Parser::parseChoiceThen() {
    addOperators();
    pending.back().kind = Pending::Kind::choiceThen;
    ++current;
}

bool Parser::parseChoiceElse() {
    if (const Pending* loose = looseOperator()) {
        const std::string_view symbol = lex::spelling(tokens.tokens[loose->token].kind());
        std::string value = std::format("(a {} b)", symbol);
        if (loose->kind == Pending::Kind::prefix) {
            value = std::format("({} a)", symbol);
        } else if (loose->group == Group::convert) {
            value = std::format("(a -> {})", tokenText(lex::TokenIndex{.value = loose->token.value + 1}));
        }
        fail(diagnostics::Kind::bracketsNeeded, std::format("a value with `{}` after `then` needs brackets", symbol),
             {{.text = std::format("write `if c then {} else d`", value)}});
        return false;
    }
    addOperators();
    pending.back().kind = Pending::Kind::choiceElse;
    ++current;
    return true;
}

// Whether the binary operator here would stand bare in a choice's second value; reported if so. A `not` may start
// one: `if c then a else not b` reads one way.
bool Parser::reportedInSecondValue(Group group) {
    if (pending.empty() || pending.back().kind != Pending::Kind::choiceElse || !needsBracketsInChoice(group)) {
        return false;
    }
    const std::string_view symbol = lex::spelling(kind());
    const bool converts = group == Group::convert && kindAt(current + 1) == lex::TokenKind::name;
    const std::string_view right = converts ? tokenText(lex::TokenIndex{.value = current + 1}) : "d";
    fail(diagnostics::Kind::bracketsNeeded,
         std::format("`else` and `{}` need brackets to show which comes first", symbol),
         {{.text =
               std::format("write `if a then b else (c {0} {1})` or `(if a then b else c) {0} {1}`", symbol, right)}});
    return true;
}

// Whether a choice ends here before its `then` or `else`; reported if so.
bool Parser::reportedUnfinishedChoice() {
    const bool noThen = insideChoice(Pending::Kind::choiceIf);
    if (!noThen && !insideChoice(Pending::Kind::choiceThen)) {
        return false;
    }
    fail(noThen ? diagnostics::Kind::expectedThen : diagnostics::Kind::expectedElse,
         noThen ? "expected `then` and the value to take when the condition is true"
                : "expected `else` and the value to take when the condition is false",
         {{.text = "write `if c then a else b`"}});
    return true;
}

// Finishes a value at its comma, closing bracket or end: its operators, then the choices it ends, the last first, so a
// row of them reads as `elif` does.
bool Parser::finishValue() {
    if (reportedUnfinishedChoice()) {
        return false;
    }
    addOperators();
    while (!pending.empty() && pending.back().kind == Pending::Kind::choiceElse) {
        add(NodeKind::choice, pending.back().token);
        pending.pop_back();
    }
    // Then the unnamed functions whose value it is, the innermost first.
    while (!pending.empty() && pending.back().kind == Pending::Kind::mapsTo) {
        add(NodeKind::unnamedFunction, pending.back().token);
        pending.pop_back();
    }
    return true;
}

} // namespace parse
