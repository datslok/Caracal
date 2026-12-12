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
    if (isWaiting(list) && declared && context.program.types.isList(*declared)) {
        settleList(list.id, context.program.types.shape(*declared).element, list.span);
    }
    if (const std::optional<ErrorCause> told = settleWhole(list)) {
        return told;
    }
    const std::optional<base::Position> loop = loopOver(list.id);
    if (!loop) {
        return std::nullopt;
    }
    const std::string_view name = context.textOf(list.span);
    return context.reportError(
        diagnostics::Kind::lookedInto, list.span,
        std::format("`{}` can't be moved while the loop on line {} runs over it", name, context.lineOf(*loop)),
        {{.text = "move it after the loop"},
         copyInstead(std::format("or copy it: `{} {}.copy()`", target, name), list.span)});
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

void BodyChecker::noteMoved(const Operand& list, std::uint32_t to, bool replaces) {
    cutLooksInto(list.id, FlowEvent::By::holderMoved, list.span);
    flowEvents.push_back({.at = nextInstruction(),
                          .kind = FlowEvent::Kind::changes,
                          .item = list.id,
                          .span = list.span,
                          .by = FlowEvent::By::moved,
                          .with = to,
                          .replaces = replaces});
}

// The list `a = value` gives the variable `target`, checked to fit and not yet stored; none when it can't be, told.
// A waiting list takes the type it is given, and waits on if that is written whole numbers.
std::optional<BodyChecker::GivenList> BodyChecker::givenList(std::uint32_t target, base::Span targetSpan,
                                                             Operand value) {
    const std::string_view name = context.textOf(targetSpan);
    if (const std::optional<base::Position> loop = loopOver(target)) {
        context.reportError(
            diagnostics::Kind::lookedInto, targetSpan,
            std::format("`{}` can't be replaced while the loop on line {} runs over it", name, context.lineOf(*loop)),
            {{.text = "keep the new list in a variable of its own, and replace it after the loop"}});
        return std::nullopt;
    }
    const auto waiting = waitingLists.find(target);
    if (waiting != waitingLists.end() && isWaitingWritten(value)) {
        return GivenList{.value = makeWaitingValue(waiting->second, value)};
    }
    if (!isEmptyList(value) && !isValue(value)) {
        return std::nullopt;
    }
    const bool moves = isListVariable(value);
    if (moves) {
        const std::optional<Type> wanted =
            waitingLists.contains(target) ? std::nullopt : std::optional(typeOfLocal(target));
        if (mayMove(value, std::format("{} =", name), wanted)) {
            return std::nullopt;
        }
    }
    if (waitingLists.contains(target)) {
        const Type given = defaultType(value);
        if (!context.program.types.isList(given)) {
            context.reportError(diagnostics::Kind::mismatchedTypes, value.span,
                                std::format("`{}` is a list, but this is {}", name, describeOperand(value)));
            return std::nullopt;
        }
        settleList(target, context.program.types.shape(given).element, value.span);
    }
    const Type type = typeOfLocal(target);
    if (!meets(value, type)) {
        reportMisfit(value, type, targetSpan,
                     settledLists.contains(target)
                         ? becameText(target, value)
                         : std::format("`{}` is {}, but this is {}", name, describe(type), describeOperand(value)));
        return std::nullopt;
    }
    if (!moves) {
        return GivenList{.value = widened(value, type, value.span)};
    }
    const program::InstructionId taken = takeList(value);
    noteMoved(value, target, true);
    return GivenList{.value = taken, .movedFrom = value.id};
}

// The variable holds its new list. A look into the old one may be used no more, told once where its line moved that
// away, as a swap does.
void BodyChecker::noteListGiven(std::uint32_t local, base::Span span, bool movedAway) {
    if (!movedAway) {
        cutLooksInto(local, FlowEvent::By::replaced, span);
    }
    noteListMade(local, span);
}

void BodyChecker::reportUsedAfterMove(const FlowEvent& move, base::Span use) {
    const std::string_view name = context.textOf(move.span);
    const std::string_view to = context.names.text(body().locals[program::LocalId{.value = move.with}].name);
    const std::uint32_t line = context.lineOf(move.span.start);
    // Used above the move, or by the move itself: in the loop's next round.
    const bool nextRound = use.start.value <= move.span.start.value;
    context.report(diagnostics::Kind::usedAfterMove, use,
                   std::format("`{}` was moved to `{}` on line {}, {}", name, to, line,
                               nextRound ? "in an earlier round of the loop" : "so it can't be used any more"),
                   {copyInstead(std::format("to keep both, copy it on line {}: `{} {} {}.copy()`", line, to,
                                            move.replaces ? "=" : ":=", name),
                                move.span)});
}

} // namespace check
