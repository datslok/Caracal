#include "check/checker.h"

#include <algorithm>
#include <format>
#include <vector>

// `<` on your own types, what it gives the other three, and the built-in `Ordered` (docs/design/comparisons.md).

namespace check {

using program::Type;

// `Ordered := interface`, its one line `(a: ThisType) < (b: ThisType) -> bool`, as if the file wrote it.
std::uint32_t Context::addOrdered(base::NameId name) {
    FunctionInfo line = {.isAsked = true,
                         .builtInLine = "(a: ThisType) < (b: ThisType) -> bool",
                         .symbol = lex::TokenKind::less,
                         .nodes = {},
                         .name = {},
                         .nameSpan = {},
                         .parameterNames = std::vector<base::NameId>(2),
                         .parameterSpans = std::vector<base::Span>(2),
                         .parameterTokens = std::vector<lex::TokenIndex>(2),
                         .parameterMuts = std::vector<bool>(2, false),
                         .parameterKeeps = std::vector<bool>(2, false),
                         .parameterTypes = {thisType(), thisType()},
                         .parameterInterfaces = std::vector<std::optional<std::uint32_t>>(2),
                         .parameterSignatures = std::vector<std::optional<Type>>(2),
                         .parameterPatterns = std::vector<std::optional<Type>>(2),
                         .defaults = std::vector<std::optional<parse::NodeRange>>(2),
                         .brokenDefaults = std::vector<std::optional<diagnostics::Reported>>(2),
                         .returnWritten = true,
                         .writtenReturnType = Type::boolean};
    interfaces.push_back({.nodes = {}, .name = name, .nameSpan = {}, .asked = {std::move(line)}, .builtIn = true});
    return static_cast<std::uint32_t>(interfaces.size() - 1);
}

// Whether `<` or `<=` compares the two: what `comparison` would accept.
bool BodyChecker::comparesInOrder(lex::TokenKind symbol, Type left, Type right) {
    if (program::isNumber(left) && program::isNumber(right)) {
        return true;
    }
    if (!context.program.types.isStruct(left) || left != right) {
        return false;
    }
    const Operand side = {.kind = OperandKind::value, .type = left};
    if (!fittingVersions(symbol, {side, side}).empty()) {
        return true;
    }
    return symbol == lex::TokenKind::lessEqual && !fittingVersions(lex::TokenKind::less, {side, side}).empty() &&
           (context.isPlaceholder(left) || comparesEqual(left, right));
}

// The first two parts of two tuples `<` or another of the four can't compare, their names not minded but inside a list;
// two such lists are the whole part, whatever in them is at fault. None when it compares all.
std::optional<UnorderedPart> BodyChecker::unorderedPart(lex::TokenKind op, Type left, Type right) {
    const program::TypeTable& types = context.program.types;
    if (types.isTuple(left) && types.isTuple(right) &&
        types.shape(left).parts.size() == types.shape(right).parts.size()) {
        // Copies: looking up an operator may add types and move the shapes.
        const std::vector<Type> leftParts = types.shape(left).parts;
        const std::vector<Type> rightParts = types.shape(right).parts;
        for (std::uint32_t part = 0; part < leftParts.size(); ++part) {
            if (std::optional<UnorderedPart> inside = unorderedPart(op, leftParts[part], rightParts[part])) {
                inside->path.insert(inside->path.begin(), part);
                return inside;
            }
        }
        return std::nullopt;
    }
    if (types.isList(left) && types.isList(right)) {
        const Type leftElement = types.shape(left).element;
        const Type rightElement = types.shape(right).element;
        if (!context.namesClash(leftElement, rightElement) && !unorderedPart(op, leftElement, rightElement)) {
            return std::nullopt;
        }
        return UnorderedPart{.path = {}, .left = left, .right = right};
    }
    const bool orEqual = op == lex::TokenKind::lessEqual || op == lex::TokenKind::greaterEqual;
    if (comparesInOrder(orEqual ? lex::TokenKind::lessEqual : lex::TokenKind::less, left, right)) {
        return std::nullopt;
    }
    return UnorderedPart{.path = {}, .left = left, .right = right};
}

/*
 * The user's rule: `a > b` is `b < a`, `a <= b` is "`a < b` or `a == b`", and `a >= b` is `b <= a`; a `<=` by hand is
 * used instead. Both sides are worked out first, each once, the left one before the right.
 */
Operand BodyChecker::orderComparison(lex::TokenKind op, base::Span opSpan, const Operand& left, const Operand& right) {
    const base::Span span = joined(left.span, right.span);
    const bool asked = placeholderAmong({left, right}).has_value();
    if (!asked && typeOf(left) != typeOf(right)) {
        return Operand::broken(context.reportError(diagnostics::Kind::mismatchedTypes, opSpan,
                                                   std::format("`{}` can't mix {} and {}", context.textOf(opSpan),
                                                               describeOperand(left), describeOperand(right))),
                               span);
    }
    // Only a struct of the program's has an entry: a side standing for any type may be a bare number.
    if (!asked && structInfo(left.type).brokenSignature) {
        return Operand::broken(*structInfo(left.type).brokenSignature, span);
    }
    const bool swaps = op == lex::TokenKind::greater || op == lex::TokenKind::greaterEqual;
    const bool orEqual = op == lex::TokenKind::lessEqual || op == lex::TokenKind::greaterEqual;
    const std::vector<Operand> sides = swaps ? std::vector{right, left} : std::vector{left, right};
    lex::TokenKind symbol = orEqual ? lex::TokenKind::lessEqual : lex::TokenKind::less;
    std::vector<std::uint32_t> fitting = fittingVersions(symbol, sides);
    const bool fromLess = orEqual && fitting.empty();
    if (fromLess) {
        symbol = lex::TokenKind::less;
        fitting = fittingVersions(symbol, sides);
    }
    if (fitting.empty()) {
        return Operand::broken(reportNoOrder(op, opSpan, left, right), span);
    }
    const Operand leftValue = workedOut(left, comparedAs(fitting.front(), swaps ? 1 : 0, sides));
    const Operand rightValue = workedOut(right, comparedAs(fitting.front(), swaps ? 0 : 1, sides));
    Operand answer =
        ownOperator(symbol, opSpan, swaps ? std::vector{rightValue, leftValue} : std::vector{leftValue, rightValue});
    if (answer.kind != OperandKind::value) {
        return Operand::broken(causeOf(answer), span);
    }
    // Where a function is written, any type that fits has an `==`, so there is nothing to look up.
    if (fromLess && !asked) {
        emit({.op = program::Op::orStart, .first = answer.id});
        const Operand equal = structComparison(lex::TokenKind::equalEqual, opSpan, leftValue, rightValue);
        const std::uint32_t equalId = equal.kind == OperandKind::value ? equal.id : 0;
        answer.id = emit({.op = program::Op::shortCircuitEnd, .type = Type::boolean, .first = equalId}).value;
        if (equal.kind != OperandKind::value) {
            return Operand::broken(causeOf(equal), span);
        }
        warnOfMissedTies(op, opSpan, left.type, fitting.front());
    }
    answer.span = span;
    answer.chains = true;
    answer.chainRight = rightValue.id;
    answer.chainType = rightValue.type;
    if (holdsList(right)) {
        answer.chainParts = {right};
    }
    return answer;
}

ErrorCause BodyChecker::reportNoOrder(lex::TokenKind op, base::Span opSpan, const Operand& left, const Operand& right) {
    if (const std::optional<Type> placeholder = placeholderAmong({left, right})) {
        const bool orEqual = op == lex::TokenKind::lessEqual || op == lex::TokenKind::greaterEqual;
        const bool asksOrEqual = !context.versionsOf(lex::TokenKind::lessEqual, 2, *placeholder).empty();
        return reportOperatorNotAsked(orEqual && asksOrEqual ? lex::TokenKind::lessEqual : lex::TokenKind::less, opSpan,
                                      {left, right});
    }
    if (const std::optional<ErrorCause> unread = context.mayBeUnread(lex::TokenKind::lessEqual)) {
        return *unread;
    }
    return context.reportError(
        diagnostics::Kind::noSuchOperator, opSpan,
        std::format("`{}` isn't defined for {} and {}", lex::spelling(op), describe(left.type), describe(right.type)),
        {{.text = std::format("define `<` on a line of its own: `(a: {0}) < (b: {0}) := ...`",
                              context.program.types.name(left.type, context.names))}});
}

// Which of the struct's fields an operator's body looks at; none when it uses a whole side, as in `a.area()` or
// `f(a)`, which may look at any.
std::optional<std::vector<bool>> Context::fieldsComparedBy(std::uint32_t version, Type structure) const {
    const FunctionInfo& info = functions[version];
    const std::vector<base::NameId>& fields = program.types.shape(structure).names;
    std::vector<bool> compared(fields.size(), false);
    for (std::uint32_t at = info.bodyBegin; at + 1 < info.nodes.end; ++at) {
        if (node(at).kind == parse::NodeKind::errorStatement) {
            return std::nullopt;
        }
        if (node(at).kind != parse::NodeKind::name || !std::ranges::contains(info.parameterNames, nameAt(at))) {
            continue;
        }
        // The function's own node follows the body, so there is always a next one.
        const auto field =
            node(at + 1).kind == parse::NodeKind::dotName ? std::ranges::find(fields, nameAt(at + 1)) : fields.end();
        if (field == fields.end()) {
            return std::nullopt;
        }
        compared[static_cast<std::size_t>(field - fields.begin())] = true;
    }
    return compared;
}

// The `<=` to write beside a `<`: `a.score < b.score` gives `a.score <= b.score`; a longer body is the user's to write.
std::string Context::lessEqualLine(const FunctionInfo& less) const {
    std::string body = "...";
    const std::uint32_t first = less.bodyBegin;
    const std::uint32_t last = first + 4;
    const bool isPlain = less.nodes.end == last + 2 && node(last).kind == parse::NodeKind::comparison &&
                         node(first + 1).kind == parse::NodeKind::dotName &&
                         node(first + 3).kind == parse::NodeKind::dotName;
    if (isPlain && (tokenKind(last) == lex::TokenKind::less || tokenKind(last) == lex::TokenKind::greater)) {
        body = std::format("{} {}= {}", textOf(joined(nodeSpan(first), nodeSpan(first + 1))), textOf(nodeSpan(last)),
                           textOf(joined(nodeSpan(first + 2), nodeSpan(first + 3))));
    }
    // Its blanks and `where` as written, `[T: Ordered]`.
    std::string blanks;
    std::string where;
    const TreeShape shape(tree, less.nodes);
    for (auto at = static_cast<std::uint32_t>(less.nodes.begin); at < less.bodyBegin; ++at) {
        const parse::NodeKind kind = node(at).kind;
        if (kind == parse::NodeKind::blanksStart) {
            blanks = std::string(textOf(joined(nodeSpan(at), nodeSpan(shape.closingOf(at)))));
        } else if (kind == parse::NodeKind::whereStart) {
            where = std::format(" {}", textOf(joined(nodeSpan(at), nodeSpan(shape.closingOf(at)))));
        }
    }
    const std::string type = program.types.name(sideAsWritten(less, 0), names);
    return std::format("{}({}: {}) <= ({}: {}){} := {}", blanks, names.text(less.parameterNames[0]), type,
                       names.text(less.parameterNames[1]), type, where, body);
}

// The user's choice: `<=` made from a `<` that looks at fewer fields than `==` does. Two that differ only in the others
// are then neither less, equal nor greater.
void BodyChecker::warnOfMissedTies(lex::TokenKind op, base::Span opSpan, Type structure, std::uint32_t less) {
    const std::optional<std::vector<bool>> inOrder = context.fieldsComparedBy(less, structure);
    if (!inOrder || !std::ranges::contains(*inOrder, true)) {
        return;
    }
    const Operand side = {.kind = OperandKind::value, .type = structure};
    const std::vector<std::uint32_t> byHand = fittingVersions(lex::TokenKind::equalEqual, {side, side});
    const std::optional<std::vector<bool>> inEqual =
        byHand.empty() ? std::vector<bool>(inOrder->size(), true) : context.fieldsComparedBy(byHand.front(), structure);
    if (!inEqual) {
        return;
    }
    std::vector<std::string_view> compared;
    std::vector<std::string_view> missed;
    for (std::size_t field = 0; field < inOrder->size(); ++field) {
        const std::string_view name = context.names.text(context.program.types.shape(structure).names[field]);
        if ((*inOrder)[field]) {
            compared.push_back(name);
        } else if ((*inEqual)[field]) {
            missed.push_back(name);
        }
    }
    if (missed.empty()) {
        return;
    }
    context.report(diagnostics::Kind::missedTies, opSpan,
                   std::format("`{}` misses ties here: `<` compares only {}, but `==` compares {} too",
                               lex::spelling(op), listed(compared), listed(missed)),
                   {{.text = std::format("write `{}`", context.lessEqualLine(context.functions[less]))}});
}

} // namespace check
