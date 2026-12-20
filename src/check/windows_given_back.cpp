// A window a function gives back, `middle(u)[0] = 99` (the user's rule, docs/design/returned-lists.md): where every
// `return` gives a window into something given `mut`, the call's result is a window into the list it lies in; where
// that may be one of several, over all of what the call gave, whose changes are ones of the arguments it may lie in
// (docs/architecture/windows.md).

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
    if (const GivenLook* given = givenLook(value)) {
        const std::optional<Operand> list = windowChanging(value.id, value.span);
        return list ? changesItsPlace(*list) : !given->changed.empty();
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
    CopyInfo& gives = context.copies[*copy];
    if (!changesItsPlace(value)) {
        gives.givesOnlyLooks = true;
    } else if (windowsOf(value).empty()) {
        gives.givesWholes = true;
    } else {
        tellHolders(value);
    }
}

// Whether all a copy gives back, its body checked, is windows that change what it was given. A written `-> look` may
// give a new list.
bool BodyChecker::givesOnlyWindows(const CopyInfo& gives) {
    return !gives.looksInto.empty() && !gives.givesNew && !gives.givesOnlyLooks && !gives.givesWholes;
}

// The call's result as a window into the one list it lies in, its ends known to the running program alone. `given` are
// the places in the arguments it may lie in. Where they are several, or inside a list, it is one over all of the list
// the call gave, so each rule of a window in a window holds.
Operand BodyChecker::windowGivenBack(const Operand& result, const std::vector<ListPlace>& given,
                                     const std::vector<Operand>& passed, program::InstructionId call) {
    if (given.size() == 1 && !given.front().inList()) {
        const Operand list = partOfArgument(passed[given.front().variable], given.front().path, result.type);
        GivenLook& windowed = givenLooks.at(result.id);
        windowed.isWindow = true;
        windowed.list = list;
        windowed.ends = materialize(result, result.type);
        lookedParts.at(result.id).holder = changeableHolder(list);
        return result;
    }
    std::vector<InputChanged>& changed = givenLooks.at(result.id).changed;
    std::uint32_t last = static_cast<std::uint32_t>(passed.size());
    for (const ListPlace& place : given) {
        // In order, so a parameter's places stand together.
        if (place.variable != last) {
            changed.push_back({.parameter = place.variable, .value = passed[place.variable]});
            last = place.variable;
        }
    }
    const std::optional<std::uint32_t> holder = changeableHolder(changed.front().value);
    if (context.checksLists) {
        std::vector<Type> inputs;
        for (const Operand& argument : passed) {
            inputs.push_back(argument.type);
        }
        givenLooks.at(result.id).call = call;
        givenLooks.at(result.id).checkedAround = checkedAround(given, inputs);
    }
    const program::InstructionId whole = materialize(result, result.type);
    const Operand look = lookAtGiven({{.variable = 0}}, false, whole, result.type, {result}, result.span);
    GivenLook& windowed = givenLooks.at(look.id);
    windowed.isWindow = true;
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
    const std::string said = describeGiven(isOver ? *given : window);
    return said.starts_with("inside ") ? "a list " + said : said;
}

// `looked(u)[0] = 1`: why a change through what a call gave back would change nothing, or isn't built yet. None if the
// call gave only a new list.
std::optional<diagnostics::Reported> BodyChecker::reportNoWayBack(const Operand& value) {
    const std::uint32_t local = value.placeLocal.value_or(value.id);
    const bool isLocal = value.kind == OperandKind::local || value.placeLocal;
    const auto found = isLocal ? givenLooks.find(local) : givenLooks.end();
    if (found == givenLooks.end() || !found->second.calledCopy || !unnamedChoices.contains(local)) {
        return std::nullopt;
    }
    const GivenLook* given = &found->second;
    const CopyInfo& gives = context.copies[*given->calledCopy];
    const FunctionInfo& called = context.functions[gives.definition];
    const std::string_view name = context.nameOf(called);
    const std::string_view written = context.textOf(unnamedChoices.at(local).span);
    const diagnostics::Help copied = {.text = std::format("for one of your own, name a copy: `{}.copy()`", written)};
    if (called.returnsLook) {
        return context.reportError(
            diagnostics::Kind::lookCantChange, value.span,
            std::format("`{}` can't change: `-> look` says `{}` gives it only to look at", written, name), {copied});
    }
    if (gives.givesWholes && !gives.givesNew && !gives.givesOnlyLooks) {
        return context.reportError(
            diagnostics::Kind::notBuiltYet, value.span,
            std::format("changing what `{}` gives back, {}, is only built for windows so far, as `u[1 .. 3]`", name,
                        describeGiven(*given)));
    }
    const std::string why = gives.givesNew
                                ? std::format("`{}` may give back a new one, not {}", name, describeGiven(*given))
                                : std::format("`{}` only looks at {}", name, describeGiven(*given));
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
