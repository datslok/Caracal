#include "check/checker.h"

#include <format>

// Windows into a list, `u[1 .. 3]` (docs/design/intervals.md, memory.md): no number copied. A window is a look at its
// list as a call's result is one at an argument (docs/architecture/returned-lists.md), so what keeps a list alive and
// its size fixed while a look is used keeps it for a window too.

namespace check {

using program::Op;
using program::Type;

// `u[1 .. 3]`: its ends whole numbers of any type, checked against the length when the program runs. Unnamed in a
// change, `u[1 .. 3][0] = 99`, it may change its list.
Operand BodyChecker::window(const Operand& list, const Operand& ends, ElementUse use, base::Position at,
                            base::Span span) {
    if (use == ElementUse::replaced) {
        return Operand::broken(reportWindowReplaced(span), span);
    }
    const program::BuiltType& shape = context.program.types.shape(ends.type);
    if (shape.kind == program::BuiltKind::range) {
        return Operand::broken(context.reportError(diagnostics::Kind::notBuiltYet, ends.span,
                                                   "a window with a step, as in `u[0 .. 4 by 2]`, isn't built yet"),
                               span);
    }
    if (!program::isWhole(shape.element)) {
        return Operand::broken(
            context.reportError(diagnostics::Kind::mismatchedTypes, ends.span,
                                std::format("a window's ends are whole numbers, but this is {}", describe(ends.type)),
                                {{.text = "make them whole with `floor`, `round` or `trunc`"}}),
            span);
    }
    const program::InstructionId interval = materialize(ends, ends.type);
    std::vector<Operand> passed = {list};
    const std::vector<ListPlace> given = {{.variable = 0}};
    keepForResult(given, false, {list.type}, passed);
    const program::InstructionId listValue = materialize(passed.front(), list.type);
    const program::InstructionId made =
        emit({.op = Op::listWindow, .type = list.type, .first = listValue.value, .second = interval.value, .at = at});
    const Operand look = lookAtGiven(given, false, made, list.type, passed, span);
    GivenLook& windowed = givenLooks.at(look.id);
    windowed.isWindow = true;
    windowed.list = list;
    windowed.ends = interval;
    lookedParts.at(look.id).holder = changeableHolder(list);
    return look;
}

// The window a value is, if it is one.
BodyChecker::GivenLook* BodyChecker::windowLook(const Operand& value) {
    const auto found = value.kind == OperandKind::local ? givenLooks.find(value.id) : givenLooks.end();
    return found != givenLooks.end() && found->second.isWindow ? &found->second : nullptr;
}

// The list a window changes, standing where the change is written; none if it only reads. One with no name is only
// ever changed where it is written, `u[1 .. 3][0] = 99`.
std::optional<Operand> BodyChecker::windowChanging(std::uint32_t local, base::Span span) {
    const auto found = givenLooks.find(local);
    const bool changes = found != givenLooks.end() && (found->second.changes || unnamedChoices.contains(local));
    if (!changes || !found->second.isWindow) {
        return std::nullopt;
    }
    Operand list = found->second.list;
    list.span = span;
    return list;
}

// `part := mut u[1 .. 3]`: the window changes `u`, if `u` may change (the user's rule, docs/design/intervals.md).
// False if the value is no window.
bool BodyChecker::nameChangingWindow(const Operand& binding, const Operand& value) {
    GivenLook* window = windowLook(value);
    if (window == nullptr || !unnamedChoices.contains(value.id)) {
        return false;
    }
    Operand list = window->list;
    list.span = value.span;
    if (const std::expected<std::uint32_t, ErrorCause> changed = changeableLocal(list, false); !changed) {
        newBrokenLocal({.value = binding.id}, Type::nothing, binding.span.start, changed.error());
        return true;
    }
    window->changes = true;
    nameGivenLook(binding, value, std::nullopt);
    return true;
}

// A window never changes size, and its elements are replaced one at a time; giving one to a function that changes it
// is the next step (ROADMAP.md). None if the target is no window.
std::optional<ErrorCause> BodyChecker::refuseWindowChange(const Operand& target, bool resizes) {
    const GivenLook* window = windowLook(target);
    if (window == nullptr) {
        return std::nullopt;
    }
    if (resizes) {
        return context.reportError(diagnostics::Kind::windowCantResize, target.span,
                                   std::format("`{}` is a window into `{}`, so it can't change size",
                                               context.textOf(target.span), context.textOf(window->list.span)));
    }
    return reportWindowReplaced(target.span);
}

diagnostics::Reported BodyChecker::reportWindowReplaced(base::Span span) {
    return context.reportError(diagnostics::Kind::notBuiltYet, span,
                               "replacing a window's elements all at once isn't built yet; change them one by one");
}

// Whether `[ ]` holds an interval or a range, a window's ends, rather than a position.
bool BodyChecker::isWindowEnds(const std::vector<Operand>& inside) const {
    if (inside.size() != 1 || inside.front().kind == OperandKind::error || !program::isBuilt(inside.front().type)) {
        return false;
    }
    const program::BuiltKind kind = context.program.types.shape(inside.front().type).kind;
    return kind == program::BuiltKind::interval || kind == program::BuiltKind::range;
}

} // namespace check
