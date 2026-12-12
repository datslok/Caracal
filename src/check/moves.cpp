// `b := a` hands a list over (the user's rule, docs/design/memory.md): its elements stay where they are, and `a` can't
// be used any more. Found once the body is finished, with what looks and changed copies ask (looks.cpp), as a later
// line, or a loop's next round, may be the use.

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

// Settles a waiting list, as the written type if there is one; a list a loop runs over stays, as the loop still reads
// it. Why it can't be moved, told.
std::optional<ErrorCause> BodyChecker::mayMove(Operand& list, base::NameId to, std::optional<Type> declared) {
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
         copyInstead(std::format("or copy it: `{} := {}.copy()`", context.names.text(to), name), list.span)});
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

void BodyChecker::noteMoved(const Operand& list, std::uint32_t to) {
    cutLooksInto(list.id, FlowEvent::By::holderMoved, list.span);
    flowEvents.push_back({.at = nextInstruction(),
                          .kind = FlowEvent::Kind::changes,
                          .item = list.id,
                          .span = list.span,
                          .by = FlowEvent::By::moved,
                          .with = to});
}

void BodyChecker::reportUsedAfterMove(const FlowEvent& move, base::Span use) {
    const std::string_view name = context.textOf(move.span);
    const std::string_view to = context.names.text(body().locals[program::LocalId{.value = move.with}].name);
    const std::uint32_t line = context.lineOf(move.span.start);
    // Used above the move, or by the move itself: in the loop's next round.
    const bool nextRound = use.start.value <= move.span.start.value;
    context.report(
        diagnostics::Kind::usedAfterMove, use,
        std::format("`{}` was moved to `{}` on line {}, {}", name, to, line,
                    nextRound ? "in an earlier round of the loop" : "so it can't be used any more"),
        {copyInstead(std::format("to keep both, copy it on line {}: `{} := {}.copy()`", line, to, name), move.span)});
}

} // namespace check
