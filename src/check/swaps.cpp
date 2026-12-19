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
        // Only a place in a trade holds a list.
        if (takes[circle.back()] == start &&
            std::ranges::any_of(circle, [&](std::uint32_t index) { return !leavesItsPlace(line.values[index]); })) {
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
    // Windows trading places aren't built yet (ROADMAP.md): each is written by itself.
    if (!holdsList(value) || !windowsOf(value).empty()) {
        return false;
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

// Whether a list is simply moved out of where it is: a variable's own or a part of one's, not one inside another list
// or one looked at. The caller's could be, but trades where it lies.
bool BodyChecker::leavesItsPlace(const Operand& list) {
    if (elementPlace(list) || list.byLook) {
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

// All of a line's trades as one, each place by its address, the positions already read.
void BodyChecker::tradePlaces(std::vector<Change>& changes) {
    std::vector<Change*> trading;
    for (Change& change : changes) {
        if (change.trade) {
            trading.push_back(&change);
        }
    }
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
        const ListPlace place = placeOfList(change->target).value();
        if (!std::ranges::contains(cut, place)) {
            cutLooksInto(place, FlowEvent::By::replaced, change->target.span);
            cut.push_back(place);
        }
    }
    trade.stops = tradeStops(trading, trade.takes);
    for (Change* change : trading) {
        const Operand lies = lookedAt(change->target);
        if (change->element && !lies.placePath.empty()) {
            change->writtenPart = {.local = *lies.placeLocal, .path = lies.placePath};
        }
        trade.places.push_back(addressOf(lies));
    }
    context.program.trades.push_back(std::move(trade));
    emit({.op = Op::tradePlaces, .first = static_cast<std::uint32_t>(context.program.trades.size() - 1)});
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
                meeting(one, other) == Meeting::never) {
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
    return std::format("`{}` and `{}` are the same {}", context.textOf(one.span), context.textOf(other.span),
                       isWholeElement(one) && isWholeElement(other) ? "element" : "place");
}

// Stops the program where a new list is given to a place a trade writes later on the line: numbers would keep the
// trade's, but the trade would pass the new one on (the user's rule, docs/design/tuples.md). Before anything changes.
void BodyChecker::stopWhereGivenMeetsTrade(const std::vector<Change>& changes) {
    for (std::size_t later = 0; later < changes.size(); ++later) {
        for (std::size_t earlier = 0; earlier < later && changes[later].trade; ++earlier) {
            const Change& given = changes[earlier];
            const Operand& traded = changes[later].target;
            if (given.trade || !given.givesList || given.window || given.target.type != traded.type ||
                meeting(given.target, traded) == Meeting::never) {
                continue;
            }
            context.program.apartChecks.push_back({.before = saySamePlace(given.target, traded)});
            const program::InstructionId one = addressOf(lookedAt(given.target));
            const program::InstructionId other = addressOf(lookedAt(traded));
            emit({.op = Op::checkApart,
                  .first = one.value,
                  .second = other.value,
                  .third = static_cast<std::uint32_t>(context.program.apartChecks.size() - 1),
                  .at = traded.span.start});
        }
    }
}

} // namespace check
