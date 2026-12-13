#include "check/checker.h"

#include <algorithm>
#include <format>

namespace check {

using program::Op;
using program::Type;

/*
 * `a, b = b, a`: every value is worked out before any variable changes, so a swap swaps and `x, v = x + v, v - x`
 * takes both from the old values (the user's rule, docs/design/tuples.md). A written number takes its variable's
 * type, as in `h = 0.5`; brackets on the left take a tuple's parts, `_` none.
 */
void BodyChecker::changeSeveral(std::uint32_t node) {
    statementReturns(false);
    const UnpackedLine line = takeUnpackedLine(node);
    std::vector<Change> changes;
    if (!line.bare) {
        const Operand& value = line.values.front();
        if (const UnpackedPart whole = tupleToUnpack(value)) {
            changeInto(line.targets, *whole, value.type, std::string(context.textOf(value.span)), changes);
        }
    } else if (sameCount(line)) {
        for (std::size_t index = 0; index < line.targets.size(); ++index) {
            changeTo(line.targets[index], line.values[index], "", changes);
        }
    }
    for (const Change& change : changes) {
        noteReplaced(change.place, change.span);
        writeTo(change.place, change.value);
        noteChangedCopy(change.place.local, change.span);
        if (change.givesList) {
            const bool movedAway =
                std::ranges::contains(changes, std::optional(change.place.local), &Change::movedFrom);
            noteListGiven(change.place, change.span, movedAway);
        }
    }
    for (const Change& change : changes) {
        checkChanged(change.place.local, change.place.path, false, change.span);
    }
}

// The targets take the tuple's parts in order; `written` is how the tuple is written, for messages: `pair[1]`.
void BodyChecker::changeInto(const std::vector<std::uint32_t>& targets, program::InstructionId whole, Type type,
                             const std::string& written, std::vector<Change>& changes) {
    if (!partsFit(targets, type, written)) {
        return;
    }
    for (std::uint32_t index = 0; index < targets.size(); ++index) {
        if (context.node(targets[index]).kind == parse::NodeKind::ignoredPart) {
            continue;
        }
        const Type partType = context.program.types.shape(type).parts[index];
        const program::InstructionId part =
            emit({.op = Op::tuplePart, .type = partType, .first = whole.value, .second = index});
        const Operand value = valueOperand(part, partType, spanOfTargets({targets[index]}));
        changeTo(targets[index], value, std::format("{}[{}]", written, index), changes);
    }
}

// One target takes its value: `written` is the tuple part it comes from, `pair[1]`, or empty for a value written
// on the line.
void BodyChecker::changeTo(std::uint32_t target, const Operand& value, const std::string& written,
                           std::vector<Change>& changes) {
    const parse::NodeKind kind = context.node(target).kind;
    if (kind == parse::NodeKind::ignoredPart) {
        return;
    }
    if (kind == parse::NodeKind::targetName) {
        changeVariable(target, value, written, changes);
        return;
    }
    if (value.kind == OperandKind::error || !isValue(value)) {
        return;
    }
    const base::Span groupSpan = spanOfTargets({target});
    const Type type = defaultType(value);
    if (!(program::isBuilt(type) && context.program.types.isTuple(type))) {
        context.report(diagnostics::Kind::mismatchedTypes, written.empty() ? value.span : groupSpan,
                       written.empty() ? std::format("only a tuple unpacks into `{}`, but this is {}",
                                                     context.textOf(groupSpan), describeOperand(value))
                                       : std::format("only a tuple unpacks into `{}`, but `{}` is {}",
                                                     context.textOf(groupSpan), written, describe(type)));
        return;
    }
    const std::string tupleWritten = written.empty() ? std::string(context.textOf(value.span)) : written;
    if (const UnpackedPart whole = wholeToUnpack(value, type)) {
        changeInto(subtreeRoots(shape->subtreeBegin(target) + 1, target), *whole, type, tupleWritten, changes);
    }
}

// A variable's new value, checked as `x = value` is, its type the variable's; a variable changed twice on one line is
// reported, as the line would hide which value it keeps.
void BodyChecker::changeVariable(std::uint32_t target, const Operand& value, const std::string& written,
                                 std::vector<Change>& changes) {
    const base::NameId name = context.nameAt(target);
    const Operand variable = resolve(name, context.nodeSpan(target));
    if (variable.kind == OperandKind::error) {
        return;
    }
    noteTarget(variable);
    const std::expected<std::uint32_t, ErrorCause> local =
        changeableLocal(variable, context.scopes.find(name).kind == BindingKind::constant);
    if (!local || value.kind == OperandKind::error) {
        return;
    }
    const Place place = {.local = *local, .path = variable.placePath};
    if (std::ranges::any_of(changes, [&](const Change& change) { return change.place == place; })) {
        context.report(diagnostics::Kind::changedTwice, variable.span,
                       std::format("`{}` changes twice on this line", context.names.text(name)));
        return;
    }
    if (isListVariable(variable) || isListPart(variable)) {
        if (const std::optional<GivenList> given = givenList(place, variable, value)) {
            changes.push_back({.place = place,
                               .span = variable.span,
                               .value = given->value,
                               .givesList = true,
                               .movedFrom = given->movedFrom});
        }
        return;
    }
    if (!isValue(value)) {
        return;
    }
    if (!meets(value, variable.type)) {
        const std::string_view text = context.names.text(name);
        context.report(diagnostics::Kind::mismatchedTypes, value.span,
                       written.empty() ? std::format("`{}` is {}, but this is {}", text, describe(variable.type),
                                                     describeOperand(value))
                                       : std::format("`{}` is {}, but `{}` is {}", text, describe(variable.type),
                                                     written, describe(value.type)));
        return;
    }
    changes.push_back({.place = place, .span = variable.span, .value = widened(value, variable.type, value.span)});
}

} // namespace check
