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
    if (const std::optional<Operand> copying = copyNamed(node, whole)) {
        return *copying;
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

// `ship.copy` on a tuple or struct holding a list, copied by the list's own method; a field or method of the struct's
// own with that name is found first.
std::optional<Operand> BodyChecker::copyNamed(std::uint32_t node, const Operand& whole) {
    if (context.names.text(context.nameAt(node)) != "copy" || !holdsList(whole)) {
        return std::nullopt;
    }
    return Operand{.kind = OperandKind::listMethod,
                   .span = context.nodeSpan(node),
                   .id = static_cast<std::uint32_t>(ListMethod::copy),
                   .writtenParts = {whole}};
}

/*
 * The copy running a struct's checks (docs/design/checks.md); none for a struct without any, or for anything else. A
 * kind's, `Pair[f64]`'s, is made by the first build or change met, `at`, so the cost grows with the kinds used; a body
 * emitting nothing for the program calls none, as its kinds may hold a `T`.
 */
std::optional<std::uint32_t> BodyChecker::checksOf(Type type, base::Span at) {
    if (!program::isBuilt(type) || context.isPlaceholder(type) || !context.program.types.isStruct(type)) {
        return std::nullopt;
    }
    const auto kind = context.kinds.find(type);
    if (kind == context.kinds.end()) {
        return context.functions[context.program.types.shape(type).definition].checkCopy;
    }
    const FunctionInfo& info = context.functions[kind->second];
    if (info.checkCopy || info.checks.empty() || info.brokenSignature || scratch || uncalledBody) {
        return info.checkCopy;
    }
    return context.makeCheckCopy(kind->second, context.program.types.shape(type).parts, at, copy);
}

// Whether changing or building one runs checks; for a struct whose type waits, once it is known.
bool BodyChecker::hasChecks(Type type, base::Span at) {
    if (!standInOf(type)) {
        return checksOf(type, at).has_value();
    }
    return !scratch && !uncalledBody && context.program.types.isStruct(type) && !context.isPlaceholder(type) &&
           !structInfo(type).checks.empty() && !structInfo(type).brokenSignature;
}

// The checks called with each field's value, `at` the place a failure's call stack shows.
void BodyChecker::callChecks(Type type, const std::vector<program::InstructionId>& fields, base::Span at) {
    const std::optional<std::uint32_t> checks = standInOf(type) ? std::nullopt : checksOf(type, at);
    const auto firstArgument = static_cast<std::uint32_t>(context.program.arguments.size());
    context.program.arguments.insert(context.program.arguments.end(), fields.begin(), fields.end());
    const program::InstructionId made = emit({.op = Op::call,
                                              .first = checks ? context.copies[*checks].function.value : 0,
                                              .second = firstArgument,
                                              .at = at.start});
    if (!checks) {
        waitingCalls.push_back({.use = WaitingCall::Use::checks, .made = made, .key = {type}, .span = at});
    }
}

// Every field given, each fitting its type: the struct's value, its checks run on it, `at` its name in the call.
Operand BodyChecker::buildStruct(const FunctionInfo& called, const std::vector<Operand>& fields, base::Span at) {
    const Type type = *called.builds;
    const program::InstructionId made = makeTuple(fields, type);
    if (hasChecks(type, at)) {
        const std::vector<Type>& fieldTypes = context.program.types.shape(type).parts;
        std::vector<program::InstructionId> values;
        for (std::size_t field = 0; field < fieldTypes.size(); ++field) {
            values.push_back(emit({.op = Op::tuplePart,
                                   .type = fieldTypes[field],
                                   .first = made.value,
                                   .second = static_cast<std::uint32_t>(field)}));
        }
        callChecks(type, values, at);
    }
    return valueOperand(made, type, {});
}

/*
 * Once a change ends (docs/design/checks.md): the checks of each struct holding the part changed, innermost first, its
 * fields read where they lie; with `whole`, of the part too, which a `mut` call may have changed inside. One reached
 * through a `mut` parameter is its caller's, checked when the call returns. A look's holders come after, as the list it
 * lies in may be a struct's. Grows with the path, not the struct.
 */
void BodyChecker::checkChanged(std::uint32_t local, const std::vector<std::uint32_t>& path, bool whole, base::Span at) {
    const program::Local changed = body().locals[program::LocalId{.value = local}];
    if (changed.byAddress) {
        return;
    }
    std::vector<Type> held = {changed.type};
    for (const std::uint32_t part : path) {
        held.push_back(context.program.types.shape(held.back()).parts[part]);
    }
    for (std::size_t depth = whole ? path.size() + 1 : path.size(); depth-- > 0;) {
        if (!hasChecks(held[depth], at)) {
            continue;
        }
        std::vector<std::uint32_t> fieldPath(path.begin(), path.begin() + static_cast<long>(depth));
        if (context.program.types.holdsList(held[depth])) {
            // Its check reads every field, so none may be moved away.
            flowEvents.push_back(
                {.at = nextInstruction(), .kind = FlowEvent::Kind::uses, .item = local, .span = at, .path = fieldPath});
        }
        fieldPath.push_back(0);
        const std::vector<Type>& fieldTypes = context.program.types.shape(held[depth]).parts;
        std::vector<program::InstructionId> values;
        for (std::uint32_t field = 0; field < fieldTypes.size(); ++field) {
            fieldPath.back() = field;
            values.push_back(
                emit({.op = Op::readPlace, .type = fieldTypes[field], .first = local, .second = addPath(fieldPath)}));
        }
        callChecks(held[depth], values, at);
    }
    if (const auto holder = lookHolders.find(local); holder != lookHolders.end()) {
        checkHolder(Operand(holder->second), at);
    }
    checkPicked(local, at);
}

// A list, or a part holding one, changed inside: the structs it lies in are checked, as for any change in them. Costs
// nothing in a program whose structs with checks hold no list.
void BodyChecker::checkHolder(const Operand& list, base::Span at) {
    if (!context.checksLists) {
        return;
    }
    const Operand place = whereItLies(list);
    if (place.kind == OperandKind::local) {
        if (const std::optional<Operand> windowed = windowChanging(place.id, at)) {
            checkHolder(*windowed, at);
            return;
        }
        // Each argument as after the call: which of them the window lies in only the run knows, and a check only reads.
        if (const std::vector<Operand> given = changedByGiven(place); !given.empty()) {
            for (const Operand& argument : given) {
                if (holdsList(argument) && context.program.types.isList(argument.type)) {
                    checkHolder(argument, at);
                } else {
                    checkChanged(argument.placeLocal.value_or(argument.id), argument.placePath, true, at);
                }
            }
            return;
        }
    }
    if (place.kind == OperandKind::local || place.placeLocal) {
        checkChanged(place.placeLocal.value_or(place.id), place.placePath, false, at);
    }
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
