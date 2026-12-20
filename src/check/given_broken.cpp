// A list or struct whose type nothing has said yet, given a value with a mistake in it, `xs.append(speed)` with no
// `speed`: what was meant may have said the type, so that nothing says it is not told too (one mistake, one message).
// It goes on waiting, as a later line may still say its type.

#include "check/checker.h"

#include <algorithm>
#include <variant>

namespace check {

// `told` is the mistake's cause; any other target is left alone.
void BodyChecker::noteGivenBroken(const Operand& target, const ErrorCause& told) {
    if (const std::optional<WaitingPlace> place = waitingPlace(target)) {
        std::optional<ErrorCause>& broken = waitingLists.at(place->local).givenBroken;
        broken = broken.value_or(told);
        return;
    }
    const std::optional<program::Type> type = typeOf(target);
    const std::optional<program::Type> standIn = type ? standInOf(asSettled(*type)) : std::nullopt;
    const auto* receipt = std::get_if<diagnostics::Reported>(&told);
    if (!standIn || receipt == nullptr) {
        return;
    }
    for (WaitingStruct& waiting : waitingStructs) {
        if (std::ranges::any_of(waiting.standIns, [&](program::Type own) { return asSettled(own) == *standIn; })) {
            waiting.givenBroken = waiting.givenBroken.value_or(*receipt);
        }
    }
}

// Whether the value's type was to come from a written one that is a mistake, `ships: List[Shp] = []`: that is told, so
// what the value holds is not asked.
bool BodyChecker::typeFromBroken(const Operand& value, std::optional<program::Type> written) {
    if (!written || !isBroken(*written)) {
        return false;
    }
    noteGivenBroken(value, context.brokenTypes.causeOf(*written));
    return hasNoType(value) || isWaiting(value);
}

// A call with a mistake in it: what it would have changed may have been given its type there.
void BodyChecker::noteCallBroken(const FunctionInfo& called, const std::vector<Operand>& arguments,
                                 const ErrorCause& told) {
    const std::size_t count = std::min(arguments.size(), called.parameterMuts.size());
    for (std::size_t index = 0; index < count; ++index) {
        if (called.parameterMuts[index]) {
            noteGivenBroken(arguments[index], told);
        }
    }
}

// `fil(xs)` or `xs.appendd(1.0)`: the function meant may change whatever it was given, and what it was called on.
Operand BodyChecker::unknownCallBroken(const Operand& callee, const std::vector<Operand>& arguments,
                                       const ErrorCause& told) {
    for (const std::vector<Operand>* given : {&callee.writtenParts, &arguments}) {
        for (const Operand& each : *given) {
            noteGivenBroken(each, told);
        }
    }
    return Operand::broken(told);
}

// `xs, n = broken`: each name and place among the targets.
void BodyChecker::noteTargetsGivenBroken(std::uint32_t target, const ErrorCause& told) {
    const parse::NodeKind kind = context.node(target).kind;
    if (kind == parse::NodeKind::targetPlace) {
        noteGivenBroken(targetPlaces.at(target), told);
    } else if (kind == parse::NodeKind::targetName) {
        const Binding binding = context.scopes.find(context.nameAt(target));
        if (binding.kind == BindingKind::local) {
            noteGivenBroken({.kind = OperandKind::local, .type = typeOfLocal(binding.id), .id = binding.id}, told);
        }
    } else if (kind != parse::NodeKind::ignoredPart) {
        for (const std::uint32_t inside : subtreeRoots(shape->subtreeBegin(target) + 1, target)) {
            noteTargetsGivenBroken(inside, told);
        }
    }
}

} // namespace check
