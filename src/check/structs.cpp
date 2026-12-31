#include "check/checker.h"
#include "check/suggest.h"

#include <algorithm>
#include <format>
#include <tuple>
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

// Why a struct given where a tuple is asked may only seem not to fit: a line of it couldn't be read, maybe the field
// missing. In a tuple's parts too.
std::optional<ErrorCause> BodyChecker::brokenForTuple(Type from, Type to) const {
    const auto& types = context.program.types;
    if (!types.isTuple(to)) {
        return std::nullopt;
    }
    if (types.isStruct(from)) {
        return structInfo(from).brokenSignature;
    }
    if (!types.isTuple(from) || types.shape(from).parts.size() != types.shape(to).parts.size()) {
        return std::nullopt;
    }
    for (std::size_t part = 0; part < types.shape(from).parts.size(); ++part) {
        if (const std::optional<ErrorCause> broken =
                brokenForTuple(types.shape(from).parts[part], types.shape(to).parts[part])) {
            return broken;
        }
    }
    return std::nullopt;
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

// `ship.copy` on any value but a list, whose own method it is: a number and a `T` too, so a function for any type can
// ask for the old value (docs/design/plain-names.md). A field or method of a struct's own with that name is found
// first.
std::optional<Operand> BodyChecker::copyNamed(std::uint32_t node, const Operand& whole) {
    if (context.names.text(context.nameAt(node)) != "copy" || !typeOf(whole)) {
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
 * emitting nothing for the program calls none, as its kinds may hold a `T`; a script's const does, to work it out.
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
    if (info.checkCopy || info.checks.empty() || info.brokenSignature || (scratch && !scriptConst) || uncalledBody) {
        return info.checkCopy;
    }
    return context.makeCheckCopy(kind->second, context.program.types.shape(type).parts, at, copy);
}

// Whether changing or building one runs checks; for a struct whose type waits, once it is known.
bool BodyChecker::hasChecks(Type type, base::Span at) {
    if (!standInOf(type)) {
        return checksOf(type, at).has_value();
    }
    return (!scratch || scriptConst) && !uncalledBody && hasCheckLines(type);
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
 * through a `mut` parameter is its caller's, noted for it and checked when the call returns (checkInside). A look's
 * holders come after, as the list it lies in may be a struct's. Grows with the path, not the struct. With
 * `tellsHolders`, each is told to the caller.
 */
void BodyChecker::checkChanged(std::uint32_t local, const std::vector<std::uint32_t>& path, bool whole, base::Span at) {
    const program::Local changed = body().locals[program::LocalId{.value = local}];
    const bool isCallers = changed.byAddress && !tellsHolders;
    if (changed.byAddress && tellsHolders) {
        emit({.op = Op::tellInput, .first = local});
    }
    std::vector<Type> held = {changed.type};
    for (const std::uint32_t part : path) {
        held.push_back(context.program.types.shape(held.back()).parts[part]);
    }
    // A parameter itself is the caller's to check.
    const std::size_t outermost = changed.byAddress ? 1 : 0;
    for (std::size_t depth = whole ? path.size() + 1 : path.size(); depth-- > outermost;) {
        const std::vector<std::uint32_t> fieldPath(path.begin(), path.begin() + static_cast<long>(depth));
        if (!isCallers) {
            checkAt(local, fieldPath, held[depth], at);
        } else if (hasCheckLines(held[depth])) {
            noteChangedInside({.variable = local, .path = fieldPath});
        }
    }
    if (const auto holder = lookHolders.find(local); holder != lookHolders.end()) {
        checkHolder(Operand(holder->second), at);
    }
    if (const auto given = givenLooks.find(local); given != givenLooks.end() && !given->second.changed.empty()) {
        checkGivenHolders(given->second, at);
    }
    checkPicked(local, at);
}

// The checks of the struct lying there, if it has any.
void BodyChecker::checkAt(std::uint32_t local, const std::vector<std::uint32_t>& path, Type type, base::Span at) {
    if (!hasChecks(type, at)) {
        return;
    }
    if (context.program.types.holdsList(type)) {
        // Its check reads every field, so none may be moved away.
        flowEvents.push_back(
            {.at = nextInstruction(), .kind = FlowEvent::Kind::uses, .item = local, .span = at, .path = path});
    }
    checkOrTell(type, local, path, at);
}

// In one order whatever the body's (rule 9), what lies inside another before it.
void BodyChecker::noteChangedInside(const ListPlace& place) {
    if (!copy) {
        return;
    }
    std::vector<ListPlace>& noted = context.copies[*copy].changedInside;
    const auto before = [](const ListPlace& one, const ListPlace& other) {
        const std::size_t oneDepth = one.path.size();
        const std::size_t otherDepth = other.path.size();
        return std::tie(one.variable, otherDepth, one.path) < std::tie(other.variable, oneDepth, other.path);
    };
    const auto at = std::ranges::lower_bound(noted, place, before);
    if (at == noted.end() || *at != place) {
        noted.insert(at, place);
    }
}

// Where structs with checks lie in a value of the type, the inner ones first; not in its lists, whose elements are
// checked where they are changed.
std::vector<std::vector<std::uint32_t>> BodyChecker::checkedInside(Type type) const {
    std::vector<std::vector<std::uint32_t>> found;
    if (!context.program.types.hasParts(type) || context.isPlaceholder(type)) {
        return found;
    }
    const std::vector<Type>& parts = context.program.types.shape(type).parts;
    for (std::uint32_t part = 0; part < parts.size(); ++part) {
        for (std::vector<std::uint32_t>& path : checkedInside(parts[part])) {
            path.insert(path.begin(), part);
            found.push_back(std::move(path));
        }
        if (hasCheckLines(parts[part])) {
            found.push_back({part});
        }
    }
    return found;
}

/*
 * After a `mut` call: the structs with checks inside the argument that the function changed, before the argument itself
 * (checkChanged). Where its body isn't checked yet, as in a call of itself, all there are. Grows with what the function
 * changes, not with the struct.
 */
void BodyChecker::checkInside(const Operand& argument, std::uint32_t parameter, std::optional<std::uint32_t> called,
                              base::Span at) {
    std::vector<std::vector<std::uint32_t>> inside;
    if (called && context.copies[*called].state == BodyState::done) {
        for (const ListPlace& place : context.copies[*called].changedInside) {
            if (place.variable == parameter) {
                inside.push_back(place.path);
            }
        }
    } else {
        inside = checkedInside(argument.type);
    }
    const std::uint32_t local = argument.placeLocal.value_or(argument.id);
    const bool isCallers = body().locals[program::LocalId{.value = local}].byAddress;
    for (const std::vector<std::uint32_t>& steps : inside) {
        Type type = argument.type;
        for (const std::uint32_t step : steps) {
            type = context.program.types.shape(type).parts[step];
        }
        std::vector<std::uint32_t> path = argument.placePath;
        path.append_range(steps);
        if (isCallers) {
            noteChangedInside({.variable = local, .path = std::move(path)});
        } else {
            checkAt(local, path, type, at);
        }
    }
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
        if (const GivenLook* given = givenLook(place); given != nullptr && !given->changed.empty()) {
            checkGivenHolders(*given, at);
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
