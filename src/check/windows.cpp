#include "check/checker.h"

#include <format>

// Windows into a list, `u[1 .. 3]` (docs/design/intervals.md, memory.md): no number copied. A window is a look at its
// list as a call's result is one at an argument (docs/architecture/returned-lists.md), so what keeps a list alive and
// its size fixed while a look is used keeps it for a window too.

namespace check {

using program::Op;
using program::Type;

// `u[1 .. 3]`: its ends whole numbers of any type, checked against the length when the program runs.
Operand BodyChecker::window(const Operand& list, const Operand& ends, ElementUse use, base::Position at,
                            base::Span span) {
    if (use != ElementUse::read) {
        return Operand::broken(
            context.reportError(diagnostics::Kind::notBuiltYet, span,
                                "changing a list through a window, as in `u[1 .. 3][0] = 99`, isn't built yet"),
            span);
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
    givenLooks.at(look.id).isWindow = true;
    return look;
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
