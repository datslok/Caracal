// `grid[i], grid[j] = grid[j], grid[i]` of lists, and of what holds some (the user's rule, docs/design/memory.md): the
// two places exchange their contents, so no list leaves its place empty and none is copied or freed. Two variables, or
// fields of them, trade as `a, b = b, a` does, each moved (moves.cpp).

#include "check/checker.h"

#include <format>

namespace check {

using program::Op;
using program::Type;

// For each of the line's targets, the number of the swap it belongs to, if any: two targets, each given what the other
// names, at least one of which its list may not leave.
std::vector<std::optional<std::size_t>> BodyChecker::findSwaps(const UnpackedLine& line) {
    std::vector<std::optional<std::size_t>> swaps(line.targets.size());
    for (std::size_t one = 0; one < line.targets.size(); ++one) {
        for (std::size_t other = one + 1; other < line.targets.size() && !swaps[one]; ++other) {
            const bool trades = !swaps[other] && namesSamePlace(line.targets[one], line.values[other]) &&
                                namesSamePlace(line.targets[other], line.values[one]);
            if (trades && (!leavesItsPlace(line.values[one]) || !leavesItsPlace(line.values[other]))) {
                swaps[one] = one;
                swaps[other] = one;
            }
        }
    }
    return swaps;
}

// Whether the target and a value holding lists are one place, as far as the line shows.
bool BodyChecker::namesSamePlace(std::uint32_t target, const Operand& value) {
    // Windows trading places aren't built yet (ROADMAP.md): each is written by itself.
    if (!holdsList(value) || !windowsOf(value).empty()) {
        return false;
    }
    const std::optional<ListPlace> place = placeOfList(value);
    if (context.node(target).kind == parse::NodeKind::targetName) {
        return place && context.textOf(context.nodeSpan(target)) == context.textOf(value.span);
    }
    if (context.node(target).kind != parse::NodeKind::targetPlace) {
        return false;
    }
    const Operand& named = targetPlaces.at(target);
    return place && holdsList(named) && placeOfList(named) == place && meeting(named, value) == Meeting::always;
}

// Whether a list is simply moved out of where it is: a variable's own or a part of one's, not one inside another list
// or one looked at. The caller's could be, but trades where it lies.
bool BodyChecker::leavesItsPlace(const Operand& list) {
    if (elementPlace(list) || list.byLook) {
        return false;
    }
    const std::uint32_t local = list.placeLocal.value_or(list.id);
    const program::Local& variable = body().locals[program::LocalId{.value = local}];
    return !variable.isLook && !variable.byAddress && roles[local] != LocalRole::parameter;
}

// Whether the target may take what `value` holds; why not, told.
bool BodyChecker::maySwap(Operand& target, Operand value) {
    // A variable still waiting for its type takes the other's.
    if (isWaiting(target)) {
        if (settleForSwap(value, std::nullopt) || settleForSwap(target, value.type)) {
            return false;
        }
    } else if (settleForSwap(target, std::nullopt) || settleForSwap(value, target.type)) {
        return false;
    }
    if (refuseIfReplacedInLoop(placeOfList(target).value(), target.span)) {
        return false;
    }
    if (!meets(value, target.type)) {
        reportMisfit(value, target.type, target.span,
                     std::format("`{}` is {}, but this is {}", context.textOf(target.span), describe(target.type),
                                 describeOperand(value)));
        return false;
    }
    return true;
}

// A place in a list still waiting settles it as a read does; a waiting variable takes the type `wanted`, if it can.
std::optional<ErrorCause> BodyChecker::settleForSwap(Operand& side, std::optional<Type> wanted) {
    if (isWaiting(side) && wanted) {
        settleAs(side.id, *wanted, side.span);
    }
    const std::uint32_t variable = placeOfList(side).value().variable;
    if (waitingLists.contains(variable)) {
        Operand whole = {.kind = OperandKind::local, .span = side.span, .type = typeOfLocal(variable), .id = variable};
        if (const std::optional<ErrorCause> told = settleWhole(whole)) {
            return told;
        }
    }
    if (side.kind == OperandKind::local) {
        side.type = typeOfLocal(side.id);
    }
    return std::nullopt;
}

// Each place by its address, the positions already read.
void BodyChecker::swapPlaces(Change& one, Change& other) {
    const ListPlace place = placeOfList(one.target).value();
    cutLooksInto(place, FlowEvent::By::replaced, one.target.span);
    // Two rows of one list are the same place to a look, told once.
    if (const ListPlace second = placeOfList(other.target).value(); second != place) {
        cutLooksInto(second, FlowEvent::By::replaced, other.target.span);
    }
    std::vector<program::InstructionId> addresses;
    for (Change* change : {&one, &other}) {
        const Operand lies = lookedAt(change->target);
        if (change->element && !lies.placePath.empty()) {
            change->writtenPart = {.local = *lies.placeLocal, .path = lies.placePath};
        }
        addresses.push_back(addressOf(lies));
    }
    emit({.op = Op::swapPlaces, .first = addresses.front().value, .second = addresses.back().value});
}

} // namespace check
