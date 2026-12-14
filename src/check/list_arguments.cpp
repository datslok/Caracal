// Lists given to a call (docs/design/parameters.md): handed over as they lie, nothing copied and nothing moved. So
// nothing the same call changes may lie in one it looks at, or hold it, whether it is another argument or changed by a
// call inside a later one.

#include "check/checker.h"

#include <format>

namespace check {

using program::Op;
using program::Type;

// What a function can't be given yet; the first parameter of a method is told by what it is called on.
std::optional<ErrorCause> BodyChecker::listArgumentNotBuiltYet(const Operand& argument, bool isReceiver, bool changes) {
    const std::optional<Type> type = typeOf(argument);
    if (isReceiver) {
        return listNotBuiltYet(argument, "calling a method of ");
    }
    if (type && context.program.types.isList(*type)) {
        return std::nullopt;
    }
    return changes ? listNotBuiltYet(argument, "giving ", " to a `mut` parameter")
                   : listNotBuiltYet(argument, "passing ", " to a function");
}

// A variable still waiting for its type takes the parameter's, or is settled as by any read.
std::optional<ErrorCause> BodyChecker::settleArgument(Operand& argument, std::optional<Type> wanted) {
    if (isWaiting(argument) && wanted && context.program.types.isList(*wanted)) {
        settleAs(argument.id, *wanted, argument.span);
    }
    return settleWhole(argument);
}

// What an argument the function looks at or changes must pass, beyond fitting its parameter.
std::optional<ErrorCause> BodyChecker::mayLook(Operand& argument, std::optional<Type> wanted, bool isReceiver,
                                               bool changes) {
    if (!holdsList(argument)) {
        return std::nullopt;
    }
    if (const std::optional<ErrorCause> told = listArgumentNotBuiltYet(argument, isReceiver, changes)) {
        return told;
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
    if (!element || list.kind != OperandKind::value) {
        return Meeting::maybe;
    }
    // Both rows as written, `fleets[0]` and the one `fleets[i][0]` lies in: the step as deep as the list is compared.
    Operand around = {.kind = OperandKind::value, .id = element->read.value};
    while (placeOfList(around)->path.size() > outer->path.size()) {
        around.id = body().instructions[program::InstructionId{.value = around.id}].first;
    }
    return sameRead({.value = around.id}, {.value = list.id});
}

// Told after `start` if the part lies in the list, or may, which only the running program knows.
std::optional<ErrorCause> BodyChecker::listAndPartApart(const std::string& start, const Operand& whole,
                                                        const Operand& part, std::vector<diagnostics::Help> help) {
    const std::string_view wholeName = context.textOf(whole.span);
    const std::string_view partName = context.textOf(part.span);
    const base::Span later = whole.span.start.value < part.span.start.value ? part.span : whole.span;
    switch (holdsList(whole) ? lyingInList(part, whole) : Meeting::never) {
    case Meeting::never:
        return std::nullopt;
    case Meeting::maybe:
        return context.reportError(
            diagnostics::Kind::notBuiltYet, later,
            std::format("whether `{}` is part of `{}` is known only when the program runs, and {}", partName, wholeName,
                        "checking that isn't built yet"));
    case Meeting::always:
        break;
    }
    const bool isSame = whole.type == part.type;
    return context.reportError(
        diagnostics::Kind::mutOverlap, later,
        start + (isSame ? sayMeeting(whole, part) : std::format("`{}` is part of `{}`", partName, wholeName)),
        std::move(help));
}

// `refuel(ships[0], ships)`: an element changed beside the list it lies in, which the call only looks at. A list
// changed beside a row of it, `addRow(grid, grid[0])`, likewise.
std::optional<ErrorCause> BodyChecker::listsLookedAtApart(const FunctionInfo& called,
                                                          const OrderedArguments& arguments) {
    struct Given {
        std::size_t parameter;
        const Operand* argument;
    };
    std::vector<Given> changed;
    std::vector<Given> lists;
    std::size_t next = 0;
    for (std::size_t index = 0; index < arguments.given.size(); ++index) {
        if (!arguments.given[index]) {
            continue;
        }
        const Operand& argument = arguments.values[next++];
        if (called.parameterMuts[index]) {
            changed.push_back({.parameter = index, .argument = &argument});
        } else if (holdsList(argument)) {
            lists.push_back({.parameter = index, .argument = &argument});
        }
    }
    for (const Given& change : changed) {
        for (const Given& list : lists) {
            const std::string start =
                std::format("`{}` changes `{}` and looks at `{}`, but here ", context.nameOf(called),
                            context.names.text(called.parameterNames[change.parameter]),
                            context.names.text(called.parameterNames[list.parameter]));
            const std::vector<diagnostics::Help> help = {
                copyOfLookedAt("to look at it as it is before the call, copy it", *list.argument)};
            std::optional<ErrorCause> told = listAndPartApart(start, *list.argument, *change.argument, help);
            if (!told && change.argument->type != list.argument->type) {
                told = listAndPartApart(start, *change.argument, *list.argument, help);
            }
            if (told) {
                return told;
            }
        }
    }
    return std::nullopt;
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
// may have moved, so neither it nor what lies in it can be used as it was looked up.
void BodyChecker::noteChangedUnread(Operand& waiting, const Operand& changed) {
    if (holdsList(waiting) && !waiting.changedBy && lyingInList(changed, waiting) != Meeting::never) {
        waiting.changedBy = changed.span;
    }
    if (!holdsList(changed) || waiting.placeLost || lyingInList(waiting, changed) == Meeting::never) {
        return;
    }
    waiting.resizedBy = changed.span;
    // A list itself, or a row, is still where it was.
    waiting.placeLost = waiting.type != changed.type;
    if (holdsList(waiting)) {
        waiting.changedBy = changed.span;
    }
}

// `xs[0] = grow(xs)`: where `xs[0]` was is known from before the call, which may have moved it.
diagnostics::Reported BodyChecker::reportResized(const Operand& lookedUp) {
    const std::string_view name = context.textOf(lookedUp.span);
    const std::string_view changed = context.textOf(*lookedUp.resizedBy);
    const std::string before = changed == name ? "it" : std::format("`{}`", name);
    return context.reportError(
        diagnostics::Kind::mutOverlap, *lookedUp.resizedBy,
        std::format("this may change the size of `{}` after {} was looked up, earlier on this line", changed, before),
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
    return context.reportError(diagnostics::Kind::mutOverlap, *list.changedBy,
                               std::format("this changes `{}` after {} was read, earlier on the same line", changed,
                                           changed == name ? "it" : std::format("`{}`", name)),
                               {{.text = "for the changed list, make the change on a line of its own first"},
                                copyOfLookedAt("for the list as it was, copy it", list)});
}

} // namespace check
