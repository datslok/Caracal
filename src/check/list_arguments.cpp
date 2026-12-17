// Lists given to a call (docs/design/parameters.md): handed over as they lie, nothing copied and nothing moved. So
// nothing the same call changes may lie in one it looks at, or hold it, whether it is another argument or changed by a
// call inside a later one.

#include "check/checker.h"

#include <algorithm>
#include <format>
#include <stdexcept>

namespace check {

using program::Op;
using program::Type;

// A variable still waiting for its type takes the parameter's, or is settled as by any read.
std::optional<ErrorCause> BodyChecker::settleArgument(Operand& argument, std::optional<Type> wanted) {
    if (isWaiting(argument) && wanted && context.program.types.isList(*wanted)) {
        settleAs(argument.id, *wanted, argument.span);
    }
    return settleWhole(argument);
}

// What an argument the function looks at or changes must pass, beyond fitting its parameter.
std::optional<ErrorCause> BodyChecker::mayLook(Operand& argument, std::optional<Type> wanted, bool changes) {
    if (!holdsList(argument)) {
        return std::nullopt;
    }
    // A list to change is the caller's own as it is when the call starts.
    if (const std::optional<ErrorCause> told = changes ? std::nullopt : refuseChangedUnread(argument)) {
        return told;
    }
    return settleArgument(argument, wanted);
}

// The help that copies a list an argument looks at; one an `if` picks needs brackets around it first.
diagnostics::Help BodyChecker::copyOfLookedAt(std::string_view why, const Operand& list) {
    const std::string_view name = context.textOf(list.span);
    if (!lookedChoice(list) || name.starts_with('(')) {
        return copyInstead(std::format("{}: `{}.copy()`", why, name), list.span);
    }
    const base::Position end = {.value = list.span.start.value + list.span.length};
    return {.text = std::format("{}: `({}).copy()`", why, name),
            .fix = diagnostics::Fix{.edits = {{.span = {.start = list.span.start, .length = 0}, .text = "("},
                                              {.span = {.start = end, .length = 0}, .text = ").copy()"}}}};
}

// Whether a place a call changes lies in the list, as far as the line shows.
Meeting BodyChecker::lyingInList(const Operand& changed, const Operand& list) {
    const std::optional<ListPlace> outer = placeOfList(list);
    const std::optional<ListPlace> inner = placeOfList(changed);
    if (!outer || !inner || !mayHold(*outer, *inner)) {
        return Meeting::never;
    }
    const std::optional<ElementPlace> element = elementPlace(changed);
    const bool throughItsName =
        element && list.kind == OperandKind::local && holderOf(*element, changed.span).id == list.id;
    if (throughItsName) {
        return Meeting::always;
    }
    if (everyPlace(*outer).size() > 1 || everyPlace(*inner).size() > 1) {
        return Meeting::maybe;
    }
    if (!outer->inList()) {
        return Meeting::always;
    }
    // Both rows, `fleets[0]` and the one `fleets[i][0]` lies in.
    return meeting(outTo(*outer, changed), list);
}

// A value read from a variable or a part of one, as that place.
Operand BodyChecker::named(const Operand& value) {
    if (value.kind != OperandKind::value || value.placeLocal) {
        return value;
    }
    const program::Instruction& read = body().instructions[program::InstructionId{.value = value.id}];
    if (read.op == Op::readLocal) {
        return {.kind = OperandKind::local, .span = value.span, .type = read.type, .id = read.first};
    }
    Operand place = value;
    if (read.op == Op::readPlace) {
        const std::span<const std::uint32_t> path = pathAt(read.second);
        place.placeLocal = read.first;
        place.placePath = {path.begin(), path.end()};
    }
    return place;
}

// The same, and an element as a look at it: what addressOf takes.
Operand BodyChecker::whereItLies(const Operand& value) {
    return elementPlace(value) ? lookedAt(value) : named(value);
}

// Whether the part, if it lies in the whole at all, is the whole or one of its own numbers, in no list's block between
// them, so that where it lies tells. An `if` may have picked either; then it must be so for each pair.
bool BodyChecker::liesByItself(const ListPlace& whole, const ListPlace& part) {
    bool isAny = false;
    for (const ListPlace& outer : everyPlace(whole)) {
        for (const ListPlace& inner : everyPlace(part)) {
            if (outer.holds(inner) && !outer.holdsByItself(inner)) {
                return false;
            }
            isAny = isAny || outer.holds(inner);
        }
    }
    return isAny;
}

// The list a place lies in, or the part of a look's place its name stands for; none around a variable's own value, or
// around what an `if` picked.
std::optional<Operand> BodyChecker::listAround(const Operand& part) {
    if (const std::optional<ElementPlace> element = elementPlace(part)) {
        const program::InstructionId list = {.value = body().instructions[element->read].first};
        return named(
            {.kind = OperandKind::value, .span = part.span, .type = body().instructions[list].type, .id = list.value});
    }
    const auto holder = lookHolders.find(part.placeLocal.value_or(part.id));
    return holder == lookHolders.end() ? std::nullopt : std::optional(named(holder->second));
}

// From a part that may lie in `whole`, list by list outwards, to the one that may be `whole` itself or a field of it;
// or to the look an `if` picked on the way. Costs a step for each list around the part, whatever they hold.
Operand BodyChecker::outTo(const ListPlace& whole, const Operand& part) {
    Operand reached = named(part);
    while (!liesByItself(whole, placeOfList(reached).value())) {
        const std::optional<Operand> around = listAround(reached);
        if (!around) {
            break;
        }
        reached = *around;
    }
    return reached;
}

// Whether only the running program knows if the part lies in the list; told after `start` if the line shows it does.
std::expected<bool, ErrorCause> BodyChecker::listAndPartMayMeet(const std::string& start, const Operand& whole,
                                                                const Operand& part,
                                                                std::vector<diagnostics::Help> help) {
    const std::string_view wholeName = context.textOf(whole.span);
    const std::string_view partName = context.textOf(part.span);
    const base::Span later = whole.span.start.value < part.span.start.value ? part.span : whole.span;
    switch (holdsList(whole) ? lyingInList(part, whole) : Meeting::never) {
    case Meeting::never:
        return false;
    case Meeting::maybe: {
        // What a call gave back may be a list it was given, and has no place of its own to compare as the program runs.
        const bool isGiven = comesFromGiven(placeOfList(whole).value()) || comesFromGiven(placeOfList(part).value());
        if (!isGiven) {
            return true;
        }
        return std::unexpected(context.reportError(
            diagnostics::Kind::mutOverlap, later,
            start + (whole.type == part.type ? std::format("`{}` may be `{}`", wholeName, partName)
                                             : std::format("`{}` may be part of `{}`", partName, wholeName)),
            std::move(help)));
    }
    case Meeting::always:
        break;
    }
    const bool isSame = whole.type == part.type;
    return std::unexpected(context.reportError(
        diagnostics::Kind::mutOverlap, later,
        start + (isSame ? sayMeeting(whole, part) : std::format("`{}` is part of `{}`", partName, wholeName)),
        std::move(help)));
}

// Stops the program before the call if the part lies in the list. The part's own address says nothing, as its list's
// elements lie in a block of their own, so the lists around it are gone out through to the one as deep as the whole.
void BodyChecker::checkPartApart(const ApartPair& pair, const std::vector<Operand>& passed,
                                 const std::vector<program::InstructionId>& addresses) {
    const Operand& whole = passed[pair.first];
    const Operand& part = passed[pair.second];
    context.program.apartChecks.push_back(
        {.before =
             std::format("{}`{}` is part of `{}`", pair.start, context.textOf(part.span), context.textOf(whole.span))});
    const program::Instruction check = {
        .op = Op::checkApart,
        .first = addresses[pair.first].value,
        .third = static_cast<std::uint32_t>(context.program.apartChecks.size() - 1),
        .at = std::max(whole.span.start, part.span.start,
                       [](base::Position one, base::Position other) { return one.value < other.value; })};
    checkOutwards(placeOfList(whole).value(), check, part);
}

// Past a look an `if` picked, the place its branch looked at goes on, for each branch that ran.
void BodyChecker::checkOutwards(const ListPlace& whole, program::Instruction check, const Operand& part) {
    const Operand reached = outTo(whole, part);
    if (liesByItself(whole, placeOfList(reached).value())) {
        check.second = addressOf(whereItLies(reached)).value;
        emit(check);
        return;
    }
    const std::uint32_t picked = reached.placeLocal.value_or(reached.id);
    if (!pickedLooks.contains(picked)) {
        throw std::logic_error("a place in a list has no list around it");
    }
    for (const std::uint32_t branch : pickedFrom(picked)) {
        const auto look = looks.find(branch);
        // A branch's own value lies in no list.
        if (look == looks.end() || !mayHold(whole, placeOfPart(look->second))) {
            continue;
        }
        const program::InstructionId ran =
            emit({.op = Op::isPicked, .type = Type::boolean, .first = picked, .second = branch});
        emit({.op = Op::ifStart, .first = ran.value});
        checkOutwards(whole, check,
                      {.kind = OperandKind::value,
                       .span = part.span,
                       .type = typeOfLocal(branch),
                       .placeLocal = look->second.local,
                       .placePath = look->second.path});
        emit({.op = Op::ifEnd});
    }
}

// `refuel(ships[0], ships)`: an element changed beside the list it lies in, which the call only looks at. A list
// changed beside a row of it, `addRow(grid, grid[0])`, likewise.
std::expected<std::vector<ApartPair>, ErrorCause> BodyChecker::listsLookedAtApart(const FunctionInfo& called,
                                                                                  const OrderedArguments& arguments) {
    struct Given {
        std::size_t parameter;
        std::size_t at;
        const Operand* argument;
    };
    std::vector<Given> changed;
    std::vector<Given> lists;
    std::size_t next = 0;
    for (std::size_t index = 0; index < arguments.given.size(); ++index) {
        if (!arguments.given[index]) {
            continue;
        }
        const std::size_t at = next++;
        const Operand& argument = arguments.values[at];
        if (called.parameterMuts[index]) {
            changed.push_back({.parameter = index, .at = at, .argument = &argument});
        } else if (holdsList(argument)) {
            lists.push_back({.parameter = index, .at = at, .argument = &argument});
        }
    }
    std::vector<ApartPair> mayMeet;
    for (const Given& change : changed) {
        for (const Given& list : lists) {
            const std::string start =
                std::format("`{}` changes {} and looks at {}, but here ", context.nameOf(called),
                            context.inputName(called, change.parameter), context.inputName(called, list.parameter));
            const std::vector<diagnostics::Help> help = {
                copyOfLookedAt("to look at it as it is before the call, copy it", *list.argument)};
            if (isWindowPair(*change.argument, *list.argument)) {
                const auto meet = windowsMayMeet(start, *change.argument, *list.argument, help);
                if (!meet) {
                    return std::unexpected(meet.error());
                }
                if (*meet) {
                    const auto [first, second] = std::minmax(list.at, change.at);
                    mayMeet.push_back({.first = first, .second = second, .start = start, .isWindows = true});
                }
                continue;
            }
            const bool isSame = change.argument->type == list.argument->type;
            const auto isIn = listAndPartMayMeet(start, *list.argument, *change.argument, help);
            const auto holds =
                isIn && !isSame ? listAndPartMayMeet(start, *change.argument, *list.argument, help) : isIn;
            if (!holds) {
                return std::unexpected(holds.error());
            }
            if (*isIn && isSame) {
                const auto [first, second] = std::minmax(list.at, change.at);
                mayMeet.push_back({.first = first, .second = second, .start = start});
            } else if (*isIn) {
                mayMeet.push_back({.first = list.at, .second = change.at, .start = start, .isPart = true});
            } else if (*holds) {
                mayMeet.push_back({.first = change.at, .second = list.at, .start = start, .isPart = true});
            }
        }
    }
    return mayMeet;
}

// A call changes these places while what the line has named before still waits to be used: what that may not be used
// for any more is noted on it, for what then uses it to refuse. A line's few names against a call's few arguments.
void BodyChecker::noteListsChangedUnread(const OrderedArguments& arguments, const FunctionInfo& called) {
    std::vector<Operand> changed;
    std::size_t next = 0;
    for (std::size_t index = 0; index < arguments.given.size(); ++index) {
        if (arguments.given[index] && called.parameterMuts[index]) {
            changed.push_back(arguments.values[next]);
        }
        next += arguments.given[index] ? 1 : 0;
    }
    for (const Operand& place : changed) {
        for (Operand& waiting : operands) {
            const bool isCalledOn = waiting.kind == OperandKind::method || waiting.kind == OperandKind::listMethod;
            noteChangedUnread(isCalledOn ? waiting.writtenParts.front() : waiting, place);
        }
        // `xs[0], n = grow(xs), 2`
        for (auto& [node, target] : targetPlaces) {
            noteChangedUnread(target, place);
        }
    }
}

// A list with the changed place in it is no longer as the line read it. Where the changed place is a list, its elements
// may have moved, so neither it nor what lies in it can be used as it was looked up. A window is compared by the list
// it lies in, as in a call (window_apart.cpp): `grid[0][3 .. 4]` beside a change to `grid[1]` never meets it.
void BodyChecker::noteChangedUnread(Operand& waiting, const Operand& changed) {
    const GivenLook* window = windowLook(waiting);
    const Operand& read = window ? window->list : waiting;
    if (holdsList(waiting) && !waiting.changedBy && lyingInList(changed, read) != Meeting::never) {
        waiting.changedBy = changed.span;
    }
    if (!holdsList(changed) || waiting.placeLost || lyingInList(read, changed) == Meeting::never) {
        return;
    }
    waiting.resizedBy = changed.span;
    waiting.resizedIsList = context.program.types.isList(changed.type);
    // A list itself, a row, or a field of a struct holding lists, is still where it was.
    const std::optional<ListPlace> place = placeOfList(waiting);
    waiting.placeLost = !place || !liesByItself(placeOfList(changed).value(), *place);
    if (holdsList(waiting)) {
        waiting.changedBy = changed.span;
    }
}

// `xs[0] = grow(xs)`: where `xs[0]` was is known from before the call, which may have moved it.
diagnostics::Reported BodyChecker::reportResized(const Operand& lookedUp) {
    const std::string_view name = context.textOf(lookedUp.span);
    const std::string_view changed = context.textOf(*lookedUp.resizedBy);
    const std::string before = changed == name ? "it" : std::format("`{}`", name);
    return context.reportError(diagnostics::Kind::mutOverlap, *lookedUp.resizedBy,
                               std::format("this may change {} `{}` after {} was looked up, earlier on this line",
                                           lookedUp.resizedIsList ? "the size of" : "the lists in", changed, before),
                               {{.text = "make the change on a line of its own first"}});
}

// `show(ships, bump(ships[0]))`: the line reads left to right, so `show` should get the list as it was, which only a
// copy would give (the user's rule, docs/design/parameters.md).
std::optional<ErrorCause> BodyChecker::refuseChangedUnread(const Operand& list) {
    if (!list.changedBy) {
        return std::nullopt;
    }
    const std::string_view name = context.textOf(list.span);
    const std::string_view changed = context.textOf(*list.changedBy);
    const std::string_view what = context.program.types.isList(list.type) ? "list" : "one";
    return context.reportError(
        diagnostics::Kind::mutOverlap, *list.changedBy,
        std::format("this changes `{}` after {} was read, earlier on the same line", changed,
                    changed == name ? "it" : std::format("`{}`", name)),
        {{.text = std::format("for the changed {}, make the change on a line of its own first", what)},
         copyOfLookedAt(std::format("for the {} as it was, copy it", what), list)});
}

} // namespace check
