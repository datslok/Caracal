#include "parse/parser.h"

#include <format>
#include <optional>
#include <string_view>

namespace parse {

namespace {

// `mut x := 3` or `x: mut i64 = 3`.
constexpr const char* mutOnVariable =
    "a variable can always change; `mut` goes before the element or field a name stands for, as in `p := mut ps[3]`";
constexpr const char* sliceBesideLook = "a list only looked at never changes size, so `look` needs no `slice`";

} // namespace

// The line's first token picks its kind: a keyword, a name followed by `:=`, `:`, `,` or a function's brackets, or
// what starts an unpacking.
bool Parser::parseStatement() {
    const lex::TokenKind afterNext = kindAt(current + 2);
    if (kindAt(current + 1) == lex::TokenKind::name &&
        (afterNext == lex::TokenKind::colon || afterNext == lex::TokenKind::colonEqual)) {
        // Rust's and Mojo's habit, `mut x := 3`.
        skipMisplacedMut(mutOnVariable);
    }
    statementStart = here();
    if (const std::optional<lex::TokenIndex> symbol = operatorDefined()) {
        return parseOperatorDefinition(*symbol);
    }
    if (failIfKeywordNamed()) {
        return false;
    }
    switch (kind()) {
    case lex::TokenKind::underscore: {
        const lex::TokenKind next = kindAt(current + 1);
        const bool unpacks = next == lex::TokenKind::comma || next == lex::TokenKind::colonEqual;
        return unpacks ? parseUnpacking() : parseExpressionLine();
    }
    case lex::TokenKind::leftParen:
        return startsUnpacking() ? parseUnpacking() : parseExpressionLine();
    case lex::TokenKind::ifKeyword:
        return startsChoice() ? parseExpressionLine() : parseIf();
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
    case lex::TokenKind::checkKeyword:
        fail(diagnostics::Kind::checkOutsideStruct, "`check` is a line in a struct, as in `check radius >= 0`");
        return false;
    case lex::TokenKind::name:
        break;
    default:
        return parseExpressionLine();
    }
    const lex::TokenKind next = kindAt(current + 1);
    if (next == lex::TokenKind::colonEqual) {
        switch (kindAt(current + 2)) {
        case lex::TokenKind::structKeyword:
            return parseStruct();
        case lex::TokenKind::interfaceKeyword:
            return parseInterface();
        default:
            return parseDefinition();
        }
    }
    if (next == lex::TokenKind::colon) {
        return parseTypedDefinition();
    }
    if (next == lex::TokenKind::comma) {
        return parseUnpacking();
    }
    if (startsStructWithBlanks()) {
        return parseStruct();
    }
    if (startsFunction()) {
        return parseFunction();
    }
    return startsPlace() && startsUnpacking() ? parseUnpacking() : parseExpressionLine();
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
    const bool ignored = kind() == lex::TokenKind::underscore;
    if (!ignored && kind() != lex::TokenKind::name) {
        fail(diagnostics::Kind::expectedName, "expected the loop's name after `for`, as in `for i in 1 .. n do`");
        return false;
    }
    take(ignored ? NodeKind::ignoredPart : NodeKind::bindingName);
    if (kind() != lex::TokenKind::inKeyword) {
        fail(diagnostics::Kind::expectedIn, "expected `in` after the loop's name, as in `for i in 1 .. n do`");
        return false;
    }
    ++current;
    if (kind() == lex::TokenKind::mutKeyword) {
        ++current;
    }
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

// `x := value`, or `p := mut ps[3]`, a look that changes (docs/design/memory.md).
bool Parser::parseDefinition(NodeKind nodeKind) {
    definedNames = {here()};
    take(NodeKind::bindingName);
    return parseDefined(nodeKind, nodeKind == NodeKind::definition);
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
    definedNames = {here()};
    ++current;
    fail(diagnostics::Kind::expectedEqual, "a const needs `:=` and its value, as in `const g := 9.81`");
    return false;
}

// `x: Type = value`, or `p: Type = mut ps[3]` (docs/design/plain-names.md).
bool Parser::parseTypedDefinition(NodeKind nodeKind) {
    definedNames = {here()};
    take(NodeKind::bindingName);
    const lex::TokenIndex colon = here();
    ++current;
    skipMisplacedMut(mutOnVariable);
    const bool isConst = nodeKind == NodeKind::typedConstDefinition;
    takeSliceOfName(isConst);
    takeLookOfName(isConst);
    if (!parseType()) {
        return false;
    }
    add(NodeKind::typeAnnotation, colon);
    if (kind() != lex::TokenKind::equal) {
        fail(diagnostics::Kind::expectedEqual, "expected `=` and a value after the type, as in `speed: f32 = 5.5`");
        return false;
    }
    return parseDefined(nodeKind, nodeKind == NodeKind::typedDefinition);
}

// `part: slice List[f64] = mut xs[1 ..]`: the checker reads it from the token after the colon. Before a function's type
// it goes nowhere, as `parseType` tells.
void Parser::takeSliceOfName(bool isConst) {
    if (kind() != lex::TokenKind::sliceKeyword || isFunctionType(current + 1)) {
        return;
    }
    const lex::TokenKind next = kindAt(current + 1);
    if (next == lex::TokenKind::lookKeyword) {
        skipMisplaced(diagnostics::Kind::misplacedSlice, sliceBesideLook);
        return;
    }
    if (next != lex::TokenKind::name && next != lex::TokenKind::mutKeyword) {
        return;
    }
    if (isConst) {
        skipMisplaced(diagnostics::Kind::misplacedSlice, "a const is never a slice, so its type needs no `slice`");
        return;
    }
    ++current;
    skipMisplacedMut(mutOnVariable);
}

// `row: look List[f64] = grid[0]`, read by the checker as `slice` is. A tuple may hold a list too, so a bracket may
// follow.
void Parser::takeLookOfName(bool isConst) {
    if (kind() != lex::TokenKind::lookKeyword || isFunctionType(current + 1)) {
        return;
    }
    const lex::TokenKind next = kindAt(current + 1);
    if (next != lex::TokenKind::name && next != lex::TokenKind::leftParen && next != lex::TokenKind::mutKeyword &&
        next != lex::TokenKind::sliceKeyword && next != lex::TokenKind::thisTypeKeyword) {
        return;
    }
    if (isConst) {
        skipMisplaced(diagnostics::Kind::misplacedLook, "a const has a value of its own, so its type needs no `look`");
        return;
    }
    ++current;
    skipMisplacedMut(mutOnVariable);
    if (kind() == lex::TokenKind::sliceKeyword) {
        skipMisplaced(diagnostics::Kind::misplacedSlice, sliceBesideLook);
    }
}

// From the `:=` or `=` on: the value, with a `mut` before it or before each side of an `if`, where the name may be a
// look that changes. The checker reads the `mut` from its token.
bool Parser::parseDefined(NodeKind nodeKind, bool mayLook) {
    const lex::TokenIndex define = here();
    ++current;
    const bool isLook = mayLook && kind() == lex::TokenKind::mutKeyword;
    if (isLook) {
        ++current;
    }
    sidesTakeMut = mayLook && !isLook;
    const bool isRead = isLook ? parseExpression() : parseValue();
    sidesTakeMut = false;
    if (!isRead) {
        return false;
    }
    add(nodeKind, define);
    return endLine();
}

// The token after the line's first name and its `[ ]`, if it has one; the line's end if that never closes.
std::uint32_t Parser::afterBlanks() const {
    std::uint32_t index = current + 1;
    if (kindAt(index) != lex::TokenKind::leftSquare) {
        return index;
    }
    while (kindAt(index) != lex::TokenKind::rightSquare) {
        if (kindAt(index) == lex::TokenKind::endOfLine || kindAt(index) == lex::TokenKind::endOfFile) {
            return index;
        }
        ++index;
    }
    return index + 1;
}

// Whether the line is `Pair[T] := struct`.
bool Parser::startsStructWithBlanks() const {
    const std::uint32_t index = afterBlanks();
    return kindAt(index) == lex::TokenKind::colonEqual && kindAt(index + 1) == lex::TokenKind::structKeyword;
}

// Whether a line starting `name(` or `name[T](` defines a function: its brackets are followed by `->`, `where` or `:=`.
// Looking ahead costs one more pass over the brackets, once per line, so parsing still grows with the tokens.
bool Parser::startsFunction() const {
    std::uint32_t index = afterBlanks();
    if (kindAt(index) != lex::TokenKind::leftParen) {
        return false;
    }
    int depth = 0;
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
            return after == lex::TokenKind::arrow || after == lex::TokenKind::whereKeyword ||
                   after == lex::TokenKind::colonEqual;
        }
    }
}

// A line that may not be a body on its header's line: another header.
bool Parser::startsHeader() const {
    switch (kind()) {
    case lex::TokenKind::ifKeyword:
        return !startsChoice();
    case lex::TokenKind::elifKeyword:
    case lex::TokenKind::elseKeyword:
    case lex::TokenKind::whileKeyword:
    case lex::TokenKind::forKeyword:
        return true;
    case lex::TokenKind::name:
        return startsFunction();
    default:
        return operatorDefined().has_value();
    }
}

// Whether the rest of the line changes something, with `=` or `+=` and the like, rather than giving a value. An `=`
// inside brackets names an argument, `g(x = 1)`, and changes nothing.
bool Parser::changesSomething() const {
    int depth = 0;
    for (std::uint32_t index = current;; ++index) {
        const lex::TokenKind token = kindAt(index);
        if (token == lex::TokenKind::endOfLine || token == lex::TokenKind::endOfFile) {
            return false;
        }
        if (token == lex::TokenKind::leftParen || token == lex::TokenKind::leftSquare) {
            ++depth;
        } else if (token == lex::TokenKind::rightParen || token == lex::TokenKind::rightSquare) {
            --depth;
        } else if (depth <= 0 && isAssignment(token)) {
            return true;
        }
    }
}

// Whether a line starting `(` or with a place unpacks, `(a, b), c := t` or `xs[0], c = t`: a comma outside every
// bracket before a `:=`, `=` or `+=` outside them; or brackets round all the names, `(x, _) := pair`, which are
// reported. Read once a line at most, so parsing still grows with the tokens.
bool Parser::startsUnpacking() const {
    if (namesInBrackets()) {
        return true;
    }
    int depth = 0;
    bool comma = false;
    for (std::uint32_t index = current;; ++index) {
        switch (kindAt(index)) {
        case lex::TokenKind::leftParen:
        case lex::TokenKind::leftSquare:
            ++depth;
            break;
        case lex::TokenKind::rightParen:
        case lex::TokenKind::rightSquare:
            --depth;
            break;
        case lex::TokenKind::comma:
            comma = comma || depth == 0;
            break;
        case lex::TokenKind::endOfLine:
        case lex::TokenKind::endOfFile:
            return false;
        default:
            if (depth == 0 && (kindAt(index) == lex::TokenKind::colonEqual || isAssignment(kindAt(index)))) {
                return comma;
            }
            break;
        }
    }
}

// Whether the line's first token is a `(` whose `)` comes right before a `:=`, as in `(x, _) := pair`.
bool Parser::namesInBrackets() const {
    if (kind() != lex::TokenKind::leftParen) {
        return false;
    }
    int depth = 0;
    for (std::uint32_t index = current;; ++index) {
        const lex::TokenKind token = kindAt(index);
        if (token == lex::TokenKind::leftParen || token == lex::TokenKind::leftSquare) {
            ++depth;
        } else if (token == lex::TokenKind::rightParen || token == lex::TokenKind::rightSquare) {
            --depth;
        } else if (token == lex::TokenKind::endOfLine || token == lex::TokenKind::endOfFile) {
            return false;
        }
        if (depth == 0) {
            return kindAt(index + 1) == lex::TokenKind::colonEqual;
        }
    }
}

// `a, b := pair`, `x, (y, _) := t`: names, `_` and brackets of them, split by commas, then `:=` and the value; before
// `=`, elements, fields and parts too.
bool Parser::parseUnpacking() {
    const std::size_t firstNode = tree.size();
    firstPlace.reset();
    add(NodeKind::unpackStart, here());
    if (namesInBrackets()) {
        return parseNamesInBrackets(firstNode);
    }
    if (!parseUnpackParts(false)) {
        return false;
    }
    return parseUnpackedValue(firstNode);
}

// `(x, _) := pair`: names go bare, without brackets round them all (the user's choice, docs/design/tuples.md).
// Reported, with a sure fix taking them out, and read as if they weren't there.
bool Parser::parseNamesInBrackets(std::size_t firstNode) {
    const lex::TokenIndex open = here();
    ++current;
    if (!parseUnpackParts(false)) {
        return false;
    }
    if (kind() != lex::TokenKind::rightParen) {
        fail(diagnostics::Kind::expectedClosingBracket, "expected `,` or `)` after a name");
        return false;
    }
    const lex::TokenIndex close = here();
    ++current;
    report(diagnostics::Kind::namesInBrackets, open, "unpacking's names go without brackets round them all",
           {{.text = "take out the brackets",
             .fix = diagnostics::Fix{
                 .sureness = diagnostics::Sureness::sure,
                 .edits = {{.span = tokenSpan(open), .text = ""}, {.span = tokenSpan(close), .text = ""}}}}});
    return parseUnpackedValue(firstNode);
}

// After the names: `:=` defining them or `=` changing them, then the value, or two or more values without brackets
// (the user's rules, docs/design/tuples.md).
bool Parser::parseUnpackedValue(std::size_t firstNode) {
    const bool changes = isAssignment(kind());
    if (changes) {
        // The names already exist, so a failed line defines none of them.
        definedNames.clear();
    }
    if (changes && kind() != lex::TokenKind::equal) {
        fail(diagnostics::Kind::expectedEqual, "several variables change at once only with `=`, as in `a, b = b, a`");
        return false;
    }
    if (!changes && kind() != lex::TokenKind::colonEqual) {
        fail(diagnostics::Kind::expectedEqual, "expected `:=` and a value after the names, as in `a, b := pair`");
        return false;
    }
    if (!changes && firstPlace) {
        failure = report(diagnostics::Kind::expectedName, *firstPlace,
                         "`:=` defines new names, and this isn't one; `=` changes what already exists");
        return false;
    }
    if (changes) {
        namesChange(firstNode);
    }
    const lex::TokenIndex sign = here();
    ++current;
    if (commaOutsideBrackets()) {
        add(NodeKind::valuesStart, here());
        if (!parseValues()) {
            return false;
        }
    } else if (!parseExpression()) {
        return false;
    }
    add(changes ? NodeKind::severalChanged : NodeKind::unpacking, sign);
    return endLine();
}

// The names were read before the `=` showed that they change variables rather than define them.
void Parser::namesChange(std::size_t firstNode) {
    for (std::size_t index = firstNode; index < tree.size(); ++index) {
        Node& node = tree[NodeIndex{.value = static_cast<std::uint32_t>(index)}];
        if (node.kind == NodeKind::bindingName) {
            node.kind = NodeKind::targetName;
        }
    }
}

// One name's value. Values split by commas outside brackets are reported, as only brackets make a tuple (the user's
// rule, docs/design/tuples.md), and read as the tuple they would make.
bool Parser::parseValue() {
    if (!commaOutsideBrackets()) {
        return parseExpression();
    }
    const lex::TokenIndex first = here();
    add(NodeKind::parenStart, first);
    if (!parseValues()) {
        return false;
    }
    const lex::TokenIndex last = {.value = current - 1};
    add(NodeKind::tuple, last);
    reportTupleNeedsBrackets(first, last);
    return true;
}

// Values split by commas outside brackets: `b, a + b`.
bool Parser::parseValues() {
    while (parseExpression()) {
        if (kind() != lex::TokenKind::comma) {
            return true;
        }
        ++current;
    }
    return false;
}

// "brackets make a tuple: `r := (1, 2)`", the statement written with them, and the sure fix adding them.
void Parser::reportTupleNeedsBrackets(lex::TokenIndex first, lex::TokenIndex last) {
    const std::string_view text = files.text(tokens.file);
    const std::uint32_t lineStart = tokens.tokens[statementStart].offset();
    const std::uint32_t valuesStart = tokens.tokens[first].offset();
    const std::uint32_t valuesEnd = tokens.tokens[last].offset() + tokens.lengths[last];
    const std::string written = std::string(text.substr(lineStart, valuesStart - lineStart)) + "(" +
                                std::string(text.substr(valuesStart, valuesEnd - valuesStart)) + ")";
    const base::Span open = {.start = tokenSpan(first).start, .length = 0};
    const base::Span close = {.start = files.position(tokens.file, valuesEnd), .length = 0};
    report(diagnostics::Kind::tupleNeedsBrackets, first, "brackets make a tuple: `" + written + "`",
           {{.text = "add the brackets",
             .fix = diagnostics::Fix{.sureness = diagnostics::Sureness::sure,
                                     .edits = {{.span = open, .text = "("}, {.span = close, .text = ")"}}}}});
}

// Whether a comma outside every bracket comes before the line's end. One look along the rest of the line, once per
// value, so parsing still grows with the tokens.
bool Parser::commaOutsideBrackets() const {
    int depth = 0;
    for (std::uint32_t index = current;; ++index) {
        switch (kindAt(index)) {
        case lex::TokenKind::leftParen:
        case lex::TokenKind::leftSquare:
        case lex::TokenKind::leftCurly:
            ++depth;
            break;
        case lex::TokenKind::rightParen:
        case lex::TokenKind::rightSquare:
        case lex::TokenKind::rightCurly:
            --depth;
            break;
        case lex::TokenKind::comma:
            if (depth == 0) {
                return true;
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

// Two or more parts split by commas, as a tuple has (docs/design/tuples.md).
bool Parser::parseUnpackParts(bool inBrackets) {
    const lex::TokenIndex first = here();
    std::uint32_t count = 0;
    while (true) {
        if (!parseUnpackPart()) {
            return false;
        }
        ++count;
        if (kind() != lex::TokenKind::comma) {
            break;
        }
        ++current;
    }
    if (inBrackets && kind() != lex::TokenKind::rightParen) {
        fail(diagnostics::Kind::expectedClosingBracket, "expected `,` or `)` after a name");
        return false;
    }
    if (count >= 2) {
        return true;
    }
    failure = report(diagnostics::Kind::tooFewParts, first,
                     inBrackets ? "brackets here hold two or more names split by commas, as in `(b, c)`"
                                : "`_` alone keeps nothing; unpacking takes two or more names, as in `a, _ := pair`");
    return false;
}

// Whether a name goes on to something in it: `xs[`, `ball.`, or a call's value, which can't change, as the checker
// says.
bool Parser::startsPlace() const {
    const lex::TokenKind next = kindAt(current + 1);
    return next == lex::TokenKind::leftSquare || next == lex::TokenKind::dot || next == lex::TokenKind::leftParen;
}

// `xs[i]`, `ball.x` or `r[0]` among the names, for an `=` to change.
bool Parser::parsePlace() {
    firstPlace = firstPlace.value_or(here());
    if (!parseExpression()) {
        return false;
    }
    add(NodeKind::targetPlace, {.value = current - 1});
    return true;
}

// A name or a place, `_`, or brackets holding more of them.
bool Parser::parseUnpackPart() {
    switch (kind()) {
    case lex::TokenKind::name:
        if (startsPlace()) {
            return parsePlace();
        }
        definedNames.push_back(here());
        take(NodeKind::bindingName);
        return true;
    case lex::TokenKind::underscore:
        take(NodeKind::ignoredPart);
        return true;
    case lex::TokenKind::leftParen:
        take(NodeKind::parenStart);
        if (!parseUnpackParts(true)) {
            return false;
        }
        take(NodeKind::unpackGroup);
        return true;
    default:
        fail(diagnostics::Kind::expectedName, "expected a name, `_` or brackets of them, as in `a, (b, _) := pair`");
        return false;
    }
}

// `name(parameters) -> Type :=` then a value on the line, an instruction on the line (a block of that one line,
// giving nothing), or a block below it.
bool Parser::parseFunction() {
    definedNames = {here()};
    return parseParameters() && parseFunctionBody();
}

// The function's name and its parameters in brackets.
bool Parser::parseParameters() {
    take(NodeKind::functionStart);
    if (!parseBlanksAfterName()) {
        return false;
    }
    take(NodeKind::parametersStart);
    std::optional<lex::TokenIndex> firstDefault;
    while (kind() != lex::TokenKind::rightParen) {
        if (!parseParameter(firstDefault)) {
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
    return true;
}

// `[T: Adds, U]` after a function's or a struct's name, if it is there.
bool Parser::parseBlanksAfterName() {
    if (kind() != lex::TokenKind::leftSquare) {
        return true;
    }
    take(NodeKind::blanksStart);
    if (!parseBlanks()) {
        return false;
    }
    if (kind() != lex::TokenKind::rightSquare) {
        fail(diagnostics::Kind::expectedClosingBracket, "expected `,` or `]` after a blank, as in `[T: Adds, U]`");
        return false;
    }
    take(NodeKind::blanks);
    return true;
}

// `T: Adds, U`, in a function's `[ ]` or after its `where`: each blank, and the interface it fits if any.
bool Parser::parseBlanks() {
    while (true) {
        if (kind() != lex::TokenKind::name) {
            fail(diagnostics::Kind::expectedName, "expected a blank's name, as in `[T]` or `[T: Adds]`");
            return false;
        }
        take(NodeKind::blank);
        if (kind() == lex::TokenKind::colon) {
            ++current;
            if (kind() != lex::TokenKind::name) {
                fail(diagnostics::Kind::expectedName, "expected an interface's name, as in `T: Adds`");
                return false;
            }
            take(NodeKind::condition);
        }
        if (kind() != lex::TokenKind::comma) {
            return true;
        }
        ++current;
    }
}

// `where T: Adds, U: HasArea`, after the return type.
bool Parser::parseWhere() {
    take(NodeKind::whereStart);
    if (!parseBlanks()) {
        return false;
    }
    add(NodeKind::whereConditions, {.value = current - 1});
    return true;
}

// `-> Type`, at its arrow, with what the caller may do before the type.
bool Parser::parseReturnType() {
    const lex::TokenIndex arrow = here();
    ++current;
    const NodeKind given = takeReturnWords();
    if (!parseType()) {
        return false;
    }
    add(given, arrow);
    return true;
}

// `look`, `mut` or `mut slice` after the arrow (docs/design/given-back-to-change.md).
NodeKind Parser::takeReturnWords() {
    if (kind() == lex::TokenKind::lookKeyword) {
        ++current;
        if (kind() == lex::TokenKind::sliceKeyword) {
            skipMisplaced(diagnostics::Kind::misplacedSlice, sliceBesideLook);
        }
        return NodeKind::lookReturnType;
    }
    const bool lacksMut = kind() == lex::TokenKind::sliceKeyword;
    if (!lacksMut && kind() != lex::TokenKind::mutKeyword) {
        return NodeKind::returnType;
    }
    if (lacksMut) {
        reportSliceBeforeMut();
    }
    current += lacksMut && kindAt(current + 1) == lex::TokenKind::mutKeyword ? 2 : 1;
    if (kind() == lex::TokenKind::sliceKeyword) {
        ++current;
        return NodeKind::sliceReturnType;
    }
    return lacksMut ? NodeKind::sliceReturnType : NodeKind::mutReturnType;
}

// `-> slice List[f64]` or `-> slice mut List[f64]`, read as `-> mut slice List[f64]`.
void Parser::reportSliceBeforeMut() {
    const base::Span word = tokenSpan(here());
    const base::Span next = tokenSpan({.value = current + 1});
    const bool isSwapped = kindAt(current + 1) == lex::TokenKind::mutKeyword;
    const base::Span words =
        isSwapped ? base::Span{.start = word.start, .length = next.start.value + next.length - word.start.value} : word;
    report(diagnostics::Kind::misplacedSlice, here(),
           isSwapped ? "`slice` goes after `mut`"
                     : "a slice given back is one to change, so `slice` goes after `mut`; to only look at, say `look`",
           {{.text = "write `mut slice`",
             .fix = diagnostics::Fix{.sureness = isSwapped ? diagnostics::Sureness::sure : diagnostics::Sureness::maybe,
                                     .edits = {{.span = words, .text = "mut slice"}}}}});
}

// After the parameters, or an operator's sides: `-> Type` and `where` if written, `:=` and the body.
bool Parser::parseFunctionBody() {
    const bool returnWritten = kind() == lex::TokenKind::arrow;
    if (returnWritten && !parseReturnType()) {
        return false;
    }
    if (kind() == lex::TokenKind::whereKeyword) {
        if (!parseWhere()) {
            return false;
        }
        if (kind() != lex::TokenKind::colonEqual) {
            fail(diagnostics::Kind::expectedEqual, "expected `:=` after the conditions, then the function's body");
            return false;
        }
    }
    if (kind() != lex::TokenKind::colonEqual) {
        fail(diagnostics::Kind::expectedEqual, returnWritten
                                                   ? "expected `:=` after the return type, then the function's body"
                                                   : "expected `:=`, then what the operator gives");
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

void Parser::skipMisplacedMut(const char* message) {
    if (kind() == lex::TokenKind::mutKeyword) {
        skipMisplaced(diagnostics::Kind::misplacedMut, message);
    }
}

// A keyword where none goes: told, then read as if it weren't there, so the fix is sure.
void Parser::skipMisplaced(diagnostics::Kind problem, const char* message) {
    const base::Span word = tokenSpan(here());
    const base::Span next = tokenSpan({.value = current + 1});
    const base::Span upToNext = {.start = word.start, .length = next.start.value - word.start.value};
    report(problem, here(), message,
           {{.text = std::format("take out the `{}`", lex::spelling(kind())),
             .fix = diagnostics::Fix{.sureness = diagnostics::Sureness::sure,
                                     .edits = {{.span = upToNext, .text = ""}}}}});
    ++current;
}

// The token after the bracket opened at `index` closes, or the line's end.
std::uint32_t Parser::afterBrackets(std::uint32_t index) const {
    int depth = 0;
    for (;; ++index) {
        const lex::TokenKind token = kindAt(index);
        if (token == lex::TokenKind::endOfLine || token == lex::TokenKind::endOfFile) {
            return index;
        }
        depth += token == lex::TokenKind::leftParen ? 1 : token == lex::TokenKind::rightParen ? -1 : 0;
        if (depth == 0) {
            return index + 1;
        }
    }
}

// The token after `[T: Adds, U]` at `index`, or `index` if none starts there.
std::uint32_t Parser::afterBlanks(std::uint32_t index) const {
    if (kindAt(index) != lex::TokenKind::leftSquare) {
        return index;
    }
    std::uint32_t after = index + 1;
    while (kindAt(after) != lex::TokenKind::rightSquare && kindAt(after) != lex::TokenKind::endOfLine &&
           kindAt(after) != lex::TokenKind::endOfFile) {
        ++after;
    }
    return kindAt(after) == lex::TokenKind::rightSquare ? after + 1 : index;
}

/*
 * The operator a line defines, `(v: Vec2) * (k: f64) := ...` or `-(v: Vec2) := ...`, its blanks first or not,
 * `[T](a: Pair[T]) + ...`: its brackets end at a `:=`, a
 * return type between them or not; or its first side is written `(v: ...)`, as no value is. One look along a line that
 * starts with a bracket or a sign, so parsing still grows with the tokens.
 */
std::optional<lex::TokenIndex> Parser::operatorDefined() const {
    const std::uint32_t start = afterBlanks(current);
    const bool isPrefix = prefixGroup(kindAt(start)).has_value();
    const std::uint32_t first = isPrefix ? start + 1 : start;
    if (kindAt(first) != lex::TokenKind::leftParen) {
        return std::nullopt;
    }
    const std::uint32_t symbol = isPrefix ? start : afterBrackets(first);
    const lex::TokenKind symbolKind = kindAt(symbol);
    if (!isPrefix && !binaryGroup(symbolKind) && symbolKind != lex::TokenKind::at &&
        (symbolKind == lex::TokenKind::equal || !isAssignment(symbolKind))) {
        return std::nullopt;
    }
    const std::uint32_t name = first + (isParameterWord(kindAt(first + 1)) ? 2 : 1);
    if (kindAt(name) == lex::TokenKind::name && kindAt(name + 1) == lex::TokenKind::colon) {
        return lex::TokenIndex{.value = symbol};
    }
    const std::uint32_t second = isPrefix ? first : symbol + 1;
    if (kindAt(second) != lex::TokenKind::leftParen) {
        return std::nullopt;
    }
    std::uint32_t after = afterBrackets(second);
    if (kindAt(after) == lex::TokenKind::arrow) {
        while (kindAt(after) != lex::TokenKind::colonEqual && kindAt(after) != lex::TokenKind::endOfLine &&
               kindAt(after) != lex::TokenKind::endOfFile) {
            ++after;
        }
    }
    return kindAt(after) == lex::TokenKind::colonEqual ? std::optional(lex::TokenIndex{.value = symbol}) : std::nullopt;
}

// An operator's definition, read as a function whose parameters are its sides (docs/design/structs.md).
bool Parser::parseOperatorDefinition(lex::TokenIndex symbol) {
    return parseOperatorSides(symbol) && parseFunctionBody();
}

bool Parser::parseOperatorSides(lex::TokenIndex symbol) {
    const bool isPrefix = symbol.value == afterBlanks(current);
    if (failUndefinable(symbol, isPrefix)) {
        return false;
    }
    add(NodeKind::functionStart, here());
    if (!parseBlanksAfterName()) {
        return false;
    }
    add(NodeKind::parametersStart, symbol);
    if (!isPrefix && !parseOperatorSide()) {
        return false;
    }
    current = symbol.value + 1;
    if (!parseOperatorSide()) {
        return false;
    }
    add(NodeKind::parameters, {.value = current - 1});
    return true;
}

// Which operators can be defined, and why another can't.
bool Parser::failUndefinable(lex::TokenIndex symbol, bool isPrefix) {
    const lex::TokenKind symbolKind = tokens.tokens[symbol].kind();
    const std::string text(lex::spelling(symbolKind));
    std::string message;
    diagnostics::Kind messageKind = diagnostics::Kind::operatorDefinition;
    switch (symbolKind) {
    case lex::TokenKind::minus:
        return false;
    case lex::TokenKind::plus:
    case lex::TokenKind::star:
    case lex::TokenKind::slash:
    case lex::TokenKind::slashSlash:
    case lex::TokenKind::percent:
    case lex::TokenKind::caret:
    case lex::TokenKind::equalEqual:
    case lex::TokenKind::less:
    case lex::TokenKind::lessEqual:
        if (!isPrefix) {
            return false;
        }
        message = "only `-` can be defined before one value";
        break;
    case lex::TokenKind::notEqual:
        message = "`!=` is always the opposite of `==`, so define `==`";
        break;
    case lex::TokenKind::greater:
        message = "`a > b` is always `b < a`, so define `<`";
        break;
    case lex::TokenKind::greaterEqual:
        message = "`a >= b` is always `b <= a`, which comes from `<`, so define `<`";
        break;
    case lex::TokenKind::at:
        messageKind = diagnostics::Kind::notBuiltYet;
        message = "defining `" + text + "` isn't built yet";
        break;
    default:
        message = isAssignment(symbolKind) ? std::format("`a {0} b` is always `a = a {1} b`, so define `{1}`", text,
                                                         std::string_view(text).substr(0, text.size() - 1))
                                           : std::format("`{}` can't be defined; `+ - * / // % ^ == < <=` can", text);
        break;
    }
    failure = report(messageKind, symbol, std::move(message));
    return true;
}

// `(v: Vec2)`: one side of an operator's definition.
bool Parser::parseOperatorSide() {
    const std::uint32_t nameAt = current + (isParameterWord(kindAt(current + 1)) ? 2 : 1);
    const bool named = kind() == lex::TokenKind::leftParen && kindAt(nameAt) == lex::TokenKind::name &&
                       kindAt(nameAt + 1) == lex::TokenKind::colon;
    const std::string message = "each side of an operator's definition is a name and its type, as in `(v: Vec2)`";
    if (!named) {
        fail(diagnostics::Kind::operatorDefinition, message);
        return false;
    }
    ++current;
    skipWordOfOperatorSide();
    take(NodeKind::bindingName);
    const lex::TokenIndex colon = here();
    ++current;
    skipWordOfOperatorSide();
    if (!parseExpression()) {
        return false;
    }
    add(NodeKind::typeAnnotation, colon);
    add(NodeKind::typedParameter, colon);
    if (kind() != lex::TokenKind::rightParen) {
        fail(diagnostics::Kind::operatorDefinition, message);
        return false;
    }
    ++current;
    return true;
}

// `x`, `x: Type`, `x = default` or `x: Type = default`, with `mut` before it for one the function may change, or
// `keep` for one it keeps (docs/design/parameters.md). A parameter without a default never follows one with a default
// (docs/design/functions.md); `firstDefault` is the first one's name.
bool Parser::parseParameter(std::optional<lex::TokenIndex>& firstDefault) {
    // Not a struct's field, whose line starts here.
    const lex::TokenKind before = kindAt(current - 1);
    const bool isInput = before == lex::TokenKind::leftParen || before == lex::TokenKind::comma;
    ParameterWords words = takeWordsBeforeName();
    if (words.mut) {
        takeSliceBeforeName();
    }
    if (kind() != lex::TokenKind::name) {
        fail(diagnostics::Kind::expectedName, "expected a parameter's name, as in `x` or `x: f64`");
        return false;
    }
    const lex::TokenIndex name = here();
    take(NodeKind::bindingName);
    bool typed = kind() == lex::TokenKind::colon;
    if (typed) {
        const lex::TokenIndex colon = here();
        ++current;
        if (isParameterWord(kind())) {
            takeWordsAfterColon(words, name);
            typed = kind() != lex::TokenKind::comma && kind() != lex::TokenKind::rightParen &&
                    kind() != lex::TokenKind::equal;
        }
        if (kind() == lex::TokenKind::lookKeyword && kindAt(current + 1) == lex::TokenKind::name &&
            !inside(Opened::structBlock)) {
            skipMisplaced(
                diagnostics::Kind::misplacedLook,
                "a function only looks at what it is given unless it says `mut`, so a parameter needs no " "`look`");
        }
        const lex::TokenKind next = kindAt(current + 1);
        if (isInput && kind() == lex::TokenKind::sliceKeyword &&
            (next == lex::TokenKind::name || next == lex::TokenKind::thisTypeKeyword)) {
            takeSliceBeforeType(words, name);
        }
        if (typed && !parseType()) {
            return false;
        }
        if (typed) {
            add(NodeKind::typeAnnotation, colon);
        }
    }
    if (words.keep && words.mut) {
        reportKeptNeedsNoMut(*words.mut);
    }
    if (kind() == lex::TokenKind::equal) {
        const lex::TokenIndex equal = here();
        if (words.mut && !words.keep) {
            report(diagnostics::Kind::mutWithDefault, equal,
                   std::format("`{}` is `mut`, so it can't have a default: the function changes the caller's variable",
                               tokenText(name)));
        }
        ++current;
        if (!parseExpression()) {
            return false;
        }
        add(typed ? NodeKind::typedDefaultedParameter : NodeKind::defaultedParameter, equal);
        firstDefault = firstDefault.value_or(name);
        return true;
    }
    add(typed ? NodeKind::typedParameter : NodeKind::parameter,
        typed ? lex::TokenIndex{.value = name.value + 1} : name);
    if (firstDefault) {
        const std::string_view without = tokenText(name);
        const std::string_view with = tokenText(*firstDefault);
        report(diagnostics::Kind::defaultsLast, name,
               std::format("`{}` has no default but follows `{}`, which has one", without, with),
               {{.text = std::format("move `{}` before `{}`, or give it a default", without, with)}});
    }
    return true;
}

// `Vec2 := struct` or `Pair[T] := struct`, then its fields and methods on the lines below, indented
// (docs/design/structs.md).
bool Parser::parseStruct() {
    return openMembers(NodeKind::structStart, Opened::structBlock,
                       "a struct's fields go on the lines below, indented, each as in `x: f64`",
                       "has no fields; they go on the lines below, indented, each as in `x: f64`");
}

// `HasArea := interface`, then what it asks for on the lines below, indented (docs/design/interfaces.md).
bool Parser::parseInterface() {
    return openMembers(NodeKind::interfaceStart, Opened::interfaceBlock,
                       "what an interface asks for goes on the lines below, indented, each as in `area(self) -> f64`",
                       "asks for nothing; its methods go on the lines below, indented, each as in `area(self) -> f64`");
}

// A struct's or an interface's first line, at its name. `lines` says where its members go, `has` that it has none.
bool Parser::openMembers(NodeKind start, Opened block, const std::string& lines, const std::string& has) {
    const lex::TokenIndex name = here();
    definedNames = {name};
    take(start);
    if (!parseBlanksAfterName()) {
        return false;
    }
    const lex::TokenIndex define = here();
    current += 2;
    if (kind() == lex::TokenKind::colon) {
        // Python's habit, `class Vec2:`; taken as written without it, so the fix is sure.
        report(diagnostics::Kind::expectedEndOfLine, here(),
               std::format("`{}` takes no `:` after it", lex::spelling(kindAt(current - 1))),
               {{.text = "take out the `:`",
                 .fix = diagnostics::Fix{.sureness = diagnostics::Sureness::sure,
                                         .edits = {{.span = tokenSpan(here()), .text = ""}}}}});
        ++current;
    }
    if (kind() != lex::TokenKind::endOfLine) {
        fail(diagnostics::Kind::expectedEndOfLine, lines);
        return false;
    }
    ++current;
    if (kind() == lex::TokenKind::blockStart) {
        take(NodeKind::blockStart);
        opens.push_back({.kind = block, .token = define});
        return true;
    }
    const diagnostics::Reported receipt =
        report(diagnostics::Kind::expectedBlock, name, std::format("`{}` {}", tokenText(name), has));
    addError(NodeKind::blockStart, here(), receipt);
    addError(NodeKind::errorStatement, here(), receipt);
    addError(NodeKind::block, here(), receipt);
    finishOpened({.kind = block, .token = define});
    return true;
}

// `implements HasArea, Drawable`, one line of a struct; in one with a blank, `where T: Adds` may end it.
bool Parser::parseImplements() {
    take(NodeKind::implementsStart);
    while (true) {
        if (kind() != lex::TokenKind::name) {
            fail(diagnostics::Kind::expectedName, "expected an interface's name, as in `implements HasArea`");
            return false;
        }
        take(NodeKind::name);
        if (kind() != lex::TokenKind::comma) {
            break;
        }
        ++current;
    }
    if (kind() == lex::TokenKind::whereKeyword && !parseWhere()) {
        return false;
    }
    add(NodeKind::implementsLine, {.value = current - 1});
    return endLine();
}

// `check low <= high`, a struct's line (docs/design/checks.md). Its message, after a comma, waits for text.
bool Parser::parseCheck() {
    const lex::TokenIndex keyword = here();
    ++current;
    if (!parseExpression()) {
        return false;
    }
    if (kind() == lex::TokenKind::comma) {
        fail(diagnostics::Kind::notBuiltYet, "a check's message isn't built yet; it comes with text");
        return false;
    }
    add(NodeKind::checkLine, keyword);
    return endLine();
}

// An interface's line: a field, or a method or an operator as it is defined, but with no `:=` and body.
bool Parser::parseRequirement() {
    statementStart = here();
    if (failIfFieldStartsWithWord()) {
        return false;
    }
    if (kind() == lex::TokenKind::implementsKeyword) {
        fail(diagnostics::Kind::notBuiltYet, "an interface made of other interfaces isn't built yet");
        return false;
    }
    // `writtenWhole -> ThisType`: a written number can be one (docs/design/interfaces.md).
    const bool asksWritten = kind() == lex::TokenKind::name && kindAt(current + 1) == lex::TokenKind::arrow &&
                             (tokenText(here()) == "writtenWhole" || tokenText(here()) == "writtenDecimal");
    const std::optional<lex::TokenIndex> symbol = operatorDefined();
    if (!asksWritten && !symbol &&
        (kind() != lex::TokenKind::name || kindAt(current + 1) != lex::TokenKind::leftParen)) {
        if (kind() == lex::TokenKind::name && kindAt(current + 1) == lex::TokenKind::colon) {
            return parseTypedField();
        }
        fail(diagnostics::Kind::interfaceLine,
             "expected a method, as in `area(self) -> f64`, or a field, as in `radius: f64`",
             keywordHelp(diagnostics::Kind::expectedName));
        return false;
    }
    if (symbol && kind() == lex::TokenKind::leftSquare) {
        fail(diagnostics::Kind::notBuiltYet, "a blank in an interface's line isn't built yet");
        return false;
    }
    if (asksWritten) {
        take(NodeKind::functionStart);
    } else if (!(symbol ? parseOperatorSides(*symbol) : parseParameters())) {
        return false;
    }
    if (kind() == lex::TokenKind::arrow) {
        if (!parseReturnType()) {
            return false;
        }
    } else if (symbol) {
        fail(diagnostics::Kind::interfaceLine,
             std::format("say what `{}` gives, as in `-> ThisType`", tokenText(*symbol)));
        return false;
    }
    if (kind() == lex::TokenKind::colonEqual) {
        fail(diagnostics::Kind::interfaceLine,
             "an interface only says what a method takes and gives; its body goes in each struct",
             {{.text = "end the line before the `:=`"}});
        return false;
    }
    add(NodeKind::requirement, {.value = current - 1});
    return endLine();
}

// A struct's line: `x: f64` or `x: f64 = 0.0`, read as a parameter is, or a method, read as a function is.
bool Parser::parseField() {
    statementStart = here();
    if (failIfKeywordNamed() || failIfFieldStartsWithWord()) {
        return false;
    }
    if (kind() == lex::TokenKind::implementsKeyword) {
        return parseImplements();
    }
    if (kind() == lex::TokenKind::checkKeyword) {
        return parseCheck();
    }
    if (kind() == lex::TokenKind::privateKeyword) {
        fail(diagnostics::Kind::notBuiltYet, "`private` in a struct isn't built yet");
        return false;
    }
    // `use motion: Body`: a field lending its fields and methods (docs/design/embedding.md). The checker reads the
    // word before the field's name.
    if (kind() == lex::TokenKind::useKeyword) {
        ++current;
        if (kind() == lex::TokenKind::name && kindAt(current + 1) == lex::TokenKind::colon) {
            return parseTypedField();
        }
        if (kind() == lex::TokenKind::name && kindAt(current + 1) == lex::TokenKind::endOfLine) {
            reportUnnamedPart();
        } else {
            fail(diagnostics::Kind::fieldNeedsType, "`use` comes before a field, as in `use motion: Body`");
        }
        return false;
    }
    if (operatorDefined()) {
        fail(diagnostics::Kind::operatorDefinition, "an operator is defined outside its struct, on a line of its own");
        return false;
    }
    if (kind() != lex::TokenKind::name) {
        fail(diagnostics::Kind::expectedName, "expected a field, as in `x: f64`");
        return false;
    }
    if (startsFunction()) {
        return parseFunction();
    }
    if (kindAt(current + 1) != lex::TokenKind::colon) {
        fail(diagnostics::Kind::fieldNeedsType,
             std::format("a field needs its type, as in `{}: f64`", tokenText(here())));
        return false;
    }
    return parseTypedField();
}

// `use Body`, Go's way, at the type: the part needs a name (the user's rule, docs/design/embedding.md). The fix names
// it after its type, `use body: Body`, when that starts with an ASCII capital.
void Parser::reportUnnamedPart() {
    const std::string_view type = tokenText(here());
    const std::string help = "name the part, as in `use part: " + std::string(type) + "`";
    if (type.front() < 'A' || type.front() > 'Z') {
        fail(diagnostics::Kind::useNeedsName, "`use` needs the part's name before its type", {{.text = help}});
        return;
    }
    std::string name(type);
    name.front() = static_cast<char>(name.front() - 'A' + 'a');
    const base::Span at = {.start = tokenSpan(here()).start, .length = 0};
    fail(diagnostics::Kind::useNeedsName, "`use` needs the part's name before its type",
         {{.text = std::format("name the part, as in `use {}: {}`", name, type),
           .fix = diagnostics::Fix{.edits = {{.span = at, .text = name + ": "}}}}});
}

// `x: f64`, in a struct, where a default may follow, or asked for by an interface.
bool Parser::parseTypedField() {
    if (failIfFieldSays(current + 2)) {
        return false;
    }
    // An interface's field takes no default, so one written there (told by the checker) asks none of the next.
    std::optional<lex::TokenIndex> none;
    return parseParameter(inside(Opened::structBlock) ? opens.back().firstDefault : none) && endLine();
}

// A body that is one value below its `:=` is what the function gives (the user's rule, docs/design/lines.md): the tree
// is the one the value on the `:=` line would make, without a block. Moves only that value's nodes.
void Parser::finishBodyValue() {
    const OpenBlock opened = opens.back();
    opens.pop_back();
    tree.remove(opened.startNode);
    current += 2;
    finishOpened(opened);
}

// An expression on its own, or the target of `=` or `+=` and the like, then the value.
bool Parser::parseExpressionLine() {
    const lex::TokenIndex first = here();
    const bool startsBody = inside(Opened::functionBlock) && opens.back().firstToken == first;
    linesUp = startsBody;
    const bool parsed = parseExpression();
    linesUp = false;
    if (!parsed) {
        return false;
    }
    if (!isAssignment(kind())) {
        if (startsBody && kind() == lex::TokenKind::endOfLine && kindAt(current + 1) == lex::TokenKind::blockEnd) {
            finishBodyValue();
            return true;
        }
        add(NodeKind::expressionStatement, first);
        return endLine();
    }
    const lex::TokenIndex assign = here();
    ++current;
    if (!parseValue()) {
        return false;
    }
    add(NodeKind::assignment, assign);
    return endLine();
}

} // namespace parse
