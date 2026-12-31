#include "parse/parser.h"

#include <algorithm>
#include <format>

namespace parse {

namespace {

bool isBracket(const Pending& entry) {
    return entry.kind == Pending::Kind::paren || entry.kind == Pending::Kind::call ||
           entry.kind == Pending::Kind::index || entry.kind == Pending::Kind::list;
}

// Brackets that `]` closes: an index's after a value, or a list's.
bool isSquare(Pending::Kind kind) {
    return kind == Pending::Kind::index || kind == Pending::Kind::list;
}

} // namespace

/*
 * One expression, by Dijkstra's shunting yard: operands go straight into the tree, operators and brackets wait on a
 * stack until the operator after them shows which binds first (precedence.cpp). The tree comes out children first,
 * as it is stored, with no recursion, so nesting has no depth limit. Stops before the first token that can't
 * continue it, outside any bracket.
 */
bool Parser::parseExpression() {
    pending.clear();
    bool callJustOpened = false;
    while (true) {
        if (!parseOperand(callJustOpened)) {
            return false;
        }
        // After an operand: a call, an operator, a closing bracket, a comma, or the end.
        bool continues = false;
        while (!continues) {
            goOnAtSameIndent();
            if (readingType && kind() == lex::TokenKind::star) {
                take(NodeKind::severalType);
            } else if (readingType && kind() == lex::TokenKind::plus) {
                fail(diagnostics::Kind::notBuiltYet, "`+` after a type, at least one, isn't built yet; write `*`");
                return false;
            } else if (kind() == lex::TokenKind::leftParen) {
                take(NodeKind::callStart);
                pending.push_back({.kind = Pending::Kind::call, .token = lex::TokenIndex{.value = current - 1}});
                callJustOpened = true;
                continues = true;
            } else if (kind() == lex::TokenKind::leftSquare) {
                take(NodeKind::indexStart);
                pending.push_back({.kind = Pending::Kind::index, .token = lex::TokenIndex{.value = current - 1}});
                continues = true;
            } else if (kind() == lex::TokenKind::dot) {
                if (!parseDotName()) {
                    return false;
                }
            } else if (const std::optional<Group> group = binaryGroup(kind())) {
                if (!parseBinary(*group)) {
                    return false;
                }
                continues = true;
            } else if (kind() == lex::TokenKind::thenKeyword && insideChoice(Pending::Kind::choiceIf)) {
                startChoiceValue(Pending::Kind::choiceThen);
                continues = true;
            } else if (kind() == lex::TokenKind::elseKeyword && insideChoice(Pending::Kind::choiceThen)) {
                startChoiceValue(Pending::Kind::choiceElse);
                continues = true;
            } else if (kind() == lex::TokenKind::ifKeyword) {
                // Python's order. An `else` lined up below belongs to it, so it needs no message of its own.
                skippingClauses = linesUp;
                fail(diagnostics::Kind::questionFirst, "the question comes first, as in a long `if`",
                     {{.text = "write `if c then a else b`"}});
                return false;
            } else if ((kind() == lex::TokenKind::rightParen || kind() == lex::TokenKind::rightSquare) &&
                       insideBrackets()) {
                if (!closeBracket()) {
                    return false;
                }
            } else if (kind() == lex::TokenKind::comma && insideBrackets()) {
                if (!nextArgument()) {
                    return false;
                }
                continues = true;
            } else if (reportedChangeInUnnamed() || reportedUnfinishedChoice()) {
                return false;
            } else if (insideBrackets()) {
                failUnclosed();
                return false;
            } else {
                return finishValue();
            }
        }
    }
}

// Steps over the line's end if the next line goes on with the value (parser.h, `linesUp`).
void Parser::goOnAtSameIndent() {
    if (!linesUp || kind() != lex::TokenKind::endOfLine) {
        return;
    }
    const lex::TokenKind next = kindAt(current + 1);
    if (binaryGroup(next) || (next == lex::TokenKind::elseKeyword && insideChoice(Pending::Kind::choiceThen))) {
        ++current;
    }
}

// Signs and brackets before an operand, then the operand; or a call's `)` straight after its `(`.
bool Parser::parseOperand(bool& callJustOpened) {
    while (true) {
        const bool justOpened = callJustOpened;
        callJustOpened = false;
        switch (kind()) {
        case lex::TokenKind::name:
            if (startsUnnamed()) {
                if (!parseUnnamedStart()) {
                    return false;
                }
                continue;
            }
            if (startsNamedPart()) {
                take(NodeKind::partName);
                pending.back().named = true;
                pending.push_back({.kind = Pending::Kind::namedPart, .token = here()});
                ++current;
                continue;
            }
            if (startsNamedArgument()) {
                take(NodeKind::argumentName);
                pending.push_back({.kind = Pending::Kind::namedArgument, .token = here()});
                ++current;
                continue;
            }
            take(NodeKind::name);
            return true;
        case lex::TokenKind::integer:
            take(NodeKind::integer);
            return true;
        case lex::TokenKind::decimal:
            take(NodeKind::decimal);
            return true;
        case lex::TokenKind::trueKeyword:
        case lex::TokenKind::falseKeyword:
            take(NodeKind::boolean);
            return true;
        case lex::TokenKind::thisTypeKeyword:
            if (inside(Opened::interfaceBlock)) {
                take(NodeKind::thisType);
                return true;
            }
            fail(diagnostics::Kind::interfaceLine,
                 "`ThisType` is the type that fits an interface, so only an interface's lines use it",
                 {{.text = "write the type's own name here"}});
            return false;
        case lex::TokenKind::nothingKeyword:
            if (afterArrow()) {
                take(NodeKind::nothingType);
                return true;
            }
            failNothing();
            return false;
        case lex::TokenKind::ifKeyword:
            if (!parseChoiceIf()) {
                return false;
            }
            continue;
        case lex::TokenKind::mutKeyword:
            if (!pending.empty() && pending.back().kind == Pending::Kind::call) {
                // Rust's and Swift's habit; only the definition says it (the user's rule, docs/design/parameters.md).
                skipMisplacedMut("a call writes nothing for `mut`");
                continue;
            }
            if (readingType) {
                // The checker reads it from the token before the input (docs/design/function-values.md).
                if (kindAt(current - 1) == lex::TokenKind::keepKeyword && atFunctionInput(current - 1)) {
                    skipMisplaced(diagnostics::Kind::misplacedMut,
                                  "a kept input is the function's own, so it changes with no `mut`");
                    continue;
                }
                if (atFunctionInput(current)) {
                    ++current;
                    continue;
                }
                failMutInType();
                return false;
            }
            if (takesSideMut()) {
                continue;
            }
            fail(diagnostics::Kind::misplacedMut,
                 "`mut` goes right after `:=` or `in`, as in `p := mut ps[3]` and `for p in mut ps`");
            return false;
        case lex::TokenKind::keepKeyword:
            // The checker reads it from the token before the input (docs/design/parameters.md).
            if (atFunctionInput(current)) {
                ++current;
                continue;
            }
            failKeepInExpression();
            return false;
        case lex::TokenKind::lookKeyword:
            // Not `look := 3` or `print(look)`, a name that can't be one (failure's keyword help).
            if (kindAt(current + 1) != lex::TokenKind::name) {
                break;
            }
            fail(diagnostics::Kind::misplacedLook,
                 "`look` goes before a name's type, as in `row: look List[f64] = grid[0]`, or after a function's `->`");
            return false;
        case lex::TokenKind::sliceKeyword:
            if (readingType && takeSliceOfFunctionInput()) {
                continue;
            }
            if (kindAt(current + 1) != lex::TokenKind::name) {
                break;
            }
            fail(diagnostics::Kind::misplacedSlice,
                 "`slice` goes before a `mut` input's or a name's type, `mut xs: slice List[f64]`, or after `-> mut`");
            return false;
        case lex::TokenKind::eachKeyword:
            if (usedAsName(diagnostics::Kind::expectedExpression)) {
                break;
            }
            fail(diagnostics::Kind::notBuiltYet, "testing each element, as in `each xs > 0`, isn't built yet");
            return false;
        case lex::TokenKind::underscore:
            fail(diagnostics::Kind::underscoreHoldsNothing, "`_` means 'don't care', so it holds nothing");
            return false;
        case lex::TokenKind::leftParen:
            if (startsUnnamed()) {
                if (!parseUnnamedStart()) {
                    return false;
                }
                continue;
            }
            pending.push_back({.kind = Pending::Kind::paren, .token = here()});
            take(NodeKind::parenStart);
            continue;
        case lex::TokenKind::leftSquare:
            pending.push_back({.kind = Pending::Kind::list, .token = here()});
            take(NodeKind::listStart);
            continue;
        case lex::TokenKind::rightSquare:
            // `[]`, a list with no elements.
            if (!pending.empty() && pending.back().kind == Pending::Kind::list &&
                kindAt(current - 1) == lex::TokenKind::leftSquare) {
                take(NodeKind::list);
                pending.pop_back();
                return true;
            }
            if (leavesOutEnd()) {
                return takeOpenEnd(NodeKind::noEnd, lex::TokenIndex{.value = current - 1},
                                   kindAt(current - 1) == lex::TokenKind::dotDotLess ||
                                       kindAt(current - 1) == lex::TokenKind::lessDotDotLess);
            }
            break;
        case lex::TokenKind::dotDot:
        case lex::TokenKind::dotDotLess:
        case lex::TokenKind::lessDotDot:
        case lex::TokenKind::lessDotDotLess:
            if (kindAt(current - 1) == lex::TokenKind::leftSquare && !pending.empty() &&
                pending.back().kind == Pending::Kind::index) {
                return takeOpenEnd(NodeKind::noStart, here(),
                                   kind() == lex::TokenKind::lessDotDot || kind() == lex::TokenKind::lessDotDotLess);
            }
            break;
        case lex::TokenKind::lastKeyword:
            if (std::ranges::any_of(pending, [&](const Pending& entry) { return holdsPosition(entry); })) {
                take(NodeKind::lastPosition);
                return true;
            }
            fail(diagnostics::Kind::lastOutsideBrackets,
                 "`last` is a list's last position, so it goes inside `[ ]`, as in `xs[last]`");
            return false;
        case lex::TokenKind::rightParen:
            if (justOpened) {
                return closeBracket();
            }
            if (endsNoInputs()) {
                take(NodeKind::tuple);
                pending.pop_back();
                return true;
            }
            // `()` and `(5,)`; a comma after a longer tuple's last part is a question still open (docs/DESIGN.md).
            if (!pending.empty() && pending.back().kind == Pending::Kind::paren && pending.back().commas < 2) {
                failTooFewParts(pending.back(), pending.back().commas == 1);
                return false;
            }
            break;
        default:
            break;
        }
        const std::optional<Group> prefix = prefixGroup(kind());
        if (!prefix) {
            std::vector<diagnostics::Help> help;
            if (kind() == lex::TokenKind::endOfLine && kindAt(current + 1) != lex::TokenKind::endOfFile &&
                !pending.empty() && pending.back().kind == Pending::Kind::binary) {
                help.push_back({.text = "to go on with the line below, indent that line"});
            }
            fail(diagnostics::Kind::expectedExpression, "expected an expression, such as a name or a number",
                 std::move(help));
            return false;
        }
        if (!pending.empty() && isOperator(pending.back()) && !prefixMayFollow(pending.back().group, *prefix)) {
            failBrackets(pending.back());
            return false;
        }
        pending.push_back({.kind = Pending::Kind::prefix, .group = *prefix, .token = here()});
        ++current;
    }
}

// A binary operator: those waiting that bind tighter are finished first, then it waits in turn.
bool Parser::parseBinary(Group group) {
    bool chained = false;
    while (!pending.empty() && isOperator(pending.back())) {
        const Order which = order(pending.back().group, group);
        if (which == Order::rightFirst) {
            break;
        }
        if (which == Order::ambiguous) {
            failBrackets(pending.back());
            return false;
        }
        if (which == Order::chain) {
            if (!comparisonsChain(tokens.tokens[pending.back().token].kind(), kind())) {
                failChain(pending.back());
                return false;
            }
            chained = true;
        }
        addTop();
        if (chained) {
            break;
        }
    }
    if (reportedInSecondValue(group)) {
        return false;
    }
    pending.push_back({.kind = Pending::Kind::binary, .group = group, .token = here(), .chained = chained});
    ++current;
    // A function's type may give a part of an input, `List[f64] -> look List[f64]`: the checker reads the words from
    // the tokens after the arrow. One too many is told where it stands, as any other.
    if (group == Group::convert && readingType) {
        takeReturnWords();
    }
    // A function's type may give a tuple, `f64 -> (f64, f64)`.
    const bool givesTuple = readingType && kind() == lex::TokenKind::leftParen;
    const bool secondWord =
        readingType && (kind() == lex::TokenKind::lookKeyword || kind() == lex::TokenKind::mutKeyword ||
                        kind() == lex::TokenKind::sliceKeyword);
    if (group == Group::convert && readingType && kind() == lex::TokenKind::keepKeyword) {
        failKeepInExpression();
        return false;
    }
    const bool givesNothing = readingType && kind() == lex::TokenKind::nothingKeyword;
    if (group == Group::convert && kind() != lex::TokenKind::name && !givesTuple && !secondWord && !givesNothing) {
        fail(diagnostics::Kind::expectedName, "expected a type after `->`, as in `x -> f64`");
        return false;
    }
    return true;
}

// `()` before the `->` of a function's type: no inputs, a tuple node with no parts.
bool Parser::endsNoInputs() const {
    return readingType && kindAt(current - 1) == lex::TokenKind::leftParen &&
           kindAt(current + 1) == lex::TokenKind::arrow;
}

// Right after the `->` of a function's type, or of its own first line.
bool Parser::afterArrow() const {
    return readingType && kindAt(current - 1) == lex::TokenKind::arrow;
}

// `nothing` anywhere but after such a `->` (docs/design/function-values.md).
void Parser::failNothing() {
    if (readingType && current == typeStart && kindAt(current + 1) == lex::TokenKind::arrow) {
        fail(diagnostics::Kind::misplacedNothing, "a function with no inputs has `()` before its `->`",
             {{.text = "write `()`, as in `f: () -> f64`"}});
        return;
    }
    fail(diagnostics::Kind::misplacedNothing,
         "`nothing` goes only right after a function's `->`, as in `f: f64 -> nothing`");
}

// A type, where a function's, `(f64, f64) -> f64`, may stand (docs/design/function-values.md).
bool Parser::parseType() {
    readingType = true;
    typeStart = current;
    typeIsFunctions = std::nullopt;
    const bool parsed = parseExpression();
    readingType = false;
    return parsed;
}

bool Parser::closeBracket() {
    if (!finishValue()) {
        return false;
    }
    finishNamedPart();
    const Pending& bracket = pending.back();
    const Pending::Kind opened = bracket.kind;
    if (isSquare(opened) != (kind() == lex::TokenKind::rightSquare)) {
        failUnclosed();
        return false;
    }
    if (opened == Pending::Kind::paren && bracket.named && bracket.commas == 0) {
        failTooFewParts(bracket, false);
        return false;
    }
    add(opened == Pending::Kind::call    ? NodeKind::call
        : opened == Pending::Kind::index ? NodeKind::index
        : opened == Pending::Kind::list  ? NodeKind::list
        : bracket.commas > 0             ? NodeKind::tuple
                                         : NodeKind::paren,
        here());
    pending.pop_back();
    ++current;
    return true;
}

// A comma ends one argument of a call, one part inside `[ ]`, one element of a list, or one part of a tuple.
bool Parser::nextArgument() {
    if (!finishValue()) {
        return false;
    }
    finishNamedPart();
    if (pending.back().kind == Pending::Kind::paren) {
        ++pending.back().commas;
    }
    ++current;
    return true;
}

// A name and `:=` or `:` at the start of a part in plain brackets: `low` in `(low := 2.0, high := 9.5)`, or in a
// tuple's type, `(low: f64, high: f64)`.
bool Parser::startsNamedPart() const {
    const lex::TokenKind after = kindAt(current + 1);
    return (after == lex::TokenKind::colonEqual || after == lex::TokenKind::colon) && !pending.empty() &&
           pending.back().kind == Pending::Kind::paren;
}

// A name and `=` at the start of a call's argument: `damping` in `simulate(1000, damping = 0.3)`.
bool Parser::startsNamedArgument() const {
    return kindAt(current + 1) == lex::TokenKind::equal && !pending.empty() &&
           pending.back().kind == Pending::Kind::call;
}

// Ends a named part's value or type, or a named argument's value, at its comma or `)`, if it was named.
void Parser::finishNamedPart() {
    if (pending.back().kind == Pending::Kind::namedArgument) {
        add(NodeKind::namedArgument, pending.back().token);
        pending.pop_back();
        return;
    }
    if (pending.back().kind == Pending::Kind::namedPart) {
        const bool typed = tokens.tokens[pending.back().token].kind() == lex::TokenKind::colon;
        add(typed ? NodeKind::typedPart : NodeKind::namedPart, pending.back().token);
        pending.pop_back();
    }
}

// `xs[` or `xs.remove(`: whether what `remove` is called on is a list, the checker tells.
bool Parser::holdsPosition(const Pending& bracket) const {
    if (bracket.kind != Pending::Kind::call) {
        return bracket.kind == Pending::Kind::index;
    }
    // `f(last)` may open the file, with no room for a dot before its name.
    if (bracket.token.value < 2) {
        return false;
    }
    const std::uint32_t name = bracket.token.value - 1;
    return kindAt(name) == lex::TokenKind::name && kindAt(name - 1) == lex::TokenKind::dot &&
           tokenText(lex::TokenIndex{.value = name}) == positionMethod;
}

// `.low` after a value: the part it names.
bool Parser::parseDotName() {
    ++current;
    if (kind() != lex::TokenKind::name) {
        fail(diagnostics::Kind::expectedName, "expected a part's name after `.`, as in `r.low`");
        return false;
    }
    take(NodeKind::dotName);
    return true;
}

// A tuple has two or more parts (docs/design/tuples.md): `()`, `(5,)` and `(low := 5)` aren't tuples.
void Parser::failTooFewParts(const Pending& paren, bool trailingComma) {
    if (!trailingComma && !paren.named) {
        failure =
            report(diagnostics::Kind::tooFewParts, paren.token, "`()` holds nothing; a tuple has two or more parts");
        return;
    }
    const bool typed = kindAt(paren.token.value + 2) == lex::TokenKind::colon;
    const char* help = trailingComma ? "take out the `,` for the value alone"
                       : typed       ? "take out the name for the type alone"
                                     : "take out the name for the value alone";
    failure = report(diagnostics::Kind::tooFewParts, paren.token, "a tuple has two or more parts, so this can't be one",
                     {{.text = help}});
}

// Finishes the operator on top of the stack: its operands are already in the tree.
void Parser::addTop() {
    const Pending& top = pending.back();
    NodeKind nodeKind = NodeKind::prefixOperator;
    if (top.kind == Pending::Kind::binary) {
        nodeKind = top.group == Group::convert   ? NodeKind::conversion
                   : top.group != Group::compare ? NodeKind::infixOperator
                   : top.chained                 ? NodeKind::chainedComparison
                                                 : NodeKind::comparison;
    }
    add(nodeKind, top.token);
    pending.pop_back();
}

// Finishes every operator down to the innermost open bracket or choice, or all of them outside both.
void Parser::addOperators() {
    while (!pending.empty() && isOperator(pending.back())) {
        addTop();
    }
}

bool Parser::insideBrackets() const {
    return std::ranges::any_of(pending, isBracket);
}

// `u[2 ..]`: a range's operator just before the `]` of an index.
bool Parser::leavesOutEnd() const {
    const lex::TokenKind before = kindAt(current - 1);
    const bool afterRange = before == lex::TokenKind::dotDot || before == lex::TokenKind::dotDotLess ||
                            before == lex::TokenKind::lessDotDot || before == lex::TokenKind::lessDotDotLess;
    const auto innermost = std::find_if(pending.rbegin(), pending.rend(), isBracket);
    return afterRange && innermost != pending.rend() && innermost->kind == Pending::Kind::index;
}

// An end left out of a window, on its range's token. Only `..` leaves one out: `u[2 ..<]` would stop before an end
// nobody wrote (docs/design/intervals.md).
bool Parser::takeOpenEnd(NodeKind nodeKind, lex::TokenIndex range, bool refused) {
    if (!refused) {
        add(nodeKind, range);
        return true;
    }
    if (!failure) {
        failure = report(diagnostics::Kind::sliceOpenEnd, range,
                         "an end left out of a slice goes with `..`, as in `u[2 ..]` and `u[.. 1]`",
                         {{.text = "write the end, or `..` to go all the way"}});
    }
    return false;
}

void Parser::failUnclosed() {
    const auto innermost = std::find_if(pending.rbegin(), pending.rend(), isBracket);
    const char* message = innermost->kind == Pending::Kind::call ? "expected `,` or `)` after the call's argument"
                          : isSquare(innermost->kind)            ? "expected `,` or `]` to go on or close the `[`"
                                                                 : "expected `)` to close the bracket";
    fail(diagnostics::Kind::expectedClosingBracket, message);
}

void Parser::failBrackets(const Pending& left) {
    const std::string_view leftText = lex::spelling(tokens.tokens[left.token].kind());
    const std::string_view rightText = lex::spelling(kind());
    if (left.group == Group::convert && left.kind == Pending::Kind::binary) {
        // The type is the token after the `->`, the parser having checked it is a name.
        const std::string_view type = tokenText(lex::TokenIndex{.value = left.token.value + 1});
        fail(diagnostics::Kind::bracketsNeeded, std::format("`{}` after `-> {}` needs brackets", rightText, type),
             {{.text = std::format("write `(a -> {}) {} b`", type, rightText)}});
        return;
    }
    if (left.group == Group::step && binaryGroup(kind()) == Group::step) {
        fail(diagnostics::Kind::bracketsNeeded, "a range takes one `by`",
             {{.text = "write one step, as in `0 .. 10 by 2`"}});
        return;
    }
    if (left.group == Group::range && binaryGroup(kind()) == Group::convert) {
        // Converting the interval's end is the reading that means something so far; converting a whole interval
        // is undecided.
        const std::string_view type =
            kindAt(current + 1) == lex::TokenKind::name ? tokenText(lex::TokenIndex{.value = current + 1}) : "f64";
        fail(diagnostics::Kind::bracketsNeeded, std::format("`{}` and `->` need brackets", leftText),
             {{.text = std::format("write `a {} (b -> {})` to convert its end", leftText, type)}});
        return;
    }
    const bool prefixAfter = prefixGroup(kind()) && !binaryGroup(kind());
    if (prefixAfter) {
        const std::string_view example = left.kind == Pending::Kind::prefix ? "`{0} ({1} a)`" : "`a {0} ({1} b)`";
        fail(diagnostics::Kind::bracketsNeeded, std::format("`{1}` after `{0}` needs brackets", leftText, rightText),
             {{.text = "write " + std::vformat(example, std::make_format_args(leftText, rightText))}});
        return;
    }
    const std::string message =
        std::format("`{0}` and `{1}` need brackets to show which comes first", leftText, rightText);
    std::string help;
    if (left.kind == Pending::Kind::prefix) {
        help = std::format("write `({0} a) {1} b` or `{0} (a {1} b)`", leftText, rightText);
        if (kind() == lex::TokenKind::equalEqual) {
            help += ", which is `a != b`";
        }
    } else {
        help = std::format("write `(a {0} b) {1} c` or `a {0} (b {1} c)`", leftText, rightText);
    }
    fail(diagnostics::Kind::bracketsNeeded, message, {{.text = std::move(help)}});
}

void Parser::failChain(const Pending& left) {
    const lex::TokenKind leftKind = tokens.tokens[left.token].kind();
    const std::string_view leftText = lex::spelling(leftKind);
    const std::string_view rightText = lex::spelling(kind());
    if (leftKind == lex::TokenKind::inKeyword || kind() == lex::TokenKind::inKeyword) {
        fail(diagnostics::Kind::mixedChain, "`in` doesn't chain",
             {{.text = std::format("write `(a {0} b) {1} c` or `a {0} b and b {1} c`", leftText, rightText)}});
        return;
    }
    std::vector<diagnostics::Help> help = {{.text = std::format("write `a {0} b and b {1} c`", leftText, rightText)}};
    if (leftKind == lex::TokenKind::notEqual || kind() == lex::TokenKind::notEqual) {
        fail(diagnostics::Kind::mixedChain, "`!=` doesn't chain", std::move(help));
    } else if (leftKind == lex::TokenKind::equalEqual || kind() == lex::TokenKind::equalEqual) {
        fail(diagnostics::Kind::mixedChain, std::format("`{}` and `{}` can't chain", leftText, rightText),
             std::move(help));
    } else {
        fail(diagnostics::Kind::mixedChain,
             std::format("`{}` and `{}` point opposite ways, so they can't chain", leftText, rightText),
             std::move(help));
    }
}

} // namespace parse
