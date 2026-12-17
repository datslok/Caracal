// Two windows of one list given to a call that changes one (docs/design/intervals.md): fine if they share no position,
// as two elements are. Told while compiling where the line writes the ends, else compared as the program runs.

#include "check/checker.h"

#include <algorithm>
#include <format>
#include <limits>

namespace check {

using program::Op;

// A window beside another of its type, or beside a list of its type: compared by position.
bool BodyChecker::isWindowPair(const Operand& one, const Operand& other) {
    return (windowLook(one) || windowLook(other)) && one.type == other.type && holdsList(one);
}

/*
 * Whether only the running program can tell the two apart; told after `start` if the line shows they meet. A window
 * beside its whole list is refused whatever its ends, as an element beside its list is. A window of a window lies at a
 * position of its list the line doesn't show, so it is compared as the program runs.
 */
std::expected<bool, ErrorCause> BodyChecker::windowsMayMeet(const std::string& start, const Operand& one,
                                                            const Operand& other, std::vector<diagnostics::Help> help) {
    const bool inOrder = one.span.start.value < other.span.start.value;
    const Operand& first = inOrder ? one : other;
    const Operand& second = inOrder ? other : one;
    const GivenLook* firstWindow = windowLook(first);
    const GivenLook* secondWindow = windowLook(second);
    const Operand& firstList = firstWindow ? firstWindow->list : first;
    const Operand& secondList = secondWindow ? secondWindow->list : second;
    const Meeting lists = lyingInList(secondList, firstList);
    if (lists == Meeting::never) {
        return false;
    }
    if (lists == Meeting::maybe || windowLook(firstList) || windowLook(secondList)) {
        return true;
    }
    const auto refuse = [&](const std::string& said) {
        return std::unexpected(
            context.reportError(diagnostics::Kind::mutOverlap, second.span, start + said, std::move(help)));
    };
    if (!firstWindow || !secondWindow) {
        const Operand& window = firstWindow ? first : second;
        const Operand& whole = firstWindow ? second : first;
        return refuse(std::format("`{}` is part of `{}`", context.textOf(window.span), context.textOf(whole.span)));
    }
    const WrittenWindowEnds a = writtenEndsOf(*firstWindow);
    const WrittenWindowEnds b = writtenEndsOf(*secondWindow);
    const auto before = [](std::optional<std::int64_t> left, std::optional<std::int64_t> right) {
        return left && right && *left < *right;
    };
    // An empty window holds no position.
    const bool apart =
        before(a.last, a.first) || before(b.last, b.first) || before(a.last, b.first) || before(b.last, a.first);
    if (apart) {
        return false;
    }
    if (!a.first || !a.last || !b.first || !b.last) {
        return true;
    }
    const std::int64_t from = std::max(*a.first, *b.first);
    const std::int64_t to = std::min(*a.last, *b.last);
    const std::string_view list = context.textOf(firstList.span);
    const std::string shared =
        from == to ? std::format("`{}[{}]`", list, from) : std::format("`{}[{} .. {}]`", list, from, to);
    return refuse(
        std::format("`{}` and `{}` both hold {}", context.textOf(first.span), context.textOf(second.span), shared));
}

// Each end written as a number, a `<` beside it counted in: `u[0 ..< 3]` ends at 2. An end at the edge of its type is
// left to the running program, which checks it against the list.
WrittenWindowEnds BodyChecker::writtenEndsOf(const GivenLook& window) {
    const program::Instruction& interval = body().instructions[window.ends];
    if (interval.op != Op::makeInterval) {
        return {};
    }
    const auto written = [&](std::uint32_t end, bool open, std::int64_t step) -> std::optional<std::int64_t> {
        const program::Instruction& value = body().instructions[program::InstructionId{.value = end}];
        if (value.op != Op::integer) {
            return std::nullopt;
        }
        const std::int64_t number = context.program.integers[{.value = value.first}];
        // An unsigned end past the i64s is kept as its bits.
        const bool fits = number >= 0 || program::isSigned(value.type);
        const bool atEdge =
            number == std::numeric_limits<std::int64_t>::max() || number == std::numeric_limits<std::int64_t>::min();
        if (!fits || (open && atEdge)) {
            return std::nullopt;
        }
        return open ? number + step : number;
    };
    return {.first = written(interval.first, interval.openStart, 1),
            .last = written(interval.second, interval.openEnd, -1)};
}

// Stops the program before the call if the two windows, or a window and a list, hold one element.
void BodyChecker::checkWindowsApart(const ApartPair& pair, const std::vector<Operand>& passed) {
    const Operand& first = passed[pair.first];
    const Operand& second = passed[pair.second];
    context.program.apartChecks.push_back(
        {.before = std::format("{}`{}` and `{}` overlap", pair.start, context.textOf(first.span),
                               context.textOf(second.span))});
    emit({.op = Op::checkWindowsApart,
          .first = materialize(first, first.type).value,
          .second = materialize(second, second.type).value,
          .third = static_cast<std::uint32_t>(context.program.apartChecks.size() - 1),
          .at = second.span.start});
}

} // namespace check
