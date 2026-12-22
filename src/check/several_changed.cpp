#include "check/checker.h"

#include <algorithm>
#include <format>

namespace check {

using program::Op;
using program::Type;

/*
 * `a, b = b, a` and `xs[i], xs[j] = xs[j], xs[i]`: every position and value is worked out before anything changes, so a
 * swap swaps and `x, v = x + v, v - x` takes both from the old values (the user's rules, docs/design/tuples.md). A
 * written number takes its variable's type, as in `h = 0.5`; brackets on the left take a tuple's parts, `_` none.
 */
void BodyChecker::changeSeveral(std::uint32_t node) {
    statementReturns(false);
    const UnpackedLine line = takeUnpackedLine(node);
    reportMissingColons(node, line.targets);
    std::vector<Change> changes;
    for (std::size_t index = 0; index < line.targets.size(); ++index) {
        const std::size_t from = line.bare ? index : 0;
        if (from < line.values.size() && line.values[from].kind == OperandKind::error) {
            noteTargetsGivenBroken(line.targets[index], causeOf(line.values[from]));
        }
    }
    if (!line.bare) {
        const Operand& value = line.values.front();
        if (const UnpackedPart whole = tupleToUnpack(value)) {
            changeInto(line.targets, *whole, value.type, std::string(context.textOf(value.span)), changes);
        }
    } else if (sameCount(line)) {
        const std::vector<std::optional<Trading>> trades = findTrades(line);
        settleTrades(line, trades);
        for (std::size_t index = 0; index < line.targets.size(); ++index) {
            changeTo(line.targets[index], line.values[index], "", changes, trades[index]);
        }
        if (refuseReadAfterTrade(line, trades)) {
            return;
        }
    }
    if (movedOnLine(changes)) {
        return;
    }
    stopWhereGivenMeetsTrade(changes);
    for (Change& change : changes) {
        writeChange(change, changes, context.nodeSpan(node).start);
    }
    for (const Change& change : changes) {
        checkChange(change);
    }
}

// The places that trade are all written at the first of them, the windows at the first window; `at` is the line's `=`.
void BodyChecker::writeChange(Change& change, std::vector<Change>& changes, base::Position at) {
    const base::Span span = change.target.span;
    if (change.trade) {
        std::vector<Change*> trading;
        for (Change& each : changes) {
            if (each.trade && each.window.has_value() == change.window.has_value()) {
                trading.push_back(&each);
            }
        }
        if (trading.front() == &change) {
            tradePlaces(std::move(trading), at);
        }
        return;
    }
    if (change.window) {
        writeWindow(change.target, *change.window, at);
        return;
    }
    if (change.element) {
        if (change.givesList) {
            cutLooksInto(placeOfList(change.target).value(), FlowEvent::By::replaced, span);
        }
        change.writtenPart = writeElement(change.target, *change.element, change.value);
        return;
    }
    noteReplaced(change.place, span);
    writeTo(change.place, change.value);
    noteChangedCopy(change.place.local, span);
    if (change.givesList) {
        const bool movedAway = std::ranges::contains(changes, std::optional(change.place.local), &Change::movedFrom);
        noteListGiven(change.place, span, movedAway);
    }
}

// The structs a changed place lies in are checked, every change of the line done.
void BodyChecker::checkChange(const Change& change) {
    if (change.window) {
        noteChangedUnderNames(change.target, change.target.span);
        checkHolder(change.target, change.target.span);
    } else if (change.element) {
        checkElement(change.target, *change.element, change.writtenPart);
    } else {
        noteChangedUnderNames(change.target, change.target.span);
        checkChanged(change.place.local, change.place.path, false, change.target.span);
    }
}

// The targets take the tuple's parts in order; `written` is how the tuple is written, for messages: `pair[1]`.
void BodyChecker::changeInto(const std::vector<std::uint32_t>& targets, program::InstructionId whole, Type type,
                             const std::string& written, std::vector<Change>& changes) {
    if (!partsFit(targets, type, written)) {
        return;
    }
    for (std::uint32_t index = 0; index < targets.size(); ++index) {
        if (context.node(targets[index]).kind == parse::NodeKind::ignoredPart) {
            continue;
        }
        const Type partType = context.program.types.shape(type).parts[index];
        const program::InstructionId part =
            emit({.op = Op::tuplePart, .type = partType, .first = whole.value, .second = index});
        const Operand value = valueOperand(part, partType, spanOfTargets({targets[index]}));
        changeTo(targets[index], value, std::format("{}[{}]", written, index), changes);
    }
}

// One target takes its value: `written` is the tuple part it comes from, `pair[1]`, or empty for a value written
// on the line.
void BodyChecker::changeTo(std::uint32_t target, const Operand& value, const std::string& written,
                           std::vector<Change>& changes, std::optional<Trading> trade) {
    const parse::NodeKind kind = context.node(target).kind;
    if (kind == parse::NodeKind::ignoredPart) {
        return;
    }
    if (kind == parse::NodeKind::targetName) {
        const base::NameId name = context.nameAt(target);
        const bool namesConst = context.scopes.find(name).kind == BindingKind::constant;
        changePlace(resolve(name, context.nodeSpan(target)), namesConst, value, written, changes, trade);
        return;
    }
    if (kind == parse::NodeKind::targetPlace) {
        changePlace(targetPlaces.at(target), false, value, written, changes, trade);
        return;
    }
    if (value.kind == OperandKind::error || !isValue(value)) {
        return;
    }
    const base::Span groupSpan = spanOfTargets({target});
    const Type type = defaultType(value);
    if (!(program::isBuilt(type) && context.program.types.isTuple(type))) {
        context.report(diagnostics::Kind::mismatchedTypes, written.empty() ? value.span : groupSpan,
                       written.empty() ? std::format("only a tuple unpacks into `{}`, but this is {}",
                                                     context.textOf(groupSpan), describeOperand(value))
                                       : std::format("only a tuple unpacks into `{}`, but `{}` is {}",
                                                     context.textOf(groupSpan), written, describe(type)));
        return;
    }
    const std::string tupleWritten = written.empty() ? std::string(context.textOf(value.span)) : written;
    if (const UnpackedPart whole = wholeToUnpack(value, type)) {
        changeInto(subtreeRoots(shape->subtreeBegin(target) + 1, target), *whole, type, tupleWritten, changes);
    }
}

// A variable's, element's or part's new value, checked as `x = value` is, its type the place's.
void BodyChecker::changePlace(const Operand& named, bool namesConst, const Operand& value, const std::string& written,
                              std::vector<Change>& changes, std::optional<Trading> trade) {
    if (named.kind == OperandKind::error) {
        return;
    }
    if (windowLook(named) || pickedWindow(named)) {
        changeWindow(named, value, changes, trade);
        return;
    }
    Operand target = named;
    noteTarget(target);
    const std::optional<ElementPlace> element = elementPlace(target);
    const std::expected<std::uint32_t, ErrorCause> local = changeableLocal(target, namesConst);
    if (!local || value.kind == OperandKind::error || changedAlready(target, changes)) {
        return;
    }
    const Place place = {.local = *local, .path = target.placePath};
    if (trade) {
        if (mayTrade(target, value)) {
            changes.push_back(
                {.target = target, .element = element, .place = place, .value = {}, .givesList = true, .trade = trade});
        }
        return;
    }
    if (element) {
        // A value on the line may have settled its list since the position was read.
        target.type = body().instructions[program::InstructionId{.value = target.id}].type;
        const auto given = givenToWaiting(target, value);
        if (!given) {
            return;
        }
        if (*given) {
            changes.push_back({.target = target,
                               .element = element,
                               .place = place,
                               .value = **given,
                               .givesList = holdsList(target)});
            return;
        }
        if (holdsList(target)) {
            if (const std::optional<program::InstructionId> stored = listForElement(target, value)) {
                changes.push_back(
                    {.target = target, .element = element, .place = place, .value = *stored, .givesList = true});
            }
            return;
        }
    } else if (isListVariable(target) || isListPart(target)) {
        if (const std::optional<GivenList> given = givenList(place, target, value)) {
            changes.push_back({.target = target,
                               .element = std::nullopt,
                               .place = place,
                               .value = given->value,
                               .givesList = true,
                               .movedFrom = given->movedFrom});
        }
        return;
    }
    if (!isValue(value)) {
        return;
    }
    if (!meets(value, target.type)) {
        const std::string_view text = context.textOf(target.span);
        context.report(diagnostics::Kind::mismatchedTypes, value.span,
                       written.empty() ? std::format("`{}` is {}, but this is {}", text, describe(target.type),
                                                     describeOperand(value))
                                       : std::format("`{}` is {}, but `{}` is {}", text, describe(target.type), written,
                                                     describe(value.type)));
        return;
    }
    changes.push_back(
        {.target = target, .element = element, .place = place, .value = widened(value, target.type, value.span)});
}

// Whether the line changes it already, reported, as the line would hide which value it keeps. Two positions that only
// the running program knows to be one element keep the last value. A list replaced or traded may hold no other change:
// the old one is freed, or another's, before that is written.
bool BodyChecker::changedAlready(const Operand& target, const std::vector<Change>& changes) {
    const std::string_view name = context.textOf(target.span);
    for (const Change& earlier : changes) {
        if (!windowsOf(earlier.target).empty() || !windowsOf(target).empty()) {
            if (refuseBesideWindow(earlier, target)) {
                return true;
            }
            continue;
        }
        if (meeting(earlier.target, target) == Meeting::always) {
            const bool same = context.textOf(earlier.target.span) == name;
            context.report(diagnostics::Kind::changedTwice, target.span,
                           std::format("`{}` changes twice on this line{}", name,
                                       same ? "" : ": " + sayMeeting(earlier.target, target)));
            return true;
        }
        const ListPlace before = placeOfList(earlier.target).value();
        const ListPlace now = placeOfList(target).value();
        const bool holdsIt = earlier.givesList && holdsInside(before, now);
        const bool heldByIt = holdsList(target) && holdsInside(now, before);
        if (holdsIt || heldByIt) {
            const std::string_view other = context.textOf(earlier.target.span);
            context.report(diagnostics::Kind::changedTwice, target.span,
                           std::format("`{}` gets another list on this line, so `{}` can't change on it too",
                                       holdsIt ? other : name, holdsIt ? name : other));
            return true;
        }
    }
    return false;
}

// Whether the inner place may lie inside the outer, not be it.
bool BodyChecker::holdsInside(const ListPlace& outer, const ListPlace& inner) {
    return std::ranges::any_of(everyPlace(outer), [&](const ListPlace& whole) {
        return std::ranges::any_of(everyPlace(inner),
                                   [&](const ListPlace& part) { return whole.holds(part) && whole != part; });
    });
}

// Whether a value on the line moves away the list that a place it changes lies in, reported: the change would land in
// another variable's list.
bool BodyChecker::movedOnLine(const std::vector<Change>& changes) {
    for (const Change& change : changes) {
        // A variable's own list may go as the line gives it another.
        if (change.givesList && !change.element && !change.trade && !change.window) {
            continue;
        }
        const ListPlace place = placeOfList(change.target).value();
        if (const FlowEvent* moved = movedSinceLineStart(place)) {
            const std::string_view list = context.textOf(moved->span);
            context.report(diagnostics::Kind::usedAfterMove, change.target.span,
                           std::format("`{}` is moved on this line, so `{}` can't change on it too", list,
                                       context.textOf(change.target.span)),
                           {{.text = std::format("to keep both, write `{}.copy()`", list)}});
            return true;
        }
    }
    return false;
}

// Where the line moved away the list a place lies in, if it did.
const FlowEvent* BodyChecker::movedSinceLineStart(const ListPlace& place) {
    const std::size_t start = std::min(lineEvents, flowEvents.size());
    const auto moved = std::find_if(
        flowEvents.begin() + static_cast<std::ptrdiff_t>(start), flowEvents.end(), [&](const FlowEvent& event) {
            return event.kind == FlowEvent::Kind::changes && event.by == FlowEvent::By::moved &&
                   mayHold(placeOfPart({.local = event.item, .path = event.path}), place);
        });
    return moved == flowEvents.end() ? nullptr : &*moved;
}

} // namespace check
