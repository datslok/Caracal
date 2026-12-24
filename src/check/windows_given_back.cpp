// A window or a struct a function gives back, `middle(u)[0] = 99` and `pick(fleet, 1).fuel = 9` (the user's rule,
// docs/design/returned-lists.md). A struct is given by where it lies, so a change only has to ask the arguments it may
// lie in (docs/architecture/returned-lists.md). Where every `return` gives a window into something given `mut`, the
// call's result is a window into the list it lies in; where that may be one of several, over all of what the call gave,
// whose changes are ones of the arguments it may lie in (docs/architecture/windows.md).

#include "check/checker.h"

#include <algorithm>
#include <format>

namespace check {

using program::Op;
using program::Type;

// Whether changing the value changes what it lies in, by the permissions of each name on the way, as far as a place is
// known: an unnamed choice may where each side does.
bool BodyChecker::changesItsPlace(const Operand& value) {
    if (value.kind == OperandKind::local && pickedLooks.contains(value.id)) {
        if (!unnamedChoices.contains(value.id)) {
            return roles[value.id] == LocalRole::variable;
        }
        return std::ranges::all_of(pickedLooks.at(value.id).branches, [&](std::uint32_t branch) {
            return changesItsPlace({.kind = OperandKind::local, .type = typeOfLocal(branch), .id = branch});
        });
    }
    // One side of a choice with no name, which looks at a whole variable.
    if (value.kind == OperandKind::local && !lookedParts.contains(value.id) && roles[value.id] == LocalRole::look) {
        if (const auto side = lookHolders.find(value.id); side != lookHolders.end()) {
            return changesItsPlace(Operand(side->second));
        }
    }
    const std::uint32_t local = value.placeLocal.value_or(value.id);
    if (value.placeLocal && unnamedChoices.contains(local)) {
        return changesItsPlace({.kind = OperandKind::local, .type = typeOfLocal(local), .id = local});
    }
    if (const GivenLook* given = givenLook(value); given != nullptr && roles[local] != LocalRole::variable) {
        const std::optional<Operand> list = windowChanging(value.id, value.span);
        // One named without `mut` only reads.
        return list ? changesItsPlace(*list) : !given->changed.empty() && unnamedChoices.contains(local);
    }
    if (const std::optional<ElementPlace> element = elementPlace(value)) {
        return changesItsPlace(holderOf(*element, value.span));
    }
    return changeableHolder(value).has_value();
}

// What a `return` giving back an input, or a part of one, lets the caller do with it.
void BodyChecker::noteWayBack(const Operand& value) {
    if (!copy) {
        return;
    }
    if (info->returnsMut) {
        // What it lets the caller do is said, and the `return` held to it (refuseUnsaid).
        tellHolders(value);
        return;
    }
    CopyInfo& gives = context.copies[*copy];
    if (!changesItsPlace(value)) {
        gives.givesOnlyLooks = true;
        return;
    }
    gives.givesWholes = gives.givesWholes || windowsOf(value).empty() || mayBeWhole(value);
    gives.givesWindows = gives.givesWindows || windowAmong(value) != nullptr;
    tellHolders(value);
}

// Whether a call gave back the value as a whole list, or may have, or one side of an `if` that picked it.
bool BodyChecker::mayBeWhole(const Operand& value) {
    return value.kind == OperandKind::local && std::ranges::any_of(pickedFrom(value.id), [&](std::uint32_t branch) {
               const auto found = givenLooks.find(branch);
               return found != givenLooks.end() && found->second.isWhole;
           });
}

// Whether the value, or one side of an `if` that picked it, may be a window, one a call gave back too.
bool BodyChecker::mayBeWindow(const Operand& value) {
    return value.kind == OperandKind::local && std::ranges::any_of(pickedFrom(value.id), [&](std::uint32_t branch) {
               const auto found = givenLooks.find(branch);
               return found != givenLooks.end() &&
                      ((found->second.isWindow && !found->second.isWhole) || found->second.mayBeWindow);
           });
}

// Whether all a copy gives back, its body checked, changes what it was given. A written `-> look` may give a new one.
bool BodyChecker::givesWayBack(const CopyInfo& gives) {
    return !gives.looksInto.empty() && !gives.givesNew && !gives.givesOnlyLooks;
}

// The call's result, `value`, as one the caller may change: a list by its three numbers, as a window, or anything by
// where it lies.
Operand BodyChecker::givenToChange(const Operand& value, const std::vector<ListPlace>& given,
                                   const std::vector<Operand>& passed, program::InstructionId call,
                                   const CopyInfo& gives) {
    if (context.program.types.isList(value.type) && !gives.givesPlaces) {
        return windowGivenBack(value, given, passed, call, gives);
    }
    noteWaysBack(value, given, passed, call);
    lookedParts.at(value.id).holder = changeableHolder(passed[given.front().variable]);
    return value;
}

// The call's result remembers the arguments a change to it changes, `given` being the places in them it may lie in.
void BodyChecker::noteWaysBack(const Operand& result, const std::vector<ListPlace>& given,
                               const std::vector<Operand>& passed, program::InstructionId call) {
    std::vector<InputChanged> changed;
    for (const ListPlace& place : given) {
        // In order, so a parameter's places stand together.
        if (changed.empty() || place.variable != changed.back().parameter) {
            changed.push_back({.parameter = place.variable,
                               .value = passed[place.variable],
                               .isResult = place.path.empty() && !context.program.types.isList(result.type)});
        }
    }
    GivenLook& look = givenLooks.at(result.id);
    look.changed = std::move(changed);
    look.call = call;
    if (context.checksLists) {
        std::vector<Type> inputs;
        for (const Operand& argument : passed) {
            inputs.push_back(argument.type);
        }
        look.checkedAround = checkedAround(given, inputs);
    }
}

// `s := mut pick(fleet, 1)`: the name is the struct itself, if the arguments may change. False if the value isn't one
// a call gave back so.
bool BodyChecker::nameWayBack(const Operand& binding, const Operand& value, base::Position mutAt) {
    const GivenLook* given = givenLook(value);
    if (given == nullptr || given->changed.empty() || !unnamedChoices.contains(value.id)) {
        return false;
    }
    if (const std::expected<std::uint32_t, ErrorCause> changed = changeableLocal(value, false); !changed) {
        newBrokenLocal({.value = binding.id}, Type::nothing, binding.span.start, changed.error());
        return true;
    }
    roles[value.id] = LocalRole::variable;
    lookedParts.at(value.id).mutAt = mutAt;
    nameGivenLook(binding, value, std::nullopt);
    return true;
}

// The call's result as a window into the one list it lies in, its ends known to the running program alone. `given` are
// the places in the arguments it may lie in. Where they are several, or inside a list, it is one over all of the list
// the call gave, so each rule of a window in a window holds.
Operand BodyChecker::windowGivenBack(const Operand& result, const std::vector<ListPlace>& given,
                                     const std::vector<Operand>& passed, program::InstructionId call,
                                     const CopyInfo& gives) {
    // What is given back whole is a window still where the argument it is is one.
    const auto isWindow = [&](const ListPlace& place) {
        return place.path.empty() && windowAmong(passed[place.variable]) != nullptr;
    };
    const auto isSurelyWindow = [&](const ListPlace& place) {
        return isWindow(place) && !windowsOf(passed[place.variable]).empty() && !mayBeWhole(passed[place.variable]);
    };
    const bool isWhole = gives.givesWholes && !std::ranges::all_of(given, isSurelyWindow);
    const bool isMixed = gives.givesWindows || std::ranges::any_of(given, isWindow);
    if (given.size() == 1 && !given.front().inList()) {
        const Operand list = partOfArgument(passed[given.front().variable], given.front().path, result.type);
        GivenLook& windowed = givenLooks.at(result.id);
        windowed.isWindow = true;
        windowed.isWhole = isWhole;
        windowed.isMixed = isMixed;
        windowed.list = list;
        windowed.ends = materialize(result, result.type);
        lookedParts.at(result.id).holder = changeableHolder(list);
        return result;
    }
    noteWaysBack(result, given, passed, call);
    const std::optional<std::uint32_t> holder = changeableHolder(givenLooks.at(result.id).changed.front().value);
    const program::InstructionId whole = materialize(result, result.type);
    const Operand look = lookAtGiven({{.variable = 0}}, false, whole, result.type, {result}, result.span);
    GivenLook& windowed = givenLooks.at(look.id);
    windowed.inputs = givenLooks.at(result.id).inputs;
    windowed.mayBeWindow = givenLooks.at(result.id).mayBeWindow;
    windowed.isWindow = true;
    windowed.isWhole = isWhole;
    windowed.isMixed = isMixed;
    windowed.list = result;
    windowed.ends = whole;
    lookedParts.at(look.id).holder = holder;
    return look;
}

// `s.points` of an argument `s`, as if written out; the argument itself with no path. Told as the argument is.
Operand BodyChecker::partOfArgument(const Operand& argument, const std::vector<std::uint32_t>& path,
                                    program::Type type) {
    if (path.empty()) {
        return argument;
    }
    std::vector<std::uint32_t> whole = argument.placePath;
    whole.append_range(path);
    const program::InstructionId read = emit({.op = Op::readPlace,
                                              .type = type,
                                              .first = argument.placeLocal.value_or(argument.id),
                                              .second = addPath(whole)});
    return named(valueOperand(read, type, argument.span));
}

// What a window lies in, as messages say it: "`u`", "`a` or `b`", "a list inside `grid`".
std::string BodyChecker::describeWindowed(const GivenLook& window) const {
    const GivenLook* given = givenLook(window.list);
    const bool isOver = given != nullptr && !given->changed.empty();
    if (!isOver && !window.calledCopy) {
        return std::format("`{}`", context.textOf(window.list.span));
    }
    return describePlaceGiven(isOver ? *given : window, window.list.type);
}

// The same for anything of the type a call gave back: "`a`", "a list inside `grid`", "one inside `fleet`".
std::string BodyChecker::describePlaceGiven(const GivenLook& look, Type type) const {
    const std::string said = describeGiven(look);
    if (!said.starts_with("inside ")) {
        return said;
    }
    return (context.program.types.isList(type) ? "a list " : "one ") + said;
}

// `looked(u)[0] = 1`: why a change through what a call gave back would change nothing, or isn't built yet. None if the
// call gave only a new list.
std::optional<diagnostics::Reported> BodyChecker::reportNoWayBack(const Operand& value) {
    const std::uint32_t local = value.placeLocal.value_or(value.id);
    const bool isLocal = value.kind == OperandKind::local || value.placeLocal;
    const auto found = isLocal ? givenLooks.find(local) : givenLooks.end();
    if (found == givenLooks.end() || !found->second.changed.empty() || !unnamedChoices.contains(local)) {
        return std::nullopt;
    }
    const std::string_view written = context.textOf(unnamedChoices.at(local).span);
    const diagnostics::Help copied = ownInstead(written, typeOfLocal(local));
    if (found->second.isValues) {
        return context.reportError(diagnostics::Kind::lookCantChange, value.span,
                                   std::format("`{}` can't change: it {}", written, sayLooked(found->second)),
                                   {copied});
    }
    if (!found->second.calledCopy) {
        return std::nullopt;
    }
    const CopyInfo& gives = context.copies[*found->second.calledCopy];
    const FunctionInfo& called = context.functions[gives.definition];
    const std::string_view name = context.nameOf(called);
    if (called.returnsLook) {
        return context.reportError(
            diagnostics::Kind::lookCantChange, value.span,
            std::format("`{}` can't change: `-> look` says `{}` gives it only to look at", written, name), {copied});
    }
    if (gives.state != BodyState::done) {
        return reportChangedInItself(name, unnamedChoices.at(local).span, typeOfLocal(local));
    }
    const std::string given = describePlaceGiven(found->second, typeOfLocal(local));
    const std::string why = gives.givesNew ? std::format("`{}` may give back a new one, not {}", name, given)
                                           : std::format("`{}` only looks at {}", name, given);
    std::vector<diagnostics::Help> help;
    if (!gives.givesNew) {
        help.push_back({.text = std::format("to change it through `{}`, write `mut` on its parameter, {}", name,
                                            "and on a name it gives back")});
    }
    help.push_back(copied);
    return context.reportError(diagnostics::Kind::lookCantChange, value.span,
                               std::format("`{}` can't change: {}", written, why), std::move(help));
}

} // namespace check
