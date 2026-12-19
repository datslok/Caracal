// A window written beside other changes on one line, `u[1 ..], n = [7, 8], 5` (docs/design/tuples.md, intervals.md):
// every value is worked out before any is written, but a window read stays where it lies.

#include "check/checker.h"

#include <algorithm>
#include <format>

namespace check {

using program::Type;

// The window's new elements, worked out and checked as `part = value` is, for `writeChange` to write; in a trade, only
// checked.
void BodyChecker::changeWindow(const Operand& target, const Operand& value, std::vector<Change>& changes,
                               std::optional<Trading> trade) {
    noteTarget(target);
    if (value.kind == OperandKind::error || refuseMixedPick(target, value) || changedAlready(target, changes) ||
        (!trade && refuseOverwrittenRead(value, changes))) {
        return;
    }
    Operand traded = target;
    std::optional<WindowWrite> write = trade ? windowTrade(traded, value) : windowWrite(target, value);
    if (!write) {
        return;
    }
    const bool moves = isListVariable(value) && windowsOf(value).empty();
    changes.push_back({.target = traded,
                       .element = std::nullopt,
                       .place = {},
                       .value = {},
                       .givesList = !write->rows.empty(),
                       .movedFrom = moves ? std::optional(value.id) : std::nullopt,
                       .trade = trade,
                       .window = std::move(write)});
}

// A window read on the line is read as it is written, so a change before it would give it the new numbers, or free the
// list it lies in: refused, also where only the running program knows whether they meet. A list moved away on the line
// may be freed with the variable it went to.
bool BodyChecker::refuseOverwrittenRead(const Operand& value, const std::vector<Change>& changes) {
    if (windowsOf(value).empty()) {
        return false;
    }
    const std::string_view name = context.textOf(value.span);
    const std::vector<diagnostics::Help> copied = {
        copyInstead(std::format("for its values from before the line, copy it: `{}.copy()`", name), value.span)};
    if (const FlowEvent* moved = movedSinceLineStart(placeOfContents(value).value())) {
        context.report(diagnostics::Kind::usedAfterMove, value.span,
                       std::format("`{}` is moved on this line, so `{}` can't be read on it too",
                                   context.textOf(moved->span), name),
                       copied);
        return true;
    }
    for (const Change& earlier : changes) {
        const Meeting met = placesMeeting(earlier.target, value).meeting;
        if (met == Meeting::never) {
            continue;
        }
        reportOverwrittenRead(value, std::format("`{}` changes", context.textOf(earlier.target.span)), met);
        return true;
    }
    return false;
}

void BodyChecker::reportOverwrittenRead(const Operand& value, const std::string& after, Meeting met) {
    const std::string_view name = context.textOf(value.span);
    context.report(
        diagnostics::Kind::mutOverlap, value.span,
        std::format("`{}` is read after {}, earlier on this line, which {} overwrite it", name, after,
                    met == Meeting::always ? "would" : "may"),
        {copyInstead(std::format("for its values from before the line, copy it: `{}.copy()`", name), value.span)});
}

// All of a line's windows trade at the first of them, so one read after it may already hold what a later target gets:
// `u[0 .. 1], v[0 .. 1], u[2 .. 3] = u[2 .. 3], u[2 .. 3], u[0 .. 1]`. Those before are told as any change is.
bool BodyChecker::refuseReadAfterTrade(const UnpackedLine& line, const std::vector<std::optional<Trading>>& trades) {
    bool begun = false;
    for (std::uint32_t index = 0; index < line.values.size(); ++index) {
        const Operand& value = line.values[index];
        if (windowsOf(value).empty()) {
            continue;
        }
        begun = begun || trades[index];
        for (const std::optional<Trading>& later : trades) {
            if (!begun || trades[index] || !later || later->takes < index) {
                continue;
            }
            // What a target takes names the target it takes it from.
            const Operand& traded = line.values[later->target];
            const Meeting met = windowsOf(traded).empty() ? Meeting::never : placesMeeting(traded, value).meeting;
            if (met != Meeting::never) {
                reportOverwrittenRead(value, "the windows trade", met);
                return true;
            }
        }
    }
    return false;
}

// Whether two places changed on a line meet, as far as it shows, at least one of them a window: windows and elements of
// one list by position, others by where they lie.
MeetingTold BodyChecker::placesMeeting(const Operand& one, const Operand& other) {
    if (one.type == other.type && holdsList(one)) {
        return windowsMeeting(one, other);
    }
    for (const auto& [window, beside] : {std::pair{&one, &other}, std::pair{&other, &one}}) {
        if (windowsOf(*window).empty()) {
            continue;
        }
        // A window in a row lies where the row does, `grid[2]` of `grid[2][0 .. 1]`.
        const GivenLook* inner = windowLook(*beside);
        const Operand& lies = inner ? inner->list : *beside;
        const std::optional<ElementLook> element = elementOf(lies);
        if (element && body().instructions[element->list].type == window->type) {
            const MeetingTold met = elementMeeting(lies, *window);
            if (met.meeting != Meeting::always) {
                return met;
            }
            return {.meeting = Meeting::always,
                    .said = std::format("`{}` is part of `{}`", context.textOf(beside->span),
                                        context.textOf(window->span))};
        }
        // A window in a list beside that whole list, or another row.
        if (holdsList(*beside) && inner == nullptr) {
            const Operand& list = windowLook(*window) ? windowLook(*window)->list : *window;
            if (lyingInList(list, *beside) == Meeting::never) {
                return {.meeting = Meeting::never};
            }
        }
    }
    const std::optional<ListPlace> first = placeOfContents(one);
    const std::optional<ListPlace> second = placeOfContents(other);
    const bool mayMeet = first && second && (mayHold(*first, *second) || mayHold(*second, *first));
    return {.meeting = mayMeet ? Meeting::maybe : Meeting::never};
}

// Whether a window and another place changed on the line may not both change, reported: they meet, or the window may
// lie in a list the line replaces. Two that only the run knows to share an element keep the last value.
bool BodyChecker::refuseBesideWindow(const Change& earlier, const Operand& target) {
    const MeetingTold told = placesMeeting(earlier.target, target);
    if (told.meeting == Meeting::never) {
        return false;
    }
    const std::string_view before = context.textOf(earlier.target.span);
    const std::string_view name = context.textOf(target.span);
    if (told.meeting == Meeting::always) {
        context.report(diagnostics::Kind::changedTwice, target.span,
                       std::format("`{}` changes twice on this line{}", name, before == name ? "" : ": " + told.said));
        return true;
    }
    const auto replacesLists = [&](const Operand& place) {
        return windowsOf(place).empty() ? holdsList(place) : !isWindowOfNumbers(place);
    };
    const auto mayLieIn = [&](const Operand& inner, const Operand& outer) {
        return replacesLists(outer) && holdsInside(placeOfContents(outer).value(), placeOfContents(inner).value());
    };
    const bool holdsIt = mayLieIn(target, earlier.target);
    if (!holdsIt && !mayLieIn(earlier.target, target)) {
        return false;
    }
    context.report(diagnostics::Kind::changedTwice, target.span,
                   std::format("`{}` gets another list on this line, so `{}` can't change on it too",
                               holdsIt ? before : name, holdsIt ? name : before));
    return true;
}

} // namespace check
