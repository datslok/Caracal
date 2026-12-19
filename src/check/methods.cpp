#include "check/checker.h"

#include <algorithm>
#include <format>
#include <span>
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
bool overlap(std::span<const std::uint32_t> left, std::span<const std::uint32_t> right) {
    const std::size_t shared = std::min(left.size(), right.size());
    return std::ranges::equal(left.first(shared), right.first(shared));
}

} // namespace

/*
 * The user's overlap rule: two `mut` parameters never get one value, nor one a part of the other's. Told here where the
 * line shows it; the pairs given back are checked as the program runs. What the call only looks at is small, so it is
 * copied before the call and may overlap (docs/design/parameters.md).
 */
std::expected<std::vector<ApartPair>, ErrorCause> BodyChecker::mutArgumentsApart(const FunctionInfo& called,
                                                                                 const OrderedArguments& arguments) {
    struct Changed {
        std::size_t parameter;
        std::size_t argument;
    };
    std::vector<Changed> changed;
    std::vector<ApartPair> mayMeet;
    std::size_t next = 0;
    for (std::size_t index = 0; index < arguments.given.size(); ++index) {
        if (!arguments.given[index]) {
            continue;
        }
        const std::size_t at = next++;
        if (!called.parameterMuts[index]) {
            continue;
        }
        const Operand& argument = arguments.values[at];
        for (const Changed& earlier : changed) {
            const Operand& other = arguments.values[earlier.argument];
            if (isWindowPair(other, argument)) {
                const std::string start =
                    std::format("`{}` changes both {} and {}, but here ", context.nameOf(called),
                                context.inputName(called, earlier.parameter), context.inputName(called, index));
                const auto meet = windowsMayMeet(start, other, argument, {});
                if (!meet) {
                    return std::unexpected(meet.error());
                }
                if (*meet) {
                    mayMeet.push_back({.first = earlier.argument, .second = at, .start = start, .isWindows = true});
                }
                continue;
            }
            const bool oneIsPart = other.type != argument.type && (holdsList(other) || holdsList(argument));
            const Meeting meet = oneIsPart ? Meeting::never : meeting(other, argument);
            if (meet == Meeting::never && !oneIsPart) {
                continue;
            }
            std::string start =
                std::format("`{}` changes both {} and {}, but here ", context.nameOf(called),
                            context.inputName(called, earlier.parameter), context.inputName(called, index));
            if (oneIsPart) {
                const auto isIn = listAndPartMayMeet(start, other, argument, {});
                const auto holds = isIn ? listAndPartMayMeet(start, argument, other, {}) : isIn;
                if (!holds) {
                    return std::unexpected(holds.error());
                }
                if (*isIn) {
                    mayMeet.push_back({.first = earlier.argument, .second = at, .start = start, .isPart = true});
                }
                if (*holds) {
                    mayMeet.push_back({.first = at, .second = earlier.argument, .start = start, .isPart = true});
                }
                continue;
            }
            if (meet == Meeting::always) {
                return std::unexpected(context.reportError(diagnostics::Kind::mutOverlap, argument.span,
                                                           start + sayMeeting(other, argument)));
            }
            mayMeet.push_back({.first = earlier.argument, .second = at, .start = std::move(start)});
        }
        changed.push_back({.parameter = index, .argument = at});
    }
    return mayMeet;
}

// Whether two changed arguments are one place, or one lies in the other, as far as the line shows.
Meeting BodyChecker::meeting(const Operand& left, const Operand& right) {
    const std::optional<ElementPlace> leftRead = elementPlace(left);
    const std::optional<ElementPlace> rightRead = elementPlace(right);
    const bool bothNamed = !leftRead && !rightRead;
    const Place leftPlace = leftRead ? Place{.local = 0, .path = leftRead->path} : placeOf(left);
    const Place rightPlace = rightRead ? Place{.local = 0, .path = rightRead->path} : placeOf(right);
    if (bothNamed && leftPlace.local == rightPlace.local) {
        return overlap(leftPlace.path, rightPlace.path) ? Meeting::always : Meeting::never;
    }
    const std::vector<std::uint32_t> lists = listsChanged(left);
    const bool sameList = std::ranges::any_of(listsChanged(right),
                                              [&](std::uint32_t list) { return std::ranges::contains(lists, list); });
    const bool isPicked =
        (!leftRead && pickedLooks.contains(leftPlace.local)) || (!rightRead && pickedLooks.contains(rightPlace.local));
    if (isPicked) {
        // Which place an `if` picked is known only as the program runs.
        const bool mayMeet = bothNamed && std::ranges::any_of(everyPlace(leftPlace), [&](const Place& one) {
                                 return std::ranges::any_of(everyPlace(rightPlace), [&](const Place& other) {
                                     return one.local == other.local && overlap(one.path, other.path);
                                 });
                             });
        return sameList || mayMeet ? Meeting::maybe : Meeting::never;
    }
    if (!sameList || !overlap(leftPlace.path, rightPlace.path)) {
        return Meeting::never;
    }
    const std::optional<ElementLook> leftElement = elementOf(left);
    const std::optional<ElementLook> rightElement = elementOf(right);
    if (!leftElement || !rightElement) {
        return Meeting::maybe;
    }
    const Meeting list = sameRead(leftElement->list, rightElement->list);
    return list == Meeting::always ? sameRead(leftElement->position, rightElement->position) : list;
}

// The element an argument is or lies in, if its line or its look's says which; not for a loop's or a picked look.
std::optional<ElementLook> BodyChecker::elementOf(const Operand& argument) {
    if (const std::optional<ElementPlace> element = elementPlace(argument)) {
        const program::Instruction& read = body().instructions[element->read];
        const base::Span list = {.start = argument.span.start, .length = read.at.value - argument.span.start.value};
        return ElementLook{.list = {.value = read.first}, .position = {.value = read.second}, .written = list};
    }
    const auto look = elementLooks.find(placeOf(argument).local);
    return look == elementLooks.end() ? std::nullopt : std::optional(look->second);
}

// Whether two values are one list, or one position: written numbers, the same name read twice, nothing between the two
// changing it, or the same sum of such, `xs[j + 1]` and `xs[last]`.
Meeting BodyChecker::sameRead(program::InstructionId left, program::InstructionId right) {
    if (left == right) {
        return Meeting::always;
    }
    const program::Instruction& one = body().instructions[left];
    const program::Instruction& other = body().instructions[right];
    if (one.op != other.op) {
        return Meeting::maybe;
    }
    // A list can't be replaced while a look into it is used.
    const auto stays = [&] { return context.program.types.holdsList(one.type) || unchangedBetween(left, right); };
    switch (one.op) {
    case Op::integer:
        return context.program.integers[{.value = one.first}] == context.program.integers[{.value = other.first}]
                   ? Meeting::always
                   : Meeting::never;
    case Op::readLocal:
        return one.first == other.first && stays() ? Meeting::always : Meeting::maybe;
    case Op::readPlace:
        return one.first == other.first && std::ranges::equal(pathAt(one.second), pathAt(other.second)) && stays()
                   ? Meeting::always
                   : Meeting::maybe;
    case Op::listElement: {
        const Meeting list = sameRead({.value = one.first}, {.value = other.first});
        return list == Meeting::always ? sameRead({.value = one.second}, {.value = other.second}) : list;
    }
    // `ships[0].points`.
    case Op::tuplePart:
        return one.second == other.second ? sameRead({.value = one.first}, {.value = other.first}) : Meeting::maybe;
    case Op::add:
    case Op::subtract:
    case Op::multiply:
    case Op::floorDivide:
    case Op::remainder: {
        const bool same = one.type == other.type && one.wraps == other.wraps &&
                          sameRead({.value = one.first}, {.value = other.first}) == Meeting::always &&
                          sameRead({.value = one.second}, {.value = other.second}) == Meeting::always;
        return same ? Meeting::always : Meeting::maybe;
    }
    case Op::negate:
    case Op::convert: {
        const bool same = one.type == other.type && one.wraps == other.wraps &&
                          sameRead({.value = one.first}, {.value = other.first}) == Meeting::always;
        return same ? Meeting::always : Meeting::maybe;
    }
    // The list is the same one, but may have grown between.
    case Op::listLength: {
        const bool same = sameRead({.value = one.first}, {.value = other.first}) == Meeting::always;
        return same && unchangedBetween(left, right) ? Meeting::always : Meeting::maybe;
    }
    default:
        return Meeting::maybe;
    }
}

// Only values are worked out between the two, so nothing changed: within a line, mostly, as any statement ends it. Its
// cost grows with that line.
bool BodyChecker::unchangedBetween(program::InstructionId left, program::InstructionId right) {
    for (std::uint32_t index = std::min(left.value, right.value) + 1; index < std::max(left.value, right.value);
         ++index) {
        const program::Instruction& between = body().instructions[program::InstructionId{.value = index}];
        // A window written on the line, kept in a local of its own, changes nothing else.
        if (between.op == Op::writeLocal &&
            body().instructions[program::InstructionId{.value = between.second}].op == Op::listWindow) {
            continue;
        }
        if (between.type == Type::nothing || between.op == Op::addressOf) {
            return false;
        }
    }
    return true;
}

// How the two meet, by their own names: "both are `x`".
std::string BodyChecker::sayMeeting(const Operand& left, const Operand& right) {
    const std::string_view first = context.textOf(left.span);
    const std::string_view second = context.textOf(right.span);
    const auto depth = [&](const Operand& argument) {
        const std::optional<ElementPlace> element = elementPlace(argument);
        return element ? element->path.size() : argument.placePath.size();
    };
    if (depth(left) != depth(right)) {
        const bool secondIsPart = depth(left) < depth(right);
        return std::format("`{}` is part of `{}`", secondIsPart ? second : first, secondIsPart ? first : second);
    }
    return first == second ? std::format("both are `{}`", second)
                           : std::format("`{}` and `{}` are the same place", first, second);
}

// The pairs of a call only the running program can tell apart: each is compared by where its two lie, also what the
// call only looks at.
void BodyChecker::checkAllApart(const std::vector<ApartPair>& pairs, std::vector<Operand> passed,
                                std::vector<program::InstructionId> addresses, const std::vector<bool>& muts) {
    // An element only looked at beside a window is compared by where it lies too, as in any other pair.
    std::vector<bool> lookedAt(passed.size(), false);
    for (const ApartPair& pair : pairs) {
        for (const auto& [index, other] : {std::pair{pair.first, pair.second}, std::pair{pair.second, pair.first}}) {
            lookedAt[index] =
                lookedAt[index] || (!muts[index] && (!pair.isWindows || isElementBeside(passed[index], passed[other])));
        }
    }
    for (std::size_t index = 0; index < passed.size(); ++index) {
        if (lookedAt[index]) {
            passed[index] = whereItLies(passed[index]);
            addresses[index] = addressOf(passed[index]);
        }
    }
    for (const ApartPair& pair : pairs) {
        checkPairApart(pair, passed, addresses);
    }
}

void BodyChecker::checkPairApart(const ApartPair& pair, const std::vector<Operand>& passed,
                                 const std::vector<program::InstructionId>& addresses) {
    if (pair.isWindows) {
        checkWindowsApart(pair, passed, addresses);
    } else if (pair.isPart) {
        checkPartApart(pair, passed, addresses);
    } else {
        checkApart(pair, passed, addresses);
    }
}

// Stops the program before the call if the two places meet, naming the element where the code says which it is.
void BodyChecker::checkApart(const ApartPair& pair, const std::vector<Operand>& passed,
                             const std::vector<program::InstructionId>& addresses) {
    const Operand& left = passed[pair.first];
    const Operand& right = passed[pair.second];
    const std::uint32_t local = placeOf(right).local;
    const bool isPicked = pickedLooks.contains(placeOf(left).local) || pickedLooks.contains(local);
    const auto element = elementLooks.find(local);
    // Written in brackets, `(fleet[1])`, a list's text would begin with half of them.
    const bool saysWhich =
        !isPicked && element != elementLooks.end() && !context.textOf(element->second.written).contains('(');
    program::ApartCheck check;
    if (isPicked && left.type != right.type) {
        check.before = std::format("{}one of `{}` and `{}` is part of the other", pair.start, context.textOf(left.span),
                                   context.textOf(right.span));
    } else if (saysWhich && left.placePath.size() == right.placePath.size()) {
        check = {.before = std::format("{}both are `{}[", pair.start, context.textOf(element->second.written)),
                 .position = element->second.position,
                 .after = std::format("]{}`", nameOfParts(typeOfLocal(local), right.placePath))};
    } else {
        check.before = pair.start + (isPicked ? std::format("`{}` and `{}` are the same place",
                                                            context.textOf(left.span), context.textOf(right.span))
                                              : sayMeeting(left, right));
    }
    context.program.apartChecks.push_back(std::move(check));
    emit({.op = Op::checkApart,
          .first = addresses[pair.first].value,
          .second = addresses[pair.second].value,
          .third = static_cast<std::uint32_t>(context.program.apartChecks.size() - 1),
          .at = right.span.start});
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

// How to let a function change its parameter: "write `mut q: Particle`", with the fix; none for one with a default,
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
    const base::Span beforeName = {.start = info->parameterSpans[index].start, .length = 0};
    const diagnostics::Fix fix = {.edits = {{.span = beforeName, .text = "mut "}}};
    if (context.tokens.tokens[colon].kind() != lex::TokenKind::colon) {
        return diagnostics::Help{.text = std::format("to change the caller's own, write `mut {}`", text), .fix = fix};
    }
    const std::optional<std::uint32_t> interface = info->parameterInterfaces[index];
    const std::optional<Type> pattern = info->parameterPatterns[index];
    std::string typeName =
        interface ? std::string(context.names.text(context.interfaces[*interface].name))
                  : context.program.types.name(pattern ? *pattern : *info->parameterTypes[index], context.names);
    if (pattern && context.isBareStruct(*info, *pattern)) {
        typeName = context.names.text(context.program.types.shape(*pattern).structName);
    }
    return diagnostics::Help{.text = std::format("to change the caller's own, write `mut {}: {}`", text, typeName),
                             .fix = fix};
}

} // namespace check
