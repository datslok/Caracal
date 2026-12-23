// A new list given back by a function (the user's rule, docs/design/returned-lists.md): handed to the caller as a move
// is, its elements staying where they are. One whose type nothing says yet, `return []`, waits for a `return` that
// does, as a written number does (returns.cpp).

#include "check/checker.h"

#include <algorithm>
#include <format>
#include <utility>

namespace check {

using program::Op;
using program::Type;

// Whether the value may be the caller's from here on: a variable's, or a part of one, is moved, also while a loop runs
// over it, as the loop ends here. `wanted` is what the function gives, if known, which a waiting list takes. Why not,
// told.
std::optional<ErrorCause> BodyChecker::mayGiveBack(Operand& value, std::optional<Type> wanted) {
    if (!holdsList(value)) {
        return std::nullopt;
    }
    if (wanted) {
        settleMeeting(*wanted, value, value.span);
    }
    if (const std::optional<ErrorCause> told = refuseChangedUnread(value)) {
        return told;
    }
    if (isWaiting(value) && wanted && context.program.types.isList(*wanted)) {
        settleAs(value.id, *wanted, value.span);
        value.type = typeOfLocal(value.id);
    }
    if (const UnnamedChoice* choice = lookedChoice(value)) {
        std::vector<Operand> places = choice->places;
        for (Operand& place : places) {
            if (const std::optional<ErrorCause> told = mayGiveBack(place, wanted)) {
                return told;
            }
        }
        return std::nullopt;
    }
    const std::optional<ListPlace> place = placeOfList(value);
    if (place) {
        HandedOver found;
        gatherHanded(*place, found);
        if (!found.looked.empty() || comesFromGiven(*place)) {
            return mayGiveInputBack(value);
        }
    }
    if (!isListVariable(value) && !isListPart(value)) {
        return elementPlace(value) ? std::optional<ErrorCause>(reportMovedOut(value)) : std::nullopt;
    }
    const std::uint32_t local = value.placeLocal.value_or(value.id);
    const bool isLook = value.byLook || body().locals[program::LocalId{.value = local}].isLook;
    return isLook ? std::optional<ErrorCause>(reportMovedOut(value)) : std::nullopt;
}

// The value for the caller, which it may have (mayGiveBack) and whose type it meets. Nothing in the body runs after it,
// so unlike another move it needs no note of what can't be used any more.
program::InstructionId BodyChecker::giveBack(const Operand& value, Type type) {
    // A number turned into another type, or a tuple's names joined, is a new one.
    if (context.program.types.holdsList(type) || (givesPlaces() && context.isSameButNames(value.type, type))) {
        HandedOver found;
        const bool isEarly = std::ranges::any_of(earlyCalls, [&](const EarlyCall& call) {
            return call.result == value.id && !value.placeLocal && value.kind == OperandKind::value;
        });
        const std::optional<ListPlace> place = isWaiting(value) ? std::nullopt : placeOfList(value);
        if (isEarly || (place && gatherHanded(*place, found) && (!found.looked.empty() || comesFromGiven(*place)))) {
            return giveInputBack(value, std::move(found));
        }
        noteGivesNew();
    } else if (givesPlaces()) {
        noteGivesNew();
    }
    if (!isListVariable(value) && !isListPart(value)) {
        return own(value, type, MovedInto::definition);
    }
    const program::InstructionId taken = takeList(value);
    if (isWaiting(value)) {
        noteWaitingRead(value.id, taken);
    }
    return widened(valueOperand(taken, value.type, value.span), type, value.span);
}

// `return []`, or `return row` of a list still waiting, in a function whose type no `return` said yet: given back as
// the type it would have alone, and retyped once it settles.
void BodyChecker::returnWaiting(const Operand& value) {
    Operand list = value;
    if (value.kind == OperandKind::writtenList) {
        const program::LocalId local = addWaitingList({}, value.span, value);
        list = {.kind = OperandKind::local, .span = value.span, .type = typeOfLocal(local.value), .id = local.value};
    }
    const program::InstructionId taken = giveBack(list, list.type);
    const program::InstructionId returned = emit({.op = Op::returnValue, .type = list.type, .first = taken.value});
    noteWaitingRead(list.id, returned);
    pendingReturns.push_back(
        {.constant = value, .value = taken, .returnInstruction = returned, .waitingList = list.id});
    noteReturnGuess();
}

// The type the lists returned so far take together, none while nothing says what they hold or if they clash.
std::optional<Type> BodyChecker::pendingListGuess() {
    std::vector<Binding> lists;
    for (const PendingReturn& pending : pendingReturns) {
        if (pending.waitingList) {
            lists.push_back(
                {.kind = BindingKind::local, .id = *pending.waitingList, .definedAt = pending.constant.span.start});
        }
    }
    const std::optional<BranchesKind> together = kindOfBranches(lists);
    return together ? knownAlone(together->kind) : typeOfLocal(lists.front().id);
}

// The function gives a `type`, as the return `at` says: a list returned before takes it.
void BodyChecker::settlePendingList(const PendingReturn& pending, Type type, base::Span at) {
    const std::uint32_t local = *pending.waitingList;
    if (waitingLists.contains(local) && fits(writtenSoFar(local, pending.constant.span), type)) {
        settleAs(local, type, at);
    }
    if (!waitingLists.contains(local) && typeOfLocal(local) == type) {
        return;
    }
    const diagnostics::Reported told = reportPendingDiffers(pending, type);
    if (waitingLists.contains(local)) {
        breakWaiting(local, told);
    }
}

// At the body's end no `return` says what the lists hold, or one gives another thing altogether: told at the first, its
// uses and the function's calls silent.
void BodyChecker::reportUntypedReturns() {
    const auto other = std::ranges::find_if(pendingReturns, [](const PendingReturn& one) { return !one.waitingList; });
    if (other != pendingReturns.end()) {
        const Operand number = other->constant;
        settleReturnType(defaultType(number), number.span);
        return;
    }
    // One given a mistake may have said it.
    for (const PendingReturn& pending : pendingReturns) {
        const auto waiting = pending.waitingList ? waitingLists.find(*pending.waitingList) : waitingLists.end();
        if (!brokenReturn && waiting != waitingLists.end()) {
            brokenReturn = waiting->second.givenBroken;
        }
    }
    for (const PendingReturn& pending : pendingReturns) {
        if (!pending.waitingList || !waitingLists.contains(*pending.waitingList)) {
            continue;
        }
        if (!brokenReturn) {
            const std::string_view name = context.nameOf(*info);
            const std::string message =
                std::format("nothing says what the list `{}` gives back holds, so its type is unknown", name);
            std::vector<diagnostics::Help> help;
            if (!info->isUnnamed) {
                help.push_back({.text = "write what it gives after `->`, as in `-> List[f64]`"});
            }
            brokenReturn = context.reportError(diagnostics::Kind::listTypeUnknown, pending.constant.span, message,
                                               std::move(help));
        }
        breakWaiting(*pending.waitingList, *brokenReturn);
    }
    pendingReturns.clear();
}

} // namespace check
