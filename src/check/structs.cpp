#include "check/checker.h"
#include "check/suggest.h"

#include <algorithm>
#include <format>
#include <vector>

// Structs (docs/design/structs.md). One is built by the rules of a call (expressions.cpp, arguments.cpp) and shares the
// tuples' way of holding parts (tuples.cpp); this is what differs.

namespace check {

using program::Op;
using program::Type;

const FunctionInfo& BodyChecker::structInfo(Type type) const {
    return context.isPlaceholder(type) ? context.placeholder(type).like
                                       : context.functions[context.structDefinition(type)];
}

// `==` and `!=` work on every struct by themselves, field by field (the user's rule), between two of one type.
Operand BodyChecker::structComparison(lex::TokenKind op, base::Span opSpan, const Operand& left, const Operand& right) {
    const base::Span span = joined(left.span, right.span);
    if (placeholderAmong({left, right})) {
        if (const std::optional<Operand> asked = ownEquality(op, opSpan, left, right)) {
            return *asked;
        }
        return Operand::broken(reportOperatorNotAsked(lex::TokenKind::equalEqual, opSpan, {left, right}), span);
    }
    if (typeOf(left) != typeOf(right)) {
        return Operand::broken(context.reportError(diagnostics::Kind::mismatchedTypes, opSpan,
                                                   std::format("`{}` can't mix {} and {}", context.textOf(opSpan),
                                                               describeOperand(left), describeOperand(right))),
                               span);
    }
    if (const std::optional<ErrorCause> broken = structInfo(left.type).brokenSignature) {
        return Operand::broken(*broken, span);
    }
    if (const std::optional<Operand> byHand = ownEquality(op, opSpan, left, right)) {
        return *byHand;
    }
    return partsComparison(op, opSpan, left, right);
}

// `v.x`: a field or a method by its name; a misspelt one gets the closest as a fix. A struct with a mistake in its own
// lines may be missing the field for that reason, so nothing more is said.
Operand BodyChecker::fieldNamed(std::uint32_t node, const Operand& whole, base::Span span) {
    const program::BuiltType& shape = context.program.types.shape(whole.type);
    const base::NameId wanted = context.nameAt(node);
    const auto found = std::ranges::find(shape.names, wanted);
    if (found != shape.names.end()) {
        const auto field = static_cast<std::uint32_t>(found - shape.names.begin());
        // A field's type read wrong holds why.
        return isBroken(shape.parts[field]) ? Operand::broken(context.brokenTypes.causeOf(shape.parts[field]), span)
                                            : readPart(whole, field, span);
    }
    const base::Span nameSpan = context.nodeSpan(node);
    if (const std::optional<std::uint32_t> method = methodNamed(whole.type, wanted)) {
        return methodOn(whole, *method, nameSpan);
    }
    const std::vector<std::uint32_t> lenders = partsLending(whole.type, wanted);
    if (lenders.size() == 1) {
        warnHiddenFromLent(whole, lenders.front(), wanted, nameSpan);
        return fieldNamed(node, readPart(whole, lenders.front(), span), span);
    }
    if (lenders.size() > 1) {
        return Operand::broken(reportLentByTwo(whole, lenders, node), span);
    }
    if (const std::optional<ErrorCause> broken = structInfo(whole.type).brokenSignature) {
        return Operand::broken(*broken, span);
    }
    if (context.isPlaceholder(whole.type)) {
        return Operand::broken(reportFieldNotAsked(whole.type, node), span);
    }
    std::vector<std::string_view> candidates;
    for (const base::NameId name : shape.names) {
        candidates.push_back(context.names.text(name));
    }
    for (const std::uint32_t method : structInfo(whole.type).methods) {
        candidates.push_back(context.names.text(context.functions[method].name));
    }
    const std::size_t ownNames = candidates.size();
    addLentNames(whole.type, candidates, true);
    std::vector<diagnostics::Help> help;
    if (const std::optional<std::size_t> closest = closestName(context.names.text(wanted), candidates)) {
        help.push_back(
            {.text = std::format("did you mean `{}`?", candidates[*closest]),
             .fix = diagnostics::Fix{.edits = {{.span = nameSpan, .text = std::string(candidates[*closest])}}}});
    }
    return Operand::broken(
        context.reportError(
            diagnostics::Kind::noSuchField, nameSpan,
            std::format("`{}` has no field{} `{}`; it has {}", context.names.text(shape.structName),
                        structInfo(whole.type).methods.empty() ? "" : " or method", context.names.text(wanted),
                        listed({candidates.begin(), candidates.begin() + static_cast<std::ptrdiff_t>(ownNames)})),
            std::move(help)),
        span);
}

// Every field given, each fitting its type: the struct's value, with no function called.
// Its checks, if it has any, run on what was built, `at` the struct's name in the call (docs/design/checks.md).
Operand BodyChecker::buildStruct(const FunctionInfo& called, const std::vector<Operand>& fields, base::Position at) {
    const Type type = *called.builds;
    const program::InstructionId made = makeTuple(fields, type);
    const std::optional<std::uint32_t> checks =
        context.isPlaceholder(type) ? std::nullopt
                                    : context.functions[context.program.types.shape(type).definition].checkCopy;
    if (checks) {
        const std::vector<Type>& fieldTypes = context.program.types.shape(type).parts;
        std::vector<program::InstructionId> values;
        for (std::size_t field = 0; field < fieldTypes.size(); ++field) {
            values.push_back(emit({.op = Op::tuplePart,
                                   .type = fieldTypes[field],
                                   .first = made.value,
                                   .second = static_cast<std::uint32_t>(field)}));
        }
        const auto firstArgument = static_cast<std::uint32_t>(context.program.arguments.size());
        context.program.arguments.insert(context.program.arguments.end(), values.begin(), values.end());
        emit({.op = Op::call, .first = context.copies[*checks].function.value, .second = firstArgument, .at = at});
    }
    return valueOperand(made, type, {});
}

void BodyChecker::takeCheck() {
    const Operand value = asValue(pop());
    const std::expected<program::InstructionId, ErrorCause> holds = condition(value);
    if (!holds) {
        return;
    }
    const auto text = static_cast<std::uint32_t>(context.program.checkTexts.size());
    context.program.checkTexts.emplace_back(context.textOf(value.span));
    emit({.op = Op::checkHolds, .first = holds->value, .second = text, .at = value.span.start});
}

} // namespace check
