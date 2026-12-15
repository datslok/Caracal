#include "parse/parser.h"

#include <algorithm>
#include <format>

// `if c then a else b` (docs/design/choices.md): looser than every operator, but a second value with one other than a
// sign or a power needs brackets, and so does a choice after one, so `if c then a else b + 1` is never misread (the
// user's rule). Between `then` and `else` nothing can be.

namespace parse {

namespace {

bool needsBracketsInChoice(Group group) {
    return group != Group::sign && group != Group::power;
}

} // namespace

// Whether the line's `if` picks a value, `if won then 1 else 2`, rather than opening a block, `if won then x = 1`: an
// `else` outside brackets follows its `then` before anything only an instruction has (`=`, `+=`, `:=`, `return`), or
// an old header's `:`. The look ends at the line's end, so parsing still grows with the tokens. Only a function's
// body of one value lines its `else` up on the next line; elsewhere an `else` there is the block's own clause.
bool Parser::startsChoice() const {
    int depth = 0;
    bool afterThen = false;
    for (std::uint32_t index = current + 1;; ++index) {
        const lex::TokenKind kind = kindAt(index);
        switch (kind) {
        case lex::TokenKind::leftParen:
        case lex::TokenKind::leftSquare:
            ++depth;
            break;
        case lex::TokenKind::rightParen:
        case lex::TokenKind::rightSquare:
            --depth;
            break;
        case lex::TokenKind::thenKeyword:
            afterThen = afterThen || depth <= 0;
            break;
        case lex::TokenKind::elseKeyword:
            if (depth <= 0 && afterThen) {
                return true;
            }
            break;
        case lex::TokenKind::colon:
        case lex::TokenKind::colonEqual:
        case lex::TokenKind::returnKeyword:
            if (depth <= 0) {
                return false;
            }
            break;
        case lex::TokenKind::endOfLine:
            // A function's body of one value may line its `else` up below (the user's rule, docs/design/lines.md).
            return afterThen && kindAt(index + 1) == lex::TokenKind::elseKeyword && inside(Opened::functionBlock) &&
                   opens.back().firstToken == here();
        case lex::TokenKind::endOfFile:
            return false;
        default:
            if (depth <= 0 && isAssignment(kind)) {
                return false;
            }
            break;
        }
    }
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

// At the `then` or `else` of the innermost choice: on to the value after it.
void Parser::startChoiceValue(Pending::Kind part) {
    addOperators();
    pending.back().kind = part;
    ++current;
}

// At a `mut`: whether it starts a side of the choice a name is given, as in `p := if c then mut ps[0] else mut ps[1]`
// (the user's choice, docs/design/memory.md); steps over it. The checker reads it from its token.
bool Parser::takesSideMut() {
    const lex::TokenKind before = kindAt(current - 1);
    const bool startsSide = before == lex::TokenKind::thenKeyword || before == lex::TokenKind::elseKeyword;
    const bool isWhole = std::ranges::all_of(
        pending, [](const Pending& entry) { return isChoice(entry) || entry.kind == Pending::Kind::paren; });
    if (!sidesTakeMut || !startsSide || !isWhole) {
        return false;
    }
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
