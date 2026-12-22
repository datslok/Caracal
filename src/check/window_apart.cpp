// Two windows of one list given to a call that changes one (docs/design/intervals.md): fine if they share no position,
// as two elements are. Told while compiling where the line writes the ends, else compared as the program runs.

#include "check/checker.h"

#include <algorithm>
#include <format>
#include <limits>

namespace check {

using program::Op;

// A window beside another of its type, beside a list of its type, or beside an element read by position: compared by
// position.
bool BodyChecker::isWindowPair(const Operand& one, const Operand& other) {
    if (one.type == other.type) {
        return (windowLook(one) || windowLook(other)) && holdsList(one);
    }
    return isElementBeside(one, other) || isElementBeside(other, one);
}

// `u[4]` or a look named at it, beside a window of the element's type, or one an `if` picked on every side; not a
// loop's look, which no position names.
bool BodyChecker::isElementBeside(const Operand& element, const Operand& window) {
    return !windowsOf(window).empty() && context.program.types.shape(window.type).element == element.type &&
           elementOf(element).has_value();
}

// Whether only the running program can tell the two apart; told after `start` if the line shows they meet.
std::expected<bool, ErrorCause> BodyChecker::windowsMayMeet(const std::string& start, const Operand& one,
                                                            const Operand& other, std::vector<diagnostics::Help> help) {
    const MeetingTold told = windowsMeeting(one, other);
    if (told.meeting != Meeting::always) {
        return told.meeting == Meeting::maybe;
    }
    const base::Span later = one.span.start.value < other.span.start.value ? other.span : one.span;
    return std::unexpected(
        context.reportError(diagnostics::Kind::mutOverlap, later, start + told.said, std::move(help)));
}

/*
 * Whether the two meet, as far as the line shows, and how where they do. A window beside its whole list meets it
 * whatever its ends, as an element beside its list does. A window of a window lies at a position of its list the line
 * doesn't show, so it is compared as the program runs.
 */
MeetingTold BodyChecker::windowsMeeting(const Operand& one, const Operand& other) {
    const bool inOrder = one.span.start.value < other.span.start.value;
    const Operand& first = inOrder ? one : other;
    const Operand& second = inOrder ? other : one;
    if (first.type != second.type) {
        const bool elementFirst = isElementBeside(first, second);
        return elementMeeting(elementFirst ? first : second, elementFirst ? second : first);
    }
    const GivenLook* firstWindow = windowLook(first);
    const GivenLook* secondWindow = windowLook(second);
    const Operand& firstList = firstWindow ? firstWindow->list : first;
    const Operand& secondList = secondWindow ? secondWindow->list : second;
    const Meeting lists = lyingInList(secondList, firstList);
    if (lists == Meeting::never) {
        return {.meeting = Meeting::never};
    }
    if (lists == Meeting::maybe || windowLook(firstList) || windowLook(secondList)) {
        return {.meeting = Meeting::maybe};
    }
    const auto meet = [](std::string said) { return MeetingTold{.meeting = Meeting::always, .said = std::move(said)}; };
    if (!firstWindow || !secondWindow) {
        const Operand& window = firstWindow ? first : second;
        const Operand& whole = firstWindow ? second : first;
        return meet(std::format("`{}` is part of `{}`", context.textOf(window.span), context.textOf(whole.span)));
    }
    const WrittenWindowEnds a = writtenEndsOf(firstWindow->ends);
    const WrittenWindowEnds b = writtenEndsOf(secondWindow->ends);
    const auto before = [](std::optional<std::int64_t> left, std::optional<std::int64_t> right) {
        return left && right && *left < *right;
    };
    // An empty window holds no position.
    const bool apart =
        before(a.last, a.first) || before(b.last, b.first) || before(a.last, b.first) || before(b.last, a.first);
    if (apart) {
        return {.meeting = Meeting::never};
    }
    if (!a.first || !a.last || !b.first || !b.last) {
        return {.meeting = Meeting::maybe};
    }
    const std::int64_t from = std::max(*a.first, *b.first);
    const std::int64_t to = std::min(*a.last, *b.last);
    const std::string_view list = context.textOf(firstList.span);
    const std::string shared =
        from == to ? std::format("`{}[{}]`", list, from) : std::format("`{}[{} .. {}]`", list, from, to);
    return meet(
        std::format("`{}` and `{}` both hold {}", context.textOf(first.span), context.textOf(second.span), shared));
}

// Each end written as a number, a `<` beside it counted in: `u[0 ..< 3]` ends at 2. An end at the edge of its type is
// left to the running program, which checks it against the list.
WrittenWindowEnds BodyChecker::writtenEndsOf(program::InstructionId ends) {
    const program::Instruction& interval = body().instructions[ends];
    if (interval.op != Op::makeInterval) {
        return {};
    }
    const auto written = [&](std::uint32_t end, bool open, std::int64_t step) -> std::optional<std::int64_t> {
        const std::optional<std::int64_t> number = writtenWhole({.value = end});
        const bool atEdge = number && (*number == std::numeric_limits<std::int64_t>::max() ||
                                       *number == std::numeric_limits<std::int64_t>::min());
        if (!number || (open && atEdge)) {
            return std::nullopt;
        }
        return open ? *number + step : *number;
    };
    return {.first = written(interval.first, interval.openStart, 1),
            .last = written(interval.second, interval.openEnd, -1)};
}

// A position or an end written as a number; an unsigned one past the i64s, kept as its bits, is left to the run.
std::optional<std::int64_t> BodyChecker::writtenWhole(program::InstructionId value) {
    const program::Instruction& read = body().instructions[value];
    if (read.op != Op::integer) {
        return std::nullopt;
    }
    const std::int64_t number = context.program.integers[{.value = read.first}];
    return number >= 0 || program::isSigned(read.type) ? std::optional(number) : std::nullopt;
}

// `both(u[0 .. 2], u[4])`: told by the position against the ends where all three are written, as two windows are.
MeetingTold BodyChecker::elementMeeting(const Operand& element, const Operand& window) {
    const GivenLook* lone = windowLook(window);
    if (lone == nullptr) {
        // An `if` picked it: which side ran, only the running program knows.
        const bool mayMeet = std::ranges::any_of(windowsOf(window), [&](const GivenLook* side) {
            return lyingInList(element, side->list) != Meeting::never;
        });
        return {.meeting = mayMeet ? Meeting::maybe : Meeting::never};
    }
    const GivenLook& look = *lone;
    const Meeting lists = lyingInList(element, look.list);
    if (lists == Meeting::never) {
        return {.meeting = Meeting::never};
    }
    if (lists == Meeting::maybe || windowLook(look.list)) {
        return {.meeting = Meeting::maybe};
    }
    const std::optional<std::int64_t> position = writtenWhole(elementOf(element)->position);
    const WrittenWindowEnds ends = writtenEndsOf(look.ends);
    const auto before = [](std::optional<std::int64_t> left, std::optional<std::int64_t> right) {
        return left && right && *left < *right;
    };
    if (before(position, ends.first) || before(ends.last, position) || before(ends.last, ends.first)) {
        return {.meeting = Meeting::never};
    }
    if (!position || !ends.first || !ends.last) {
        return {.meeting = Meeting::maybe};
    }
    return {.meeting = Meeting::always,
            .said = std::format("`{}` is part of `{}`", context.textOf(element.span), context.textOf(window.span))};
}

// Stops the program before the call if the two windows, a window and a list, or a window and an element, share one.
// An element given to be changed is passed where it lies, its address.
void BodyChecker::checkWindowsApart(const ApartPair& pair, const std::vector<Operand>& passed,
                                    const std::vector<program::InstructionId>& addresses) {
    const Operand& first = passed[pair.first];
    const Operand& second = passed[pair.second];
    const bool isElementPair = first.type != second.type;
    const bool windowFirst = isElementPair && context.program.types.isList(first.type) &&
                             context.program.types.shape(first.type).element == second.type;
    const auto valueOf = [&](std::size_t index) {
        const bool isElement = isElementPair && (index == pair.first) != windowFirst;
        return isElement ? addresses[index] : materialize(passed[index], passed[index].type);
    };
    const Operand& window = windowFirst ? first : second;
    const Operand& element = windowFirst ? second : first;
    const std::string said =
        isElementPair ? std::format("`{}` is part of `{}`", context.textOf(element.span), context.textOf(window.span))
                      : std::format("`{}` and `{}` overlap", context.textOf(first.span), context.textOf(second.span));
    context.program.apartChecks.push_back({.before = pair.start + said});
    emit({.op = Op::checkWindowsApart,
          .first = valueOf(pair.first).value,
          .second = valueOf(pair.second).value,
          .third = static_cast<std::uint32_t>(context.program.apartChecks.size() - 1),
          .at = second.span.start});
}

} // namespace check
