// A number or a small struct a function gives back and the line changes, `cell(u, 1) = 99`, or a whole list whose size
// it changes, `row(grid, 1).append(5)` (the user's rule, docs/design/returned-lists.md). Read, it is as fast as ever. A
// call the line changes is found before it is checked, by the tree, and calls a second copy of the function, one giving
// back where its value lies, as one giving a struct that holds lists does (docs/architecture/returned-lists.md).

#include "check/checker.h"

#include <algorithm>
#include <format>

namespace check {

using program::Type;

// The nodes under `node` that say where a value lies, `at(ps, 1)` in `(at(ps, 1).x)`, up to the one it starts from.
std::uint32_t BodyChecker::placeStart(std::uint32_t node) const {
    while (true) {
        const parse::NodeKind kind = context.node(node).kind;
        if (kind == parse::NodeKind::index) {
            // Past the position, to the `[`, whose one child is what is indexed.
            --node;
            while (context.node(node).kind != parse::NodeKind::indexStart) {
                node = shape->subtreeBegin(node) - 1;
            }
        } else if (kind != parse::NodeKind::dotName && kind != parse::NodeKind::paren &&
                   kind != parse::NodeKind::namedArgument) {
            return node;
        }
        --node;
    }
}

// The line changes what `node` gives: if a call gives it, that call must give where it lies.
void BodyChecker::noteChangedCall(std::uint32_t node) {
    const std::uint32_t start = placeStart(node);
    if (context.node(start).kind == parse::NodeKind::call) {
        changedCalls.insert(start);
    }
}

// What a body giving back places gives, each side of a choice too. One with a side that is no place, `u[0] + 1`, picks
// a value.
void BodyChecker::noteReturnedPlace(std::uint32_t node) {
    const std::uint32_t start = placeStart(node);
    if (context.node(start).kind != parse::NodeKind::choice) {
        noteChangedCall(start);
        return;
    }
    if (start == node || context.node(node).kind == parse::NodeKind::paren) {
        const auto picked = std::ranges::find(choices, start, &ChoiceNodes::node);
        if (!mayBePlace(start)) {
            return;
        }
        picked->picksPlace = true;
        const std::uint32_t first = picked->second - 1;
        noteReturnedPlace(first);
        noteReturnedPlace(start - 1);
    }
}

bool BodyChecker::mayBePlace(std::uint32_t node) const {
    const std::uint32_t start = placeStart(node);
    switch (context.node(start).kind) {
    case parse::NodeKind::name:
    case parse::NodeKind::call:
        return true;
    case parse::NodeKind::choice: {
        const std::uint32_t second = shape->subtreeBegin(start - 1);
        return mayBePlace(second - 1) && mayBePlace(start - 1);
    }
    default:
        return false;
    }
}

// The nodes a call's arguments end at, in order.
std::vector<std::uint32_t> BodyChecker::argumentsOf(std::uint32_t callStart) const {
    std::vector<std::uint32_t> arguments;
    for (std::uint32_t node = shape->closingOf(callStart) - 1; node > callStart; node = shape->subtreeBegin(node) - 1) {
        arguments.push_back(node);
    }
    std::ranges::reverse(arguments);
    return arguments;
}

// At a call's `(`, its callee known: what is given to a `mut` parameter is changed. Grows with the arguments.
void BodyChecker::noteChangedArguments(std::uint32_t callStart) {
    const Operand& callee = operands.back();
    const bool isMethod = callee.kind == OperandKind::method;
    const FunctionInfo* called =
        isMethod || callee.kind == OperandKind::function ? &context.functions[callee.id] : nullptr;
    std::vector<bool> muts;
    if (called != nullptr) {
        muts = called->parameterMuts;
    } else if (typeOf(callee) && context.program.types.isFunction(callee.type)) {
        const program::BuiltType& value = context.program.types.shape(callee.type);
        muts = value.element != Type::nothing                ? context.program.types.shape(value.element).muts
               : value.definition < context.functions.size() ? context.functions[value.definition].parameterMuts
                                                             : std::vector<bool>{};
    }
    if (!std::ranges::contains(muts, true)) {
        return;
    }
    const std::vector<std::uint32_t> arguments = argumentsOf(callStart);
    for (std::size_t index = 0; index < arguments.size(); ++index) {
        std::size_t parameter = index + (isMethod ? 1 : 0);
        if (context.node(arguments[index]).kind == parse::NodeKind::namedArgument) {
            if (called == nullptr) {
                continue;
            }
            const base::NameId name = context.nameAt(shape->subtreeBegin(arguments[index]));
            parameter = static_cast<std::size_t>(std::ranges::find(called->parameterNames, name) -
                                                 called->parameterNames.begin());
        }
        if (parameter < muts.size() && muts[parameter]) {
            noteChangedCall(arguments[index]);
        }
    }
}

// Whether the line changes what the call at `node` gives, of the type `gives`: known from the tree, or as a method
// that changes its struct is called on it, or on a part of it.
bool BodyChecker::changesCall(std::uint32_t node, Type gives) const {
    if (context.program.types.isList(gives)) {
        return changesWhole(node);
    }
    if (changedCalls.contains(node)) {
        return true;
    }
    while (context.node(node + 1).kind == parse::NodeKind::dotName && context.program.types.isStruct(gives)) {
        ++node;
        const base::NameId name = context.nameAt(node);
        const std::vector<base::NameId>& names = context.program.types.shape(gives).names;
        const auto field = std::ranges::find(names, name);
        if (field != names.end()) {
            gives = context.program.types.shape(gives).parts[static_cast<std::size_t>(field - names.begin())];
            continue;
        }
        const Type holder = holderOf(gives, name);
        const std::optional<std::uint32_t> method =
            context.program.types.isStruct(holder) ? methodNamed(holder, name) : std::nullopt;
        return method && context.functions[*method].parameterMuts.front();
    }
    return false;
}

// Whether the line may change the size of the list the call at `node` gives, or replace it. Its elements, `[0] = 99`,
// are reached by its three numbers, so they need no second copy.
bool BodyChecker::changesWhole(std::uint32_t node) const {
    std::uint32_t whole = node;
    while (context.node(whole + 1).kind == parse::NodeKind::paren) {
        ++whole;
    }
    const parse::NodeKind next = context.node(whole + 1).kind;
    if (next == parse::NodeKind::dotName) {
        return changesItsList(context.names.text(context.nameAt(whole + 1)));
    }
    return next != parse::NodeKind::indexStart && changedCalls.contains(node);
}

// Whether `made`, the copy a call calls, gives numbers of its own, or whole lists that may change, where one giving
// back places may do instead. A written `-> i64` promises a number of the caller's own; a written `-> mut i64` or
// `-> mut List[i64]`, one that may change, before its body is checked.
bool BodyChecker::mayGivePlace(std::uint32_t made) const {
    const CopyInfo& gives = context.copies[made];
    const FunctionInfo& definition = context.functions[gives.definition];
    if (gives.checks || definition.builds || !gives.returnType || isBroken(*gives.returnType) ||
        *gives.returnType == Type::nothing) {
        return false;
    }
    const bool isList = context.program.types.isList(*gives.returnType);
    if (!isList && context.program.types.holdsList(*gives.returnType)) {
        // Given by where it lies already. A `T`, where its function is written, is as a number.
        return false;
    }
    if (definition.returnWritten) {
        return definition.returnsMut && !definition.returnsSlice && (!isList || givesWayBack(gives));
    }
    return !isList || (gives.state == BodyState::done && givesWayBack(gives) && !gives.givesWindows);
}

// `same(u[0 .. 1])`: a list given back whole is a window where the argument is one, and a window lies nowhere itself.
bool BodyChecker::givesWindowBack(const std::vector<ListPlace>& given, const std::vector<Operand>& passed) {
    return std::ranges::any_of(given, [&](const ListPlace& place) {
        const Operand& argument = passed[place.variable];
        return place.path.empty() && windowAmong(argument) != nullptr;
    });
}

// The copy that gives back where the value lies, beside `made`, whose body is checked and has no mistake, or is
// known by its first line.
std::uint32_t BodyChecker::placeCopyOf(std::uint32_t made, base::Span callSpan) {
    // Copies: making one moves them.
    const std::uint32_t definition = context.copies[made].definition;
    const std::vector<Type> types = context.copies[made].parameterTypes;
    const std::vector<bool> given = context.copies[made].given;
    // Never too deep: a chain of calls that changes numbers is as long as the one that reads them.
    const std::uint32_t placed = context.copyFor(definition, types, callSpan, copy, given, true).value();
    context.copies[placed].placesOf = made;
    return placed;
}

bool BodyChecker::givesPlaces() const {
    return copy && context.copies[*copy].givesPlaces;
}

// Whether each `return` must say where its value lies: in a copy giving back places, and in every body under a written
// `-> mut i64`, which is held to it.
bool BodyChecker::returnsPlaces() const {
    if (givesPlaces()) {
        return true;
    }
    const std::optional<Type> written = info != nullptr && info->returnsMut ? writtenReturn() : std::nullopt;
    return written && !context.program.types.holdsList(*written);
}

// The help for a call whose result can't change here, `written`: a number is the line's own once named.
diagnostics::Help BodyChecker::ownInstead(std::string_view written, Type type) const {
    return {.text = context.mayHoldLists(type) ? std::format("for one of your own, name a copy: `{}.copy()`", written)
                                               : std::format("for one of your own, name it: `own := {}`", written)};
}

diagnostics::Reported BodyChecker::reportChangedInItself(std::string_view name, base::Span call, Type type) {
    std::vector<diagnostics::Help> help = {ownInstead(context.textOf(call), type)};
    const std::string given =
        context.program.types.name(type, context.names, static_cast<std::size_t>(context.checkOptions.maxTypeDepth));
    const std::string orSlice =
        context.program.types.isList(type) ? std::format(", or `-> mut slice {}` for a slice", given) : "";
    help.push_back({.text = std::format("or write what `{}` gives, `-> mut {}`{}", name, given, orSlice)});
    return context.reportError(
        diagnostics::Kind::notBuiltYet, call,
        std::format("changing what `{}` gives back isn't built yet inside `{}` itself", name, name), std::move(help));
}

} // namespace check
