#include "check/checker.h"

#include <algorithm>
#include <format>

// Windows into a list, `u[1 .. 3]` (docs/design/intervals.md, memory.md): no number copied. A window is a look at its
// list as a call's result is one at an argument (docs/architecture/returned-lists.md), so what keeps a list alive and
// its size fixed while a look is used keeps it for a window too.

namespace check {

using program::Op;
using program::Type;

// `u[1 .. 3]`: its ends whole numbers of any type, checked against the length when the program runs. Unnamed in a
// change, `u[1 .. 3][0] = 99`, it may change its list.
Operand BodyChecker::window(const Operand& list, const Operand& ends, base::Position at, base::Span span) {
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

// A window, or one an `if` picked on every side, holding no lists: a function it is given can't move its elements, as
// one that would grow it is refused (window_calls.cpp).
bool BodyChecker::isWindowOfNumbers(const Operand& value) {
    if (value.kind != OperandKind::local ||
        context.program.types.holdsList(context.program.types.shape(value.type).element)) {
        return false;
    }
    return std::ranges::all_of(pickedFrom(value.id), [&](std::uint32_t branch) {
        const auto found = givenLooks.find(branch);
        return found != givenLooks.end() && found->second.isWindow;
    });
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
// False if the value is no window. `mutAt`, where `mut` is written, is for a fix leaving it out.
bool BodyChecker::nameChangingWindow(const Operand& binding, const Operand& value, base::Position mutAt) {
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
    lookedParts.at(value.id).mutAt = mutAt;
    nameGivenLook(binding, value, std::nullopt);
    return true;
}

// The first side of an `if` that picked a window; none if no side is one.
const BodyChecker::GivenLook* BodyChecker::pickedWindow(const Operand& value) {
    if (value.kind != OperandKind::local || !pickedLooks.contains(value.id)) {
        return nullptr;
    }
    for (const std::uint32_t branch : pickedFrom(value.id)) {
        if (const auto found = givenLooks.find(branch); found != givenLooks.end() && found->second.isWindow) {
            return &found->second;
        }
    }
    return nullptr;
}

// A window never changes size, nor what an `if` picked with a window on one side. None if the target is neither.
std::optional<ErrorCause> BodyChecker::refuseWindowResized(const Operand& target) {
    const GivenLook* window = windowLook(target);
    const GivenLook* picked = window == nullptr ? pickedWindow(target) : nullptr;
    if (window == nullptr && picked == nullptr) {
        return std::nullopt;
    }
    const std::string_view name = context.textOf(target.span);
    return context.reportError(diagnostics::Kind::windowCantResize, target.span,
                               window != nullptr
                                   ? std::format("`{}` is a window into `{}`, so it can't change size", name,
                                                 context.textOf(window->list.span))
                                   : std::format("`{}` may be a window into `{}`, so it can't change size", name,
                                                 context.textOf(picked->list.span)));
}

// `u[1 .. 3] = [7, 8, 9]` and `part = [7, 8, 9]` overwrite the window's elements, the list keeping its size; one value
// of its element type, `u[1 .. 3] = 0`, fills it (the user's rules, docs/design/intervals.md).
void BodyChecker::writeIntoWindow(std::uint32_t node, const Operand& target, Operand value) {
    if (!changeableLocal(target, false)) {
        return;
    }
    const bool givesList = value.kind == OperandKind::writtenList ||
                           (typeOf(value) && context.program.types.isList(value.type) && meets(value, target.type));
    if (givesList) {
        writeListIntoWindow(target, std::move(value), context.nodeSpan(node).start);
        return;
    }
    fillWindow(target, value);
}

// The given list moves in, its elements the window's; a window of the same list is read in place, as if copied first
// where the two overlap. A list of lists' rows belong to it, so none is read from a window of one.
void BodyChecker::writeListIntoWindow(const Operand& target, Operand value, base::Position at) {
    const std::string name(context.textOf(target.span));
    settleMeeting(target.type, value, value.span);
    const bool readsWindow = windowLook(value) != nullptr;
    if ((!mayBecome(value, target.type) && !isValue(value)) ||
        (!readsWindow && mayOwn(value, name + " =", target.type))) {
        return;
    }
    if (!meets(value, target.type)) {
        reportMisfit(value, target.type, target.span,
                     std::format("`{}` is {}, but this is {}", name, describe(target.type), describeOperand(value)));
        return;
    }
    const std::optional<std::int64_t> windowLength = writtenLength(target);
    const std::optional<std::int64_t> givenLength = writtenLength(value);
    if (windowLength && givenLength && *windowLength != *givenLength) {
        context.reportError(
            diagnostics::Kind::windowLengthMismatch, value.span,
            std::format("the window holds {} elements, but the list written in has {}", *windowLength, *givenLength));
        return;
    }
    const bool holdsRows = context.program.types.holdsList(context.program.types.shape(target.type).element);
    std::optional<ListPlace> rows = placeOfList(windowLook(target)->list);
    if (holdsRows && rows) {
        rows->path.push_back(ListPlace::anElement);
        if (refuseIfReplacedInLoop(*rows, target.span)) {
            return;
        }
    }
    if (holdsRows && readsWindow) {
        const std::string_view rowsName = context.textOf(value.span);
        context.reportError(diagnostics::Kind::movedOutOfList, value.span,
                            std::format("the elements of `{}` belong to `{}`, so they can't be moved out", rowsName,
                                        context.textOf(windowLook(value)->list.span)),
                            {copyInstead(std::format("copy them: `{}.copy()`", rowsName), value.span)});
        return;
    }
    const program::InstructionId given =
        readsWindow ? materialize(value, target.type) : own(value, target.type, MovedInto::assignment, name);
    const program::InstructionId window = materialize(target, target.type);
    emit({.op = Op::writeWindow, .first = window.value, .second = given.value, .at = at});
    if (holdsRows && rows) {
        cutLooksInto(*rows, FlowEvent::By::replaced, target.span);
    }
    checkHolder(target, target.span);
}

// One value written into each element; one holding a list would be copied into each, which only `.copy()` does.
void BodyChecker::fillWindow(const Operand& target, const Operand& value) {
    const Type element = context.program.types.shape(target.type).element;
    const std::string_view name = context.textOf(target.span);
    if (!isValue(value) && !mayBecome(value, element)) {
        return;
    }
    if (!meets(value, element)) {
        reportMisfit(value, element, target.span,
                     std::format("`{}` holds {}, but this is {}", name, describe(element), describeOperand(value)));
        return;
    }
    if (context.program.types.holdsList(element)) {
        const std::string_view given = context.textOf(value.span);
        context.reportError(
            diagnostics::Kind::windowFillCopies, value.span,
            std::format(
                "filling `{}` with `{}` would copy it into each place, but a big value is copied only by `.copy()`",
                name, given),
            {{.text = std::format("write a list of them, or fill it in a loop: `for x in mut {} do x = {}.copy()`",
                                  name, given)}});
        return;
    }
    const program::InstructionId filled = widened(value, element, value.span);
    const program::InstructionId window = materialize(target, target.type);
    emit({.op = Op::fillWindow, .first = window.value, .second = filled.value});
    checkHolder(target, target.span);
}

// A window's length or a list's, where the line writes it.
std::optional<std::int64_t> BodyChecker::writtenLength(const Operand& value) {
    if (value.kind == OperandKind::writtenList) {
        return static_cast<std::int64_t>(value.writtenParts.size());
    }
    if (const GivenLook* window = windowLook(value)) {
        const WrittenWindowEnds ends = writtenEndsOf(*window);
        if (!ends.first || !ends.last) {
            return std::nullopt;
        }
        return std::max<std::int64_t>(*ends.last - *ends.first + 1, 0);
    }
    if (value.kind != OperandKind::value) {
        return std::nullopt;
    }
    const program::Instruction& made = body().instructions[program::InstructionId{.value = value.id}];
    return made.op == Op::makeList ? std::optional<std::int64_t>(made.second) : std::nullopt;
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
