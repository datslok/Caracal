#include "check/checker.h"

#include <algorithm>
#include <format>
#include <vector>

// Operators on your own types (docs/design/structs.md): each definition is a function with no name, found by its
// symbol and its sides' types (docs/architecture/own-operators.md).

namespace check {

using program::Type;

std::string_view Context::nameOf(const FunctionInfo& info) const {
    if (!info.written.empty()) {
        return info.written;
    }
    return info.symbol ? lex::spelling(*info.symbol) : names.text(info.name);
}

// `Vec2 * f64`, or `-Vec2`: a version as its types are written.
std::string Context::versionName(const FunctionInfo& version) const {
    const auto typeName = [&](std::size_t side) {
        return program.types.name(version.parameterTypes[side].value_or(Type::nothing), names);
    };
    const std::string_view symbol = lex::spelling(*version.symbol);
    return version.parameterTypes.size() == 1 ? std::format("{}{}", symbol, typeName(0))
                                              : std::format("{} {} {}", typeName(0), symbol, typeName(1));
}

const std::vector<std::uint32_t>& Context::versionsOf(lex::TokenKind symbol, std::size_t sides, Type structure) const {
    static const std::vector<std::uint32_t> none;
    const auto found = operators.find({symbol, sides, structure});
    return found == operators.end() ? none : found->second;
}

/*
 * A definition's types, checked: a struct on at least one side, as numbers' operators are built in; `==`, `<` and `<=`
 * between two of one struct, giving a bool; each pair of types once. It is then listed under each struct it takes, so a
 * lookup's cost grows with one struct's versions, never with the program's.
 */
void Context::addOperator(std::uint32_t definition) {
    FunctionInfo& info = functions[definition];
    const lex::TokenKind symbol = *info.symbol;
    const std::size_t sides = info.parameterTypes.size();
    if (info.signatureBroken) {
        brokenOperators.push_back(symbol);
        return;
    }
    const auto refuse = [&](std::string message) {
        report(diagnostics::Kind::operatorDefinition, info.nameSpan, std::move(message));
        info.signatureBroken = true;
        brokenOperators.push_back(symbol);
    };
    std::vector<Type> structures;
    for (const std::optional<Type>& side : info.parameterTypes) {
        if (program.types.isStruct(*side) && !std::ranges::contains(structures, *side)) {
            structures.push_back(*side);
        }
    }
    if (structures.empty()) {
        refuse(std::format("an operator is defined for a struct, but `{}` takes none", versionName(info)));
        return;
    }
    if (symbol == lex::TokenKind::equalEqual || symbol == lex::TokenKind::less || symbol == lex::TokenKind::lessEqual) {
        if (info.parameterTypes[0] != info.parameterTypes[1]) {
            refuse(std::format("`{}` is defined between two of one struct, not `{}`", lex::spelling(symbol),
                               versionName(info)));
            return;
        }
        if (info.returnWritten && info.writtenReturnType != Type::boolean) {
            refuse(
                std::format("`{}` gives true or false, so its type is `-> bool`, or left out", lex::spelling(symbol)));
            info.writtenReturnType = std::nullopt;
            return;
        }
        info.returnWritten = true;
        info.writtenReturnType = Type::boolean;
    }
    for (const std::uint32_t other : versionsOf(symbol, sides, structures.front())) {
        if (functions[other].parameterTypes == info.parameterTypes) {
            report(diagnostics::Kind::alreadyDefined, info.nameSpan,
                   std::format("`{}` is already defined on line {}", versionName(info),
                               lineOf(functions[other].nameSpan.start)));
            return;
        }
    }
    for (const Type structure : structures) {
        operators[{symbol, sides, structure}].push_back(definition);
    }
}

// `<=` may come from `<`.
bool Context::mayBeUnread(lex::TokenKind symbol) const {
    return unreadOperator || std::ranges::contains(brokenOperators, symbol) ||
           (symbol == lex::TokenKind::lessEqual && std::ranges::contains(brokenOperators, lex::TokenKind::less));
}

namespace {

// The symbol an operator is defined by: `+` for `+` and `+=` (the user's rule: `a += b` is always `a = a + b`).
std::optional<lex::TokenKind> definedSymbol(lex::TokenKind op) {
    switch (op) {
    case lex::TokenKind::plus:
    case lex::TokenKind::plusEqual:
        return lex::TokenKind::plus;
    case lex::TokenKind::minus:
    case lex::TokenKind::minusEqual:
        return lex::TokenKind::minus;
    case lex::TokenKind::star:
    case lex::TokenKind::starEqual:
        return lex::TokenKind::star;
    case lex::TokenKind::slash:
    case lex::TokenKind::slashEqual:
        return lex::TokenKind::slash;
    case lex::TokenKind::slashSlash:
    case lex::TokenKind::slashSlashEqual:
        return lex::TokenKind::slashSlash;
    case lex::TokenKind::percent:
    case lex::TokenKind::percentEqual:
        return lex::TokenKind::percent;
    case lex::TokenKind::caret:
    case lex::TokenKind::caretEqual:
        return lex::TokenKind::caret;
    default:
        return std::nullopt;
    }
}

} // namespace

// The first side that is a struct; a placeholder before any other, as only it has the operators it is asked for.
// One written in place comes after the kind it meets on the other side, `Pair(1, 2) + p`.
std::optional<Type> BodyChecker::structAmong(const std::vector<Operand>& sides) const {
    if (const std::optional<Type> placeholder = placeholderAmong(sides)) {
        return placeholder;
    }
    std::optional<Type> found;
    for (const Operand& side : sides) {
        if (!typeOf(side) || !context.program.types.isStruct(side.type)) {
            continue;
        }
        const bool meetsIt = sides.front().kind == OperandKind::writtenTuple && meets(sides.front(), side.type);
        if (!found || meetsIt) {
            found = side.type;
        }
    }
    return found;
}

// The versions whose types the sides fit; if none, those where a typed whole number meets a decimal, as in `n * 0.5`
// (the user's rule). Several can fit a written number or tuple: then the one of the types it has alone, if there is
// one.
std::vector<std::uint32_t> BodyChecker::fittingVersions(lex::TokenKind symbol,
                                                        const std::vector<Operand>& sides) const {
    const std::optional<Type> structure = structAmong(sides);
    const bool known =
        std::ranges::all_of(sides, [&](const Operand& side) { return typeOf(side) || isConstant(side); });
    std::vector<std::uint32_t> fitting;
    std::vector<std::uint32_t> meeting;
    if (!structure || !known) {
        return fitting;
    }
    for (const std::uint32_t version : context.versionsOf(symbol, sides.size(), *structure)) {
        const std::vector<std::optional<Type>>& types = context.functions[version].parameterTypes;
        bool meetsAll = true;
        bool fitsAll = true;
        bool exact = true;
        for (std::size_t side = 0; side < sides.size(); ++side) {
            meetsAll = meetsAll && meets(sides[side], *types[side]);
            fitsAll = fitsAll && fits(sides[side], *types[side]);
            exact = exact && defaultType(sides[side]) == *types[side];
        }
        if (fitsAll && exact) {
            return {version};
        }
        if (fitsAll) {
            fitting.push_back(version);
        } else if (meetsAll) {
            meeting.push_back(version);
        }
    }
    return fitting.empty() ? meeting : fitting;
}

// At an operator on a struct whose version's return type is left out and whose body no one has started: that copy,
// which must be checked first, as at a call (bodyNeededAt).
std::optional<std::uint32_t> BodyChecker::operatorNeededAt(std::uint32_t node) {
    const parse::NodeKind kind = context.node(node).kind;
    const bool isPrefix = kind == parse::NodeKind::prefixOperator;
    if (!isPrefix && kind != parse::NodeKind::infixOperator && kind != parse::NodeKind::assignment) {
        return std::nullopt;
    }
    const std::optional<lex::TokenKind> symbol = definedSymbol(context.tokenKind(node));
    const std::ptrdiff_t count = isPrefix ? 1 : 2;
    if (context.operators.empty() || !symbol || std::ssize(operands) < count) {
        return std::nullopt;
    }
    // Most operators are on numbers: none of those copies its sides to look.
    const bool anyStruct = std::any_of(operands.end() - count, operands.end(), [&](const Operand& side) {
        return typeOf(side) && context.program.types.isStruct(side.type);
    });
    if (!anyStruct) {
        return std::nullopt;
    }
    const std::vector<std::uint32_t> fitting =
        fittingVersions(*symbol, std::vector<Operand>(operands.end() - count, operands.end()));
    if (fitting.size() != 1 || context.functions[fitting.front()].returnWritten) {
        return std::nullopt;
    }
    const std::uint32_t needed = context.functions[fitting.front()].copies.front();
    return context.copies[needed].state == BodyState::unchecked ? std::optional(needed) : std::nullopt;
}

// `v + w`, `v += w` or `-v`, a struct on some side: the call of the version its sides fit.
Operand BodyChecker::ownOperator(lex::TokenKind op, base::Span opSpan, const std::vector<Operand>& sides) {
    const lex::TokenKind symbol = definedSymbol(op).value_or(op);
    const base::Span span = joined(sides.size() == 1 ? opSpan : sides.front().span, sides.back().span);
    if (reportedNegativePower(symbol, sides)) {
        return {.kind = OperandKind::error, .span = span};
    }
    const std::vector<std::uint32_t> fitting = fittingVersions(symbol, sides);
    if (fitting.size() != 1) {
        reportNoVersion(symbol, opSpan, sides, fitting);
        return {.kind = OperandKind::error, .span = span};
    }
    std::vector<Operand> arguments = sides;
    for (std::size_t side = 0; side < sides.size(); ++side) {
        const Type type = *context.functions[fitting.front()].parameterTypes[side];
        if (!fits(sides[side], type)) {
            arguments[side] = valueOperand(widened(sides[side], type, opSpan), type, sides[side].span);
        }
    }
    Operand result =
        callFunction({.kind = OperandKind::function, .span = opSpan, .id = fitting.front()}, arguments, span);
    result.span = span;
    return result;
}

// `x => k + x`, called by nothing: whatever `x` is, a `k` of type `T` needs a `+` asked for. The first one only, as the
// rest may follow from it.
void BodyChecker::reportNotAskedForAny(lex::TokenKind op, base::Span opSpan, const Operand& left,
                                       const Operand& right) {
    if (!copy || !context.copies[*copy].inputsUnknown || toldNotAskedForAny ||
        (left.kind == OperandKind::error) == (right.kind == OperandKind::error)) {
        return;
    }
    const std::optional<Type> placeholder = placeholderAmong({left, right});
    if (!placeholder) {
        return;
    }
    const auto asks = [&](lex::TokenKind symbol) { return !context.versionsOf(symbol, 2, *placeholder).empty(); };
    switch (op) {
    case lex::TokenKind::less:
    case lex::TokenKind::greater:
    case lex::TokenKind::lessEqual:
    case lex::TokenKind::greaterEqual:
        if (!asks(lex::TokenKind::less) && !asks(lex::TokenKind::lessEqual)) {
            reportNoOrder(op, opSpan, left, right);
            toldNotAskedForAny = true;
        }
        return;
    case lex::TokenKind::equalEqual:
    case lex::TokenKind::notEqual:
        if (!asks(lex::TokenKind::equalEqual)) {
            reportOperatorNotAsked(lex::TokenKind::equalEqual, opSpan, {left, right});
            toldNotAskedForAny = true;
        }
        return;
    default:
        if (const std::optional<lex::TokenKind> symbol = definedSymbol(op); symbol && !asks(*symbol)) {
            reportOperatorNotAsked(*symbol, opSpan, {left, right});
            toldNotAskedForAny = true;
        }
    }
}

// None of the versions fits, or several do: the types it has, and the nearest way on.
void BodyChecker::reportNoVersion(lex::TokenKind symbol, base::Span opSpan, const std::vector<Operand>& sides,
                                  const std::vector<std::uint32_t>& fitting) {
    if (fitting.empty() && !placeholderAmong(sides) && context.mayBeUnread(symbol)) {
        return;
    }
    if (fitting.empty() && placeholderAmong(sides)) {
        reportOperatorNotAsked(symbol, opSpan, sides);
        return;
    }
    const std::string_view text = lex::spelling(symbol);
    if (!fitting.empty()) {
        const auto number = std::ranges::find_if(
            sides, [&](const Operand& side) { return typeOf(side) && program::isWhole(side.type); });
        const std::string help = number == sides.end()
                                     ? "give the written number its type, as in `(2 -> f64)`"
                                     : std::format("say which, as in `({} -> f64)`", context.textOf(number->span));
        context.report(diagnostics::Kind::noSuchOperator, opSpan,
                       std::format("`{}` could be `{}` or `{}` here", text,
                                   context.versionName(context.functions[fitting[0]]),
                                   context.versionName(context.functions[fitting[1]])),
                       {{.text = help}});
        return;
    }
    const std::string what = sides.size() == 1
                                 ? describeOperand(sides[0])
                                 : std::format("{} and {}", describeOperand(sides[0]), describeOperand(sides[1]));
    context.report(diagnostics::Kind::noSuchOperator, opSpan, std::format("`{}` isn't defined for {}", text, what),
                   {versionHelp(symbol, sides)});
}

diagnostics::Help BodyChecker::versionHelp(lex::TokenKind symbol, const std::vector<Operand>& sides) const {
    const std::string_view text = lex::spelling(symbol);
    const std::vector<std::uint32_t>& versions = context.versionsOf(symbol, sides.size(), structAmong(sides).value());
    const auto typeName = [&](Type type) { return context.program.types.name(type, context.names); };
    if (sides.size() == 2) {
        // A number on the other side: `2 * v` from `v * 2`. Never between two structs, as AB isn't BA.
        const std::vector<std::uint32_t> swapped = fittingVersions(symbol, {sides[1], sides[0]});
        const bool commutes = symbol == lex::TokenKind::star || symbol == lex::TokenKind::plus;
        const bool withNumber = std::ranges::any_of(
            sides, [&](const Operand& side) { return isConstant(side) || program::isNumber(side.type); });
        if (commutes && withNumber && swapped.size() == 1) {
            const FunctionInfo& version = context.functions[swapped.front()];
            const std::string_view first = context.names.text(version.parameterNames[0]);
            const std::string_view second = context.names.text(version.parameterNames[1]);
            return {.text = std::format("each order is its own line: add `({}: {}) {} ({}: {}) := {} {} {}`", second,
                                        typeName(*version.parameterTypes[1]), text, first,
                                        typeName(*version.parameterTypes[0]), first, text, second)};
        }
        // A number of another type than a version takes.
        for (const std::uint32_t version : versions) {
            const std::vector<std::optional<Type>>& types = context.functions[version].parameterTypes;
            for (std::size_t side = 0; side < 2; ++side) {
                const bool otherFits = fits(sides[1 - side], *types[1 - side]);
                const bool converts =
                    typeOf(sides[side]) && program::isNumber(sides[side].type) && program::isDecimal(*types[side]);
                if (otherFits && converts) {
                    return {.text = std::format("convert it: `({} -> {})`", context.textOf(sides[side].span),
                                                typeName(*types[side]))};
                }
            }
        }
    }
    if (!versions.empty()) {
        std::vector<std::string> written;
        for (const std::uint32_t version : versions) {
            written.push_back(context.versionName(context.functions[version]));
        }
        return {.text = "it is defined for " + listed({written.begin(), written.end()})};
    }
    // A written number is a decimal in the line offered, the type most maths on a struct takes.
    const auto sideType = [&](const Operand& side) { return typeName(isConstant(side) ? Type::f64 : side.type); };
    return {.text = sides.size() == 1
                        ? std::format("define it on a line of its own: `{}(a: {}) := ...`", text, sideType(sides[0]))
                        : std::format("define it on a line of its own: `(a: {}) {} (b: {}) := ...`", sideType(sides[0]),
                                      text, sideType(sides[1]))};
}

// A comparison's side, read once, as it may go on in a chain. A written number beside a placeholder is of the type
// asked.
Operand BodyChecker::workedOut(const Operand& side, Type asked) {
    const Type type = isConstant(side) ? asked : side.type;
    return valueOperand(materialize(side, type), type, side.span);
}

// `==` written by hand for this struct, used wherever two of it are compared, `!=` being its opposite (the user's
// rule); none when there is no such definition.
std::optional<Operand> BodyChecker::ownEquality(lex::TokenKind op, base::Span opSpan, const Operand& left,
                                                const Operand& right) {
    const std::vector<std::uint32_t> fitting = fittingVersions(lex::TokenKind::equalEqual, {left, right});
    if (fitting.empty()) {
        return std::nullopt;
    }
    const std::vector<std::optional<Type>>& asked = context.functions[fitting.front()].parameterTypes;
    const Operand leftValue = workedOut(left, *asked[0]);
    const Operand rightValue = workedOut(right, *asked[1]);
    Operand answer = ownOperator(lex::TokenKind::equalEqual, opSpan, {leftValue, rightValue});
    if (answer.kind != OperandKind::value) {
        return answer;
    }
    if (op == lex::TokenKind::notEqual) {
        answer.id = emit({.op = program::Op::logicalNot, .type = Type::boolean, .first = answer.id}).value;
    }
    answer.chains = true;
    answer.chainRight = rightValue.id;
    answer.chainType = rightValue.type;
    return answer;
}

} // namespace check
