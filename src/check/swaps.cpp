// `grid[i], grid[j] = grid[j], grid[i]` of lists, and of what holds some, two places or any number (the user's rules,
// docs/design/memory.md, tuples.md): they exchange their contents, so no list leaves its place empty and none is copied
// or freed. Variables, or fields of them, trade as `a, b = b, a` does, each moved (moves.cpp).

#include "check/checker.h"

#include <algorithm>
#include <format>

namespace check {

using program::Op;
using program::Type;

// For each of the line's targets, the trade it stands in, if any: each target given what another names, round to the
// first, at least one of which its list may not leave.
std::vector<std::optional<BodyChecker::Trading>> BodyChecker::findTrades(const UnpackedLine& line) {
    const auto count = static_cast<std::uint32_t>(line.targets.size());
    std::vector<std::optional<std::uint32_t>> takes(count);
    for (std::uint32_t index = 0; index < count; ++index) {
        for (std::uint32_t from = 0; from < count && !takes[index]; ++from) {
            if (from != index && namesSamePlace(line.targets[from], line.values[index])) {
                takes[index] = from;
            }
        }
    }
    std::vector<std::optional<Trading>> trades(count);
    for (std::uint32_t start = 0; start < count; ++start) {
        std::vector<std::uint32_t> circle = {start};
        while (takes[circle.back()] && *takes[circle.back()] != start && circle.size() < count) {
            circle.push_back(*takes[circle.back()]);
        }
        // A whole list and a window hold their elements in different ways, so they don't trade.
        const auto isWindow = [&](std::uint32_t index) { return !windowsOf(line.values[index]).empty(); };
        if (takes[circle.back()] != start ||
            (std::ranges::any_of(circle, isWindow) && !std::ranges::all_of(circle, isWindow))) {
            continue;
        }
        // Only a place in a trade holds a list.
        if (std::ranges::any_of(circle, [&](std::uint32_t index) { return !leavesItsPlace(line.values[index]); })) {
            trades[start] = {.target = start, .takes = *takes[start]};
        }
    }
    return trades;
}

// Variables in a trade still waiting for their type take that of what they are given, each handing it on to the one
// given its own.
void BodyChecker::settleTrades(const UnpackedLine& line, const std::vector<std::optional<Trading>>& trades) {
    for (const std::optional<Trading>& trade : trades) {
        if (!trade || isWaiting(line.values[trade->target])) {
            continue;
        }
        Operand given = line.values[trade->target];
        if (settleForTrade(given)) {
            return;
        }
        // In a trade, each place goes to one other.
        const auto goesTo = [&](std::uint32_t place) {
            return (*std::ranges::find_if(
                        trades, [&](const std::optional<Trading>& each) { return each && each->takes == place; }))
                ->target;
        };
        for (std::uint32_t next = goesTo(trade->target); isWaiting(line.values[next]); next = goesTo(next)) {
            const Operand& variable = line.values[next];
            settleAs(variable.id, given.type, variable.span);
            if (isWaiting(variable)) {
                break;
            }
        }
    }
}

// Whether the target and a value holding lists are one place, as far as the line shows.
bool BodyChecker::namesSamePlace(std::uint32_t target, const Operand& value) {
    if (!holdsList(value)) {
        return false;
    }
    if (!windowsOf(value).empty()) {
        // One named, or one an `if` picked, by its name.
        if (context.node(target).kind == parse::NodeKind::targetName &&
            context.textOf(context.nodeSpan(target)) == context.textOf(value.span)) {
            return true;
        }
        const GivenLook* named = targetWindow(target);
        const GivenLook* given = windowLook(value);
        return named != nullptr && given != nullptr && isSameWindow(*named, *given);
    }
    const std::optional<ListPlace> place = placeOfList(value);
    if (context.node(target).kind == parse::NodeKind::targetName) {
        return place && context.textOf(context.nodeSpan(target)) == context.textOf(value.span);
    }
    if (context.node(target).kind != parse::NodeKind::targetPlace) {
        return false;
    }
    const Operand& named = targetPlaces.at(target);
    return place && holdsList(named) && placeOfList(named) == place && meeting(named, value) == Meeting::always;
}

// The window a target is, written there or named before; none for any other place, or what an `if` picked.
const BodyChecker::GivenLook* BodyChecker::targetWindow(std::uint32_t target) {
    if (context.node(target).kind == parse::NodeKind::targetPlace) {
        return windowLook(targetPlaces.at(target));
    }
    if (context.node(target).kind != parse::NodeKind::targetName) {
        return nullptr;
    }
    const Binding binding = context.scopes.find(context.nameAt(target));
    const auto found = binding.kind == BindingKind::local ? givenLooks.find(binding.id) : givenLooks.end();
    return found != givenLooks.end() && found->second.isWindow ? &found->second : nullptr;
}

// Whether two windows hold the same elements of one list, as far as the line shows.
bool BodyChecker::isSameWindow(const GivenLook& one, const GivenLook& other) {
    const GivenLook* outer = windowLook(one.list);
    const GivenLook* otherOuter = windowLook(other.list);
    if ((outer == nullptr) != (otherOuter == nullptr) || one.list.type != other.list.type) {
        return false;
    }
    const bool sameList = outer != nullptr ? isSameWindow(*outer, *otherOuter)
                                           : placeOfList(one.list) == placeOfList(other.list) &&
                                                 meeting(one.list, other.list) == Meeting::always;
    return sameList && (sameRead(one.ends, other.ends) == Meeting::always ||
                        (isSameEnd(one, other, true) && isSameEnd(one, other, false)));
}

// Written as numbers, `..< 2` is `.. 1`; else the two ends must be read alike.
bool BodyChecker::isSameEnd(const GivenLook& one, const GivenLook& other, bool first) {
    const WrittenWindowEnds numbers = writtenEndsOf(one.ends);
    const WrittenWindowEnds otherNumbers = writtenEndsOf(other.ends);
    const std::optional<std::int64_t> number = first ? numbers.first : numbers.last;
    const std::optional<std::int64_t> otherNumber = first ? otherNumbers.first : otherNumbers.last;
    if (number && otherNumber) {
        return *number == *otherNumber;
    }
    const program::Instruction& interval = body().instructions[one.ends];
    const program::Instruction& otherInterval = body().instructions[other.ends];
    if (interval.op != Op::makeInterval || otherInterval.op != Op::makeInterval) {
        return false;
    }
    const bool sameOpenness =
        first ? interval.openStart == otherInterval.openStart : interval.openEnd == otherInterval.openEnd;
    return sameOpenness && sameRead({.value = first ? interval.first : interval.second},
                                    {.value = first ? otherInterval.first : otherInterval.second}) == Meeting::always;
}

// Whether a list is simply moved out of where it is: a variable's own or a part of one's, not one inside another list
// or one looked at. The caller's could be, but trades where it lies.
bool BodyChecker::leavesItsPlace(const Operand& list) {
    if (elementPlace(list) || list.byLook || !windowsOf(list).empty()) {
        return false;
    }
    const std::uint32_t local = list.placeLocal.value_or(list.id);
    const program::Local& variable = body().locals[program::LocalId{.value = local}];
    return !variable.isLook && !variable.byAddress && roles[local] != LocalRole::parameter;
}

// Whether the target may take what `value` holds; why not, told.
bool BodyChecker::mayTrade(Operand& target, Operand value) {
    if (settleForTrade(target) || settleForTrade(value)) {
        return false;
    }
    if (refuseIfReplacedInLoop(placeOfList(target).value(), target.span)) {
        return false;
    }
    if (!meets(value, target.type)) {
        reportMisfit(value, target.type, target.span,
                     std::format("`{}` is {}, but this is {}", context.textOf(target.span), describe(target.type),
                                 describeOperand(value)));
        return false;
    }
    return true;
}

// Whether the window may take what another holds, and the rows that leaves; why not, told.
std::optional<BodyChecker::WindowWrite> BodyChecker::windowTrade(Operand& target, Operand value) {
    if (!changeableLocal(target, false) || settleForTrade(target) || settleForTrade(value) ||
        refuseChangedUnread(value)) {
        return std::nullopt;
    }
    if (!meets(value, target.type)) {
        reportMisfit(value, target.type, target.span,
                     std::format("`{}` is {}, but this is {}", context.textOf(target.span), describe(target.type),
                                 describeOperand(value)));
        return std::nullopt;
    }
    std::optional<std::vector<ListPlace>> rows =
        refuseWrongLength(target, value) ? std::nullopt : rowsOverwritten(target);
    return rows ? std::optional(WindowWrite{.value = {}, .fills = false, .rows = *std::move(rows)}) : std::nullopt;
}

// A place in a list still waiting settles it as a read does.
std::optional<ErrorCause> BodyChecker::settleForTrade(Operand& side) {
    const std::uint32_t variable = placeOfList(side).value().variable;
    if (waitingLists.contains(variable)) {
        Operand whole = {.kind = OperandKind::local, .span = side.span, .type = typeOfLocal(variable), .id = variable};
        if (const std::optional<ErrorCause> told = settleWhole(whole)) {
            return told;
        }
    }
    if (side.kind == OperandKind::local) {
        side.type = typeOfLocal(side.id);
    }
    return std::nullopt;
}

// All of a line's trades as one, or all those of windows, each place by its address or the window itself, the positions
// already read.
void BodyChecker::tradePlaces(std::vector<Change*> trading, base::Position at) {
    const bool areWindows = trading.front()->window.has_value();
    program::Trade trade;
    for (const Change* change : trading) {
        const auto from = std::ranges::find_if(
            trading, [&](const Change* each) { return each->trade->target == change->trade->takes; });
        // Without it, a mistake told.
        if (from == trading.end()) {
            return;
        }
        trade.takes.push_back(static_cast<std::uint32_t>(from - trading.begin()));
    }
    // Rows of one list are the same place to a look, told once.
    std::vector<ListPlace> cut;
    for (const Change* change : trading) {
        const std::vector<ListPlace> replaced =
            areWindows ? change->window->rows : std::vector{placeOfList(change->target).value()};
        for (const ListPlace& place : replaced) {
            if (!std::ranges::contains(cut, place)) {
                cutLooksInto(place, FlowEvent::By::replaced, change->target.span);
                cut.push_back(place);
            }
        }
    }
    trade.stops = tradeStops(trading, trade.takes);
    if (areWindows) {
        trade.overlaps = tradeOverlaps(trading);
    }
    for (Change* change : trading) {
        if (areWindows) {
            trade.places.push_back(materialize(change->target, change->target.type));
            continue;
        }
        const Operand lies = lookedAt(change->target);
        if (change->element && !lies.placePath.empty()) {
            change->writtenPart = {.local = *lies.placeLocal, .path = lies.placePath};
        }
        trade.places.push_back(addressOf(lies));
    }
    context.program.trades.push_back(std::move(trade));
    emit({.op = areWindows ? Op::tradeWindows : Op::tradePlaces,
          .first = static_cast<std::uint32_t>(context.program.trades.size() - 1),
          .at = at});
}

// The pairs of windows only the running program can tell to share elements; a shared part the line shows is told.
std::vector<program::Trade::Stop> BodyChecker::tradeOverlaps(const std::vector<Change*>& trading) {
    std::vector<program::Trade::Stop> overlaps;
    for (std::uint32_t second = 1; second < trading.size(); ++second) {
        for (std::uint32_t first = 0; first < second; ++first) {
            const Operand& one = trading[first]->target;
            const Operand& other = trading[second]->target;
            if (one.type == other.type && meetingInTrade(one, other) != Meeting::never) {
                overlaps.push_back(
                    {.first = first,
                     .second = second,
                     .said = std::format("`{}` and `{}` overlap", context.textOf(one.span), context.textOf(other.span)),
                     .at = other.span.start});
            }
        }
    }
    return overlaps;
}

Meeting BodyChecker::meetingInTrade(const Operand& one, const Operand& other) {
    return windowsOf(one).empty() ? meeting(one, other) : windowsMeeting(one, other).meeting;
}

// The places to compare while running: two that may be one, each taken by a target nothing later on the line need
// overwrite, so one list would be wanted twice and another nowhere (the user's rule, docs/design/tuples.md).
std::vector<program::Trade::Stop> BodyChecker::tradeStops(const std::vector<Change*>& trading,
                                                          const std::vector<std::uint32_t>& takes) {
    std::vector<program::Trade::Stop> stops;
    // Where one target takes the other and that one a later place, the two taken being one overwrites the other.
    const auto isOverwritten = [&](std::uint32_t one, std::uint32_t other) {
        return takes[one] == other && takes[other] > other;
    };
    for (std::uint32_t second = 1; second < takes.size(); ++second) {
        for (std::uint32_t first = 0; first < second; ++first) {
            const Operand& one = trading[std::min(takes[first], takes[second])]->target;
            const Operand& other = trading[std::max(takes[first], takes[second])]->target;
            if (isOverwritten(first, second) || isOverwritten(second, first) || one.type != other.type ||
                meetingInTrade(one, other) == Meeting::never) {
                continue;
            }
            stops.push_back(
                {.first = first, .second = second, .said = saySamePlace(one, other), .at = other.span.start});
        }
    }
    return stops;
}

std::string BodyChecker::saySamePlace(const Operand& one, const Operand& other) {
    const auto isWholeElement = [&](const Operand& place) {
        const std::optional<ElementPlace> element = elementPlace(place);
        return element && element->path.empty();
    };
    const std::string_view kind = !windowsOf(one).empty()                        ? "window"
                                  : isWholeElement(one) && isWholeElement(other) ? "element"
                                                                                 : "place";
    return std::format("`{}` and `{}` are the same {}", context.textOf(one.span), context.textOf(other.span), kind);
}

// Stops the program where a new value is given to a place a trade writes later on the line: numbers would keep the
// trade's, but the trade would pass the new one on (the user's rule, docs/design/tuples.md). Windows trade by
// themselves, so one meeting a row that trades stops too. Before anything changes.
void BodyChecker::stopWhereGivenMeetsTrade(const std::vector<Change>& changes) {
    for (std::size_t later = 0; later < changes.size(); ++later) {
        for (std::size_t earlier = 0; earlier < later; ++earlier) {
            const Change& given = changes[earlier];
            const Change& traded = changes[later];
            const bool tradeTogether = given.trade && given.window.has_value() == traded.window.has_value();
            if (traded.trade && !tradeTogether) {
                stopWhereTheyMeet(given.target, traded.target);
            }
        }
    }
}

void BodyChecker::stopWhereTheyMeet(const Operand& earlier, const Operand& traded) {
    const bool besideWindow = !windowsOf(earlier).empty() || !windowsOf(traded).empty();
    if (besideWindow) {
        if (placesMeeting(earlier, traded).meeting == Meeting::never) {
            return;
        }
        const std::string_view first = context.textOf(earlier.span);
        const std::string_view second = context.textOf(traded.span);
        const std::string said = windowsOf(earlier).empty()  ? std::format("`{}` is part of `{}`", first, second)
                                 : windowsOf(traded).empty() ? std::format("`{}` is part of `{}`", second, first)
                                                             : std::format("`{}` and `{}` overlap", first, second);
        context.program.apartChecks.push_back({.before = said});
    } else {
        if (!holdsList(earlier) || earlier.type != traded.type || meeting(earlier, traded) == Meeting::never) {
            return;
        }
        context.program.apartChecks.push_back({.before = saySamePlace(earlier, traded)});
    }
    const program::InstructionId one = blockToCompare(earlier);
    const program::InstructionId other = blockToCompare(traded);
    emit({.op = besideWindow ? Op::checkWindowsApart : Op::checkApart,
          .first = one.value,
          .second = other.value,
          .third = static_cast<std::uint32_t>(context.program.apartChecks.size() - 1),
          .at = traded.span.start});
}

// A window as it is; any other place by its address.
program::InstructionId BodyChecker::blockToCompare(const Operand& place) {
    return windowsOf(place).empty() ? addressOf(lookedAt(place)) : materialize(place, place.type);
}

} // namespace check
