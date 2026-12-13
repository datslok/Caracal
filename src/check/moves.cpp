// `b := a` and `b = a` hand a list over (the user's rule, docs/design/memory.md): its elements stay where they are, and
// `a` can't be read until `=` gives it a new one. Found once the body is finished, with what looks and changed copies
// ask (looks.cpp), as a later line, or a loop's next round, may be the use.

#include "check/checker.h"

#include <format>

namespace check {

using program::Op;
using program::Type;

namespace {

// The help that writes `.copy()` after the list moved at `list`.
diagnostics::Help copyInstead(std::string text, base::Span list) {
    const base::Span after = {.start = {.value = list.start.value + list.length}, .length = 0};
    return {.text = std::move(text), .fix = diagnostics::Fix{.edits = {{.span = after, .text = ".copy()"}}}};
}

} // namespace

bool BodyChecker::isListVariable(const Operand& value) const {
    return value.kind == OperandKind::local && context.program.types.isList(value.type);
}

program::Type BodyChecker::typeOfLocal(std::uint32_t local) {
    return body().locals[program::LocalId{.value = local}].type;
}

// `target` is the line's start, `b :=` or `b =`. Settles a waiting list, as the type it must have if there is one; a
// list a loop runs over stays, as the loop still reads
// it. Why it can't be moved, told.
std::optional<ErrorCause> BodyChecker::mayMove(Operand& list, const std::string& target, std::optional<Type> declared) {
    if (body().locals[program::LocalId{.value = list.id}].isLook) {
        return reportMovedOut(list);
    }
    if (isWaiting(list) && declared && context.program.types.isList(*declared)) {
        settleAs(list.id, *declared, list.span);
    }
    if (const std::optional<ErrorCause> told = settleWhole(list)) {
        return told;
    }
    const Frame* loop = loopOver({.variable = storageOf(list.id)});
    if (!loop) {
        return std::nullopt;
    }
    const std::string_view name = context.textOf(list.span);
    const bool overIt = loop->loopedList->depth == 0;
    const std::string copied = std::format("{}{}{}.copy()", target, target.empty() ? "" : " ", name);
    return context.reportError(
        diagnostics::Kind::lookedInto, list.span,
        std::format("`{}` can't be moved while the loop on line {} runs over {}", name, context.lineOf(loop->at),
                    overIt ? "it" : "a list inside it"),
        {{.text = "move it after the loop"}, copyInstead(std::format("or copy it: `{}`", copied), list.span)});
}

// A list inside another stays there: moved out, it would leave a hole (the user's rule, docs/design/memory.md).
diagnostics::Reported BodyChecker::reportMovedOut(const Operand& list) {
    const std::string_view name = context.textOf(list.span);
    return context.reportError(diagnostics::Kind::movedOutOfList, list.span,
                               std::format("`{}` belongs to the list it is in, so it can't be moved out", name),
                               {copyInstead(std::format("copy it: `{}.copy()`", name), list.span)});
}

// Whether a value may be kept by what takes it: a list variable's is moved, a fresh one given over, one inside a list
// neither. Why not, told; any other value may.
std::optional<ErrorCause> BodyChecker::mayOwn(Operand& value, const std::string& target, std::optional<Type> wanted) {
    if (!typeOf(value) || !context.program.types.isList(value.type)) {
        return std::nullopt;
    }
    if (value.kind == OperandKind::local) {
        return mayMove(value, target, wanted);
    }
    return elementPlace(value) ? std::optional<ErrorCause>(reportMovedOut(value)) : std::nullopt;
}

// The value for what keeps it, which it may (mayOwn) and whose type it meets.
program::InstructionId BodyChecker::own(const Operand& value, Type type, MovedInto into,
                                        std::optional<std::uint32_t> to) {
    if (!isListVariable(value)) {
        return widened(value, type, value.span);
    }
    const program::InstructionId taken = takeList(value);
    noteMoved(value, into, to);
    return taken;
}

// A use of its own, as in `a, b := xs, xs` both names are read before the first is moved.
program::InstructionId BodyChecker::takeList(const Operand& list) {
    noteNamed(list.id, list.span);
    return emit({.op = Op::takeLocal, .type = list.type, .first = list.id});
}

// From here on the variable holds a list, also in a loop's next round, where one moved in the last is made anew.
void BodyChecker::noteListMade(std::uint32_t local, base::Span span) {
    flowEvents.push_back({.at = nextInstruction(), .kind = FlowEvent::Kind::starts, .item = local, .span = span});
}

void BodyChecker::noteMoved(const Operand& list, MovedInto into, std::optional<std::uint32_t> to) {
    cutLooksInto({.variable = storageOf(list.id)}, FlowEvent::By::holderMoved, list.span);
    flowEvents.push_back({.at = nextInstruction(),
                          .kind = FlowEvent::Kind::changes,
                          .item = list.id,
                          .span = list.span,
                          .by = FlowEvent::By::moved,
                          .with = to.value_or(0),
                          .into = into});
}

// The list `a = value` gives the variable `target`, checked to fit and not yet stored; none when it can't be, told.
// A waiting list takes the type it is given, and waits on if that says too little.
std::optional<BodyChecker::GivenList> BodyChecker::givenList(std::uint32_t target, base::Span targetSpan,
                                                             Operand value) {
    const std::string_view name = context.textOf(targetSpan);
    if (refuseIfReplacedInLoop(placeOfVariable(target), targetSpan)) {
        return std::nullopt;
    }
    if (waitingLists.contains(target) && value.kind == OperandKind::writtenList) {
        const std::expected<bool, ErrorCause> waits = waitsAfter(target, elementOf(value), value);
        if (!waits) {
            return std::nullopt;
        }
        if (*waits) {
            return GivenList{.value = makeWaitingValue(waitingLists.at(target), value)};
        }
    }
    if (!isEmptyList(value) && !isValue(value)) {
        return std::nullopt;
    }
    const std::optional<Type> wanted =
        waitingLists.contains(target) ? std::nullopt : std::optional(typeOfLocal(target));
    if (mayOwn(value, std::format("{} =", name), wanted)) {
        return std::nullopt;
    }
    if (waitingLists.contains(target)) {
        const Type given = defaultType(value);
        if (!context.program.types.isList(given)) {
            context.reportError(diagnostics::Kind::mismatchedTypes, value.span,
                                std::format("`{}` is a list, but this is {}", name, describeOperand(value)));
            return std::nullopt;
        }
        const WaitingKind element = {.known = WaitingKind::Known::type,
                                     .type = context.program.types.shape(given).element};
        if (!waitsAfter(target, element, value)) {
            return std::nullopt;
        }
    }
    const Type type = typeOfLocal(target);
    if (!meets(value, type)) {
        reportMisfit(value, type, targetSpan,
                     settledLists.contains(target)
                         ? becameText(target, value)
                         : std::format("`{}` is {}, but this is {}", name, describe(type), describeOperand(value)));
        return std::nullopt;
    }
    return GivenList{.value = own(value, type, MovedInto::assignment, target),
                     .movedFrom = isListVariable(value) ? std::optional(value.id) : std::nullopt};
}

// The variable holds its new list. A look into the old one may be used no more, told once where its line moved that
// away, as a swap does.
void BodyChecker::noteListGiven(std::uint32_t local, base::Span span, bool movedAway) {
    if (!movedAway) {
        cutLooksInto(placeOfVariable(local), FlowEvent::By::replaced, span);
    }
    // A look stays the look it was, its place now holding another list.
    if (!body().locals[program::LocalId{.value = local}].isLook) {
        noteListMade(local, span);
    }
}

void BodyChecker::reportUsedAfterMove(const FlowEvent& move, base::Span use) {
    const std::string_view name = context.textOf(move.span);
    const std::string_view to = context.names.text(body().locals[program::LocalId{.value = move.with}].name);
    const std::uint32_t line = context.lineOf(move.span.start);
    // Used above the move, or by the move itself: in the loop's next round.
    const bool nextRound = use.start.value <= move.span.start.value;
    std::string moved;
    std::string copied = std::format("{}.copy()", name);
    switch (move.into) {
    case MovedInto::definition:
        moved = std::format("to `{}`", to);
        copied = std::format("{} := {}", to, copied);
        break;
    case MovedInto::assignment:
        moved = std::format("to `{}`", to);
        copied = std::format("{} = {}", to, copied);
        break;
    case MovedInto::namedList:
        moved = std::format("into `{}`", to);
        break;
    case MovedInto::writtenList:
        moved = "into a list";
        break;
    }
    context.report(diagnostics::Kind::usedAfterMove, use,
                   std::format("`{}` was moved {} on line {}, {}", name, moved, line,
                               nextRound ? "in an earlier round of the loop" : "so it can't be used any more"),
                   {copyInstead(std::format("to keep both, copy it on line {}: `{}`", line, copied), move.span)});
}

} // namespace check
