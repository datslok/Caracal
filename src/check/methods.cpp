#include "check/checker.h"

#include <algorithm>
#include <format>
#include <vector>

// Methods (docs/design/structs.md) and what `mut` parameters are given (docs/design/parameters.md). A method is a
// function whose first parameter is `self`; a call hands it what stands before the dot (docs/architecture/methods.md).

namespace check {

using program::Op;
using program::Type;

// `c.area`: the method, holding `c` until its brackets come. One that changes `c` needs only where `c` is, so the read
// of a part just before it is taken back: `world.ball.step()` copies no ball.
Operand BodyChecker::methodOn(const Operand& receiver, std::uint32_t definition, base::Span nameSpan) {
    const FunctionInfo& method = context.functions[definition];
    if (method.brokenSignature) {
        return Operand::broken(*method.brokenSignature, joined(receiver.span, nameSpan));
    }
    if (method.parameterMuts.front() && receiver.placeLocal && receiver.id + 1 == body().instructions.size()) {
        body().instructions.truncate(receiver.id);
    }
    return {.kind = OperandKind::method, .span = nameSpan, .id = definition, .writtenParts = {receiver}};
}

// A call's arguments as its function takes them: a method's first is what it is called on.
std::vector<Operand> BodyChecker::withReceiver(const Operand& callee, std::vector<Operand> arguments) {
    if (callee.kind == OperandKind::method) {
        arguments.insert(arguments.begin(), callee.writtenParts.front());
    }
    return arguments;
}

// `c.area` without its brackets: a fix adds them when the method needs nothing more.
diagnostics::Reported BodyChecker::reportUncalledMethod(const Operand& method) {
    const FunctionInfo& called = context.functions[method.id];
    const base::Span written = joined(method.writtenParts.front().span, method.span);
    const bool needsMore = std::ranges::count(called.defaults, false, &std::optional<parse::NodeRange>::has_value) > 1;
    diagnostics::Help help = {.text = "call it with `()`"};
    if (!needsMore) {
        const base::Position end = {.value = method.span.start.value + method.span.length};
        help = {.text = std::format("call it: `{}()`", context.textOf(written)),
                .fix = diagnostics::Fix{.edits = {{.span = {.start = end, .length = 0}, .text = "()"}}}};
    }
    return context.reportError(diagnostics::Kind::notAValue, method.span,
                               std::format("`{}` is a method, not a value", context.names.text(called.name)), {help});
}

// The struct's method of that name.
std::optional<std::uint32_t> BodyChecker::methodNamed(Type type, base::NameId name) const {
    for (const std::uint32_t method : structInfo(type).methods) {
        if (context.functions[method].name == name) {
            return method;
        }
    }
    return std::nullopt;
}

/*
 * A variable named in the line is read only when something uses it, so `x + bump(x)` would see the new `x`. Before a
 * call that may change one, every variable still waiting is read, so the line reads left to right as in Python. Each
 * operand is read once, so the cost grows with the line. Before an `and` or `or` too, as a read inside its right side
 * may never run.
 */
void BodyChecker::readWaitingVariables() {
    const auto readNow = [&](Operand& operand) {
        if (operand.kind == OperandKind::local && !operand.readAs) {
            operand.readAs = materialize(operand, operand.type).value;
        }
    };
    for (; readOperands < operands.size(); ++readOperands) {
        Operand& operand = operands[readOperands];
        readNow(operand);
        if (operand.kind == OperandKind::method && !context.functions[operand.id].parameterMuts.front()) {
            readNow(operand.writtenParts.front());
        }
    }
}

namespace {

Place placeOf(const Operand& operand) {
    return {.local = operand.placeLocal.value_or(operand.id), .path = operand.placePath};
}

// One holds the other, or they are the same: the shorter path begins the longer.
bool overlap(const Place& left, const Place& right) {
    const std::size_t shared = std::min(left.path.size(), right.path.size());
    return left.local == right.local &&
           std::equal(left.path.begin(), left.path.begin() + static_cast<long>(shared), right.path.begin());
}

} // namespace

/*
 * The user's overlap rule: two `mut` parameters never get one value, nor one a part of the other's. What the call only
 * looks at is small, so it is copied before the call and may overlap (docs/design/parameters.md).
 */
std::expected<void, ErrorCause> BodyChecker::mutArgumentsApart(const FunctionInfo& called,
                                                               const OrderedArguments& arguments) {
    std::vector<std::pair<std::size_t, const Operand*>> changed;
    std::size_t next = 0;
    for (std::size_t index = 0; index < arguments.given.size(); ++index) {
        if (!arguments.given[index]) {
            continue;
        }
        const Operand& argument = arguments.values[next++];
        if (!called.parameterMuts[index]) {
            continue;
        }
        for (const auto& [earlier, other] : changed) {
            const std::vector<std::uint32_t> lists = listsChanged(argument);
            const bool sameElement =
                !elementPlace(argument) && !elementPlace(*other) && placeOf(argument).local == placeOf(*other).local;
            const bool sameList = std::ranges::any_of(
                listsChanged(*other), [&](std::uint32_t list) { return std::ranges::contains(lists, list); });
            if (!sameElement && sameList) {
                return std::unexpected(
                    context.reportError(diagnostics::Kind::notBuiltYet, argument.span,
                                        "one call changing two elements of one list isn't built yet"));
            }
            const bool meet = overlap(placeOf(*other), placeOf(argument));
            const bool mayMeet = std::ranges::any_of(everyPlace(placeOf(*other)), [&](const Place& one) {
                return std::ranges::any_of(everyPlace(placeOf(argument)),
                                           [&](const Place& place) { return overlap(one, place); });
            });
            if (!meet && !mayMeet) {
                continue;
            }
            const std::string_view first = context.textOf(other->span);
            const std::string_view second = context.textOf(argument.span);
            const std::size_t firstDepth = other->placePath.size();
            const std::size_t secondDepth = argument.placePath.size();
            const std::string how = !meet                       ? "both may be the same place"
                                    : firstDepth == secondDepth ? std::format("both are `{}`", second)
                                    : firstDepth < secondDepth  ? std::format("`{}` is part of `{}`", second, first)
                                                                : std::format("`{}` is part of `{}`", first, second);
            return std::unexpected(
                context.reportError(diagnostics::Kind::mutOverlap, argument.span,
                                    std::format("`{}` changes both `{}` and `{}`, but here {}", context.nameOf(called),
                                                context.names.text(called.parameterNames[earlier]),
                                                context.names.text(called.parameterNames[index]), how)));
        }
        changed.emplace_back(index, &argument);
    }
    return {};
}

// The variable holding the list a changed argument lies in, by position or through a look; several where an `if`
// picked.
std::vector<std::uint32_t> BodyChecker::listsChanged(const Operand& argument) {
    const std::optional<ElementPlace> element = elementPlace(argument);
    std::vector<std::uint32_t> variables;
    for (const ListPlace& list :
         element ? everyPlace(placeOfVariable(holderOf(*element, {}).id)) : listsAround(placeOf(argument).local)) {
        variables.push_back(list.variable);
    }
    return variables;
}

// Where the argument is, for a `mut` parameter to change it there.
program::InstructionId BodyChecker::addressOf(const Operand& argument) {
    const Place place = placeOf(argument);
    return emit({.op = Op::addressOf, .type = argument.type, .first = place.local, .second = addPath(place.path)});
}

// How to let a function change its parameter: "write `q: mut Particle`", with the fix; none for one with a default,
// which can't be `mut`.
std::optional<diagnostics::Help> BodyChecker::mutHelp(base::NameId name) const {
    const auto found = std::ranges::find(info->parameterNames, name);
    const auto index = static_cast<std::size_t>(found - info->parameterNames.begin());
    if (found == info->parameterNames.end() || info->isUnnamed || info->defaults[index] ||
        info->parameterSignatures[index]) {
        return std::nullopt;
    }
    const std::string_view text = context.names.text(name);
    const lex::TokenIndex colon = {.value = info->parameterTokens[index].value + 1};
    const base::Span span = info->parameterSpans[index];
    const base::Position afterName = {.value = span.start.value + span.length};
    if (context.tokens.tokens[colon].kind() != lex::TokenKind::colon) {
        return diagnostics::Help{
            .text = std::format("to change the caller's own, write `{}: mut`", text),
            .fix = diagnostics::Fix{.edits = {{.span = {.start = afterName, .length = 0}, .text = ": mut"}}}};
    }
    const base::Position type = context.spanOf({.value = colon.value + 1}).start;
    const std::optional<std::uint32_t> interface = info->parameterInterfaces[index];
    const std::optional<Type> pattern = info->parameterPatterns[index];
    std::string typeName =
        interface ? std::string(context.names.text(context.interfaces[*interface].name))
                  : context.program.types.name(pattern ? *pattern : *info->parameterTypes[index], context.names);
    if (pattern && context.isBareStruct(*info, *pattern)) {
        typeName = context.names.text(context.program.types.shape(*pattern).structName);
    }
    return diagnostics::Help{.text = std::format("to change the caller's own, write `{}: mut {}`", text, typeName),
                             .fix =
                                 diagnostics::Fix{.edits = {{.span = {.start = type, .length = 0}, .text = "mut "}}}};
}

} // namespace check
