#include "parse/parser.h"

#include <format>

// `a if c else b` (docs/design/syntax.md): looser than every operator, but a side with one other than a sign or a power
// needs brackets, so `10 + a if c else b` is never misread (the user's rule).

namespace parse {

namespace {

bool needsBracketsInChoice(Group group) {
    return group != Group::sign && group != Group::power;
}

} // namespace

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

// At the `if` after a value, which is the first value of a choice, or the next one in a row of them.
bool Parser::parseChoiceIf() {
    if (const Pending* loose = looseOperator()) {
        failFirstValue(*loose);
        return false;
    }
    addOperators();
    if (!pending.empty() && pending.back().kind == Pending::Kind::choiceIf) {
        fail(diagnostics::Kind::bracketsNeeded, "an `if` inside the condition of another needs brackets",
             {{.text = "write `a if (b if c else d) else e`"}});
        return false;
    }
    pending.push_back({.kind = Pending::Kind::choiceIf, .token = here()});
    ++current;
    return true;
}

// Whether the `else` here ends the condition of an open choice.
bool Parser::endsChoiceCondition() const {
    auto entry = pending.rbegin();
    while (entry != pending.rend() && isOperator(*entry)) {
        ++entry;
    }
    return entry != pending.rend() && entry->kind == Pending::Kind::choiceIf;
}

void Parser::parseChoiceElse() {
    addOperators();
    pending.back().kind = Pending::Kind::choiceElse;
    ++current;
}

// Whether the binary operator here would stand bare in a choice's second value; reported if so. A `not` may start
// one: `a if c else not b` reads one way.
bool Parser::reportedInSecondValue(Group group) {
    if (pending.empty() || pending.back().kind != Pending::Kind::choiceElse || !needsBracketsInChoice(group)) {
        return false;
    }
    const std::string_view symbol = lex::spelling(kind());
    const bool converts = group == Group::convert && kindAt(current + 1) == lex::TokenKind::name;
    const std::string_view right = converts ? tokenText(lex::TokenIndex{.value = current + 1}) : "d";
    fail(diagnostics::Kind::bracketsNeeded,
         std::format("`else` and `{}` need brackets to show which comes first", symbol),
         {{.text = std::format("write `a if b else (c {0} {1})` or `(a if b else c) {0} {1}`", symbol, right)}});
    return true;
}

void Parser::failFirstValue(const Pending& loose) {
    const std::string_view symbol = lex::spelling(tokens.tokens[loose.token].kind());
    std::string help = std::format("write `(a {0} b) if c else d` or `a {0} (b if c else d)`", symbol);
    if (loose.kind == Pending::Kind::prefix) {
        help = std::format("write `({0} a) if b else c` or `{0} (a if b else c)`", symbol);
    } else if (loose.group == Group::convert) {
        // A type can't be chosen, so there is one reading.
        const std::string_view type = tokenText(lex::TokenIndex{.value = loose.token.value + 1});
        help = std::format("write `(a -> {}) if b else c`", type);
    }
    fail(diagnostics::Kind::bracketsNeeded,
         std::format("`{}` and `if` need brackets to show which comes first", symbol), {{.text = std::move(help)}});
}

// Finishes a value at its comma, closing bracket or end: its operators, then the choices it ends, the last first, so a
// row of them reads as `elif` does.
bool Parser::finishValue() {
    addOperators();
    while (!pending.empty() && pending.back().kind == Pending::Kind::choiceElse) {
        add(NodeKind::choice, pending.back().token);
        pending.pop_back();
    }
    if (!pending.empty() && pending.back().kind == Pending::Kind::choiceIf) {
        fail(diagnostics::Kind::expectedElse, "expected `else` and the value to take when the condition is false",
             {{.text = "write `a if c else b`"}});
        return false;
    }
    // Then the unnamed functions whose value it is, the innermost first.
    while (!pending.empty() && pending.back().kind == Pending::Kind::mapsTo) {
        add(NodeKind::unnamedFunction, pending.back().token);
        pending.pop_back();
    }
    return true;
}

} // namespace parse
