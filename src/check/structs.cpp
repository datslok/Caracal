#include "check/checker.h"
#include "check/suggest.h"

#include <algorithm>
#include <format>
#include <vector>

// Structs (docs/design/structs.md). One is built by the rules of a call (expressions.cpp, arguments.cpp) and shares the
// tuples' way of holding parts (tuples.cpp); this is what differs.

namespace check {

using program::Type;

const FunctionInfo& BodyChecker::structInfo(Type type) const {
    return context.isPlaceholder(type) ? context.placeholder(type).like
                                       : context.functions[context.structDefinition(type)];
}

// `==` and `!=` work on every struct by themselves, field by field (the user's rule), between two of one type.
Operand BodyChecker::structComparison(lex::TokenKind op, base::Span opSpan, const Operand& left, const Operand& right) {
    const Operand broken = {.kind = OperandKind::error, .span = joined(left.span, right.span)};
    if (placeholderAmong({left, right})) {
        if (const std::optional<Operand> asked = ownEquality(op, opSpan, left, right)) {
            return *asked;
        }
        reportOperatorNotAsked(lex::TokenKind::equalEqual, opSpan, {left, right});
        return broken;
    }
    if (typeOf(left) != typeOf(right)) {
        context.report(diagnostics::Kind::mismatchedTypes, opSpan,
                       std::format("`{}` can't mix {} and {}", context.textOf(opSpan), describeOperand(left),
                                   describeOperand(right)));
        return broken;
    }
    if (structInfo(left.type).signatureBroken) {
        return broken;
    }
    if (const std::optional<Operand> byHand = ownEquality(op, opSpan, left, right)) {
        return *byHand;
    }
    return partsComparison(op, opSpan, left, right);
}

// `v.x`: a field or a method by its name; a misspelt one gets the closest as a fix. A struct with a mistake in its own
// lines may be missing the field for that reason, so nothing more is said.
Operand BodyChecker::fieldNamed(std::uint32_t node, const Operand& whole, base::Span span) {
    const Operand broken = {.kind = OperandKind::error, .span = span};
    const program::BuiltType& shape = context.program.types.shape(whole.type);
    const base::NameId wanted = context.nameAt(node);
    const auto found = std::ranges::find(shape.names, wanted);
    if (found != shape.names.end()) {
        const auto field = static_cast<std::uint32_t>(found - shape.names.begin());
        return shape.parts[field] == Type::nothing ? broken : readPart(whole, field, span);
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
        reportLentByTwo(whole, lenders, node);
        return broken;
    }
    if (structInfo(whole.type).signatureBroken) {
        return broken;
    }
    if (context.isPlaceholder(whole.type)) {
        reportFieldNotAsked(whole.type, node);
        return broken;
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
    context.report(
        diagnostics::Kind::noSuchField, nameSpan,
        std::format("`{}` has no field{} `{}`; it has {}", context.names.text(shape.structName),
                    structInfo(whole.type).methods.empty() ? "" : " or method", context.names.text(wanted),
                    listed({candidates.begin(), candidates.begin() + static_cast<std::ptrdiff_t>(ownNames)})),
        std::move(help));
    return broken;
}

// Every field given, each fitting its type: the struct's value, with no function called.
Operand BodyChecker::buildStruct(const FunctionInfo& called, const std::vector<Operand>& fields) {
    return valueOperand(makeTuple(fields, *called.builds), *called.builds, {});
}

} // namespace check
