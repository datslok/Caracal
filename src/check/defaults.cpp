#include "check/checker.h"

#include <algorithm>
#include <format>

namespace check {

using program::Type;

BodyChecker::BodyChecker(Context& context, DefinitionDefaults defaults)
    : context(context), info(&context.functions[defaults.definition]), uncalledBody(true) {
    scratch.emplace();
    context.enterFileOf(info->nodes);
    context.scopes.open();
    blocks.push_back({.owner = BlockOwner::body});
    defineBlanks(info->standIns.empty() ? std::vector<Type>{} : context.blankTypes(*info, info->standIns));
}

/*
 * A struct's defaults left out by a build met before every definition's are checked, checked now: a const's, or one in
 * a default written above the struct. Only those left out, as another may name a const not worked out yet.
 */
void BodyChecker::checkLeftOut(std::uint32_t structure, const std::vector<bool>& given) {
    const std::uint32_t origin = context.functions[structure].oneKindOf.value_or(structure);
    const FunctionInfo& written = context.functions[origin];
    std::vector<bool> wanted(given.size(), false);
    for (std::size_t index = 0; index < given.size(); ++index) {
        wanted[index] = !given[index] && (written.defaultsChecked.empty() || !written.defaultsChecked[index]);
    }
    if (!std::ranges::contains(wanted, true)) {
        return;
    }
    hideNames();
    BodyChecker(context, DefinitionDefaults{.definition = origin}).checkDefaults(wanted);
    showNames();
    context.functions[structure].brokenDefaults = written.brokenDefaults;
}

/*
 * Each default checked once, where it is written, with the parameters to its left in reach; an untyped one is taken
 * as already reported, as in an uncalled body, so only mistakes that hold for every call are told here. A default
 * whose check told a mistake is marked, so the calls leaving it out stay silent (docs/design/arguments.md). With
 * `wanted`, those alone.
 */
void BodyChecker::checkDefaults(const std::vector<bool>& wanted) {
    if (info->defaultsChecked.empty()) {
        info->defaultsChecked.assign(info->parameterNames.size(), false);
        info->defaultsAlone.assign(info->parameterNames.size(), std::nullopt);
    }
    info->parameterClashes.assign(info->parameterNames.size(), std::nullopt);
    for (std::size_t index = 0; index < info->parameterNames.size(); ++index) {
        const base::NameId name = info->parameterNames[index];
        const Type type = info->parameterTypes[index].value_or(Type::nothing);
        // One taking an interface can do what that asks for, in the defaults after it too.
        const Type inReach = info->standIns.empty() ? type : info->standIns[index];
        // A `T` in its type: the default must be one for every `T` allowed (docs/design/arguments.md).
        const Type asked = info->parameterPatterns[index] ? inReach : type;
        const bool isWanted = wanted.empty() || wanted[index];
        if (info->defaults[index] && isWanted && !info->defaultsChecked[index]) {
            info->defaultsChecked[index] = true;
            // What the default's check tells goes out at once, not held: its latest receipt is this default's.
            const std::size_t errorsBefore = context.collector.errorCount();
            defaultOf = index;
            checkNodes(*info->defaults[index]);
            Operand value = asValue(pop());
            if (info->takesSeveral(index) && isOneThing(value)) {
                value = asSeveral(value);
            }
            const bool isEmpty = mayBecome(value, asked);
            // Asked once, as asking tells what isn't a value, or can't be kept.
            const bool usable = isEmpty || (value.kind != OperandKind::error && !typeFromBroken(value, asked) &&
                                            isValue(value) && !mayOwn(value, "", asked));
            defaultOf.reset();
            if (usable && asked != Type::nothing && !meets(value, asked)) {
                reportMisfit(value, asked, info->parameterSpans[index],
                             std::format("`{}` is {}, but this is {}", context.names.text(name), describe(asked),
                                         describeOperand(value)));
            }
            const std::optional<std::uint32_t> interface = info->parameterInterfaces[index];
            // One not known before a body is checked is told by the calls leaving it out.
            if (usable && interface && !fitOf(defaultType(value), *interface, value.span).needs) {
                std::ignore = takenByInterface(value, *interface);
            }
            info->brokenDefaults[index] =
                context.collector.errorCount() > errorsBefore ? context.latestTold : std::nullopt;
            if (!info->brokenDefaults[index] && usable && !isEmpty && !context.holdsBlank(*info, defaultType(value))) {
                info->defaultsAlone[index] = defaultType(value);
            }
        }
        // A name taken is told here, once; the body keeps its receipt. A struct's fields are no variables, so one may
        // share a name with the script's; a line an interface asks for has no body, and a built-in one's parameters
        // have no names.
        if (info->builds || info->isAsked) {
            const BindingKind existing = context.scopes.findTaken(name).kind;
            if (existing != BindingKind::none && existing != BindingKind::partial) {
                // A scope can't hide the script's name, so it stays out of the defaults' reach.
                fieldsOutOfReach.push_back(name);
                continue;
            }
        } else if (const std::expected<void, ErrorCause> may = mayDefine(name, info->parameterSpans[index], nullptr);
                   !may) {
            info->parameterClashes[index] = may.error();
            clashingParameters.emplace_back(name, may.error());
            continue;
        }
        // One written wrong holds why, told at the first line; one with no type is unknown, as in an uncalled body.
        if (isBroken(inReach)) {
            newBrokenLocal(name, inReach, info->parameterSpans[index].start, context.brokenTypes.causeOf(inReach));
            continue;
        }
        if (inReach == Type::nothing) {
            newBrokenLocal(name, inReach, info->parameterSpans[index].start, unknown());
            continue;
        }
        newLocal(name, inReach, info->parameterSpans[index].start,
                 info->parameterMuts[index] ? LocalRole::variable : LocalRole::parameter);
    }
    context.scopes.close();
}

// The given parameters become the filler's first locals, in order, out of reach until a default to their right is
// worked out; the left-out ones' defaults are queued, each to be defined as its parameter.
void BodyChecker::startFilling() {
    filling = true;
    const CopyInfo& filler = context.copies[*copy];
    parameterLocals.assign(info->parameterNames.size(), std::nullopt);
    std::size_t next = 0;
    for (std::size_t index = 0; index < info->parameterNames.size(); ++index) {
        if (!filler.given[index]) {
            fillingParameters.push_back(index);
            queue(*info->defaults[index]);
            continue;
        }
        const auto local = static_cast<std::uint32_t>(body().locals.size());
        // A `mut` one is handed on by its address, so the definition's copy changes the caller's own.
        const bool isMut = info->parameterMuts[index];
        body().locals.push({.name = info->parameterNames[index],
                            .type = filler.parameterTypes[next++],
                            .storage = program::LocalId{.value = local},
                            .byAddress = isMut});
        roles.push_back(isMut ? LocalRole::variable : LocalRole::parameter);
        parameterLocals[index] = local;
    }
}

// The parameters left of `parameter` brought in reach, given or worked out; a name taken stays out, as the
// definition's check had it: a parameter's clash keeps its receipt, a field's is told where read.
void BodyChecker::bindGivenBefore(std::size_t parameter) {
    for (; boundParameters < parameter; ++boundParameters) {
        const base::NameId name = info->parameterNames[boundParameters];
        const std::optional<std::uint32_t> local = parameterLocals[boundParameters];
        if (!local) {
            continue;
        }
        if (context.scopes.findTaken(name).kind != BindingKind::none) {
            const std::optional<ErrorCause> clash =
                info->parameterClashes.empty() ? std::nullopt : info->parameterClashes[boundParameters];
            if (clash) {
                clashingParameters.emplace_back(name, *clash);
            } else if (info->builds) {
                fieldsOutOfReach.push_back(name);
            }
            continue;
        }
        context.scopes.define(
            name, {.kind = BindingKind::local, .id = *local, .definedAt = info->parameterSpans[boundParameters].start});
    }
    bindBlanksBefore(parameter);
}

/*
 * Before a left-out default: each `T` the parameters so far say, in reach. One its default names that nothing says yet
 * is told at the call, once, and is broken with that receipt (the user's choice, Dec 10 2026:
 * docs/design/arguments.md).
 */
void BodyChecker::bindBlanksBefore(std::size_t parameter) {
    if (info->builds || info->blanks.empty()) {
        return;
    }
    OrderedArguments soFar{.values = {}, .given = std::vector<bool>(parameterLocals.size(), false)};
    const base::Span callSpan = context.copies[*copy].madeBy.value();
    for (std::size_t index = 0; index < parameterLocals.size(); ++index) {
        if (const std::optional<std::uint32_t> local = parameterLocals[index]) {
            const Type type = body().locals[program::LocalId{.value = *local}].type;
            soFar.values.push_back({.kind = OperandKind::local, .span = callSpan, .type = type, .id = *local});
            soFar.given[index] = true;
        }
    }
    BlankArguments found;
    if (matchPatterns(*info, soFar, found)) {
        return;
    }
    const std::vector<UsedName> named = namesUsed(info->defaults[parameter]->begin, info->defaults[parameter]->end);
    for (std::size_t index = 0; index < info->blanks.size(); ++index) {
        const Blank& blank = info->blanks[index];
        if (blank.unnamedOf || context.scopes.findTaken(blank.name).kind != BindingKind::none) {
            continue;
        }
        if (!found[index].empty()) {
            if (const std::optional<Type> type = sharedType(found[index])) {
                context.scopes.define(blank.name, {.kind = BindingKind::type,
                                                   .id = static_cast<std::uint32_t>(*type),
                                                   .definedAt = blank.span.start});
            }
            continue;
        }
        if (std::ranges::contains(named, blank.name, &UsedName::name)) {
            const std::string_view blankName = context.names.text(blank.name);
            const std::string_view left = context.names.text(info->parameterNames[parameter]);
            const diagnostics::Reported told = context.reportError(
                diagnostics::Kind::blankDefaultUnknown, callSpan,
                std::format("`{}` leaves out `{}`, whose default needs `{}`, but nothing in the call gives `{}`",
                            context.textOf(callSpan), left, blankName, blankName),
                {{.text = std::format("give `{}` in the call, so it says what `{}` is", left, blankName)}});
            context.scopes.define(blank.name, Binding::broken(told, blank.span.start));
        }
    }
}

// The parameters with a local so far, given or worked out, and `value` as `parameter`'s, as a call would have them.
OrderedArguments BodyChecker::filledSoFar(std::size_t parameter, const Operand& value) {
    OrderedArguments arguments{.values = {}, .given = std::vector<bool>(parameterLocals.size(), false)};
    const base::Span callSpan = context.copies[*copy].madeBy.value();
    for (std::size_t index = 0; index < parameterLocals.size(); ++index) {
        if (index == parameter) {
            arguments.values.push_back(value);
        } else if (const std::optional<std::uint32_t> local = parameterLocals[index]) {
            const Type type = body().locals[program::LocalId{.value = *local}].type;
            arguments.values.push_back({.kind = OperandKind::local, .span = callSpan, .type = type, .id = *local});
        } else {
            continue;
        }
        arguments.given[index] = true;
    }
    return arguments;
}

/*
 * A default's type with a `T` in it: each `T` as the given parameters and the defaults worked out so far make it,
 * this default as if the caller had written it beside them, so `add(7 -> u8)` makes `b: T = 1` a u8, and `fill(3)`
 * makes `value: T = 0` an i64 (docs/design/arguments.md). None after telling a clash.
 */
TypeRead BodyChecker::blankDefaultType(std::size_t parameter, const Operand& value) {
    const OrderedArguments arguments = filledSoFar(parameter, value);
    const std::optional<std::vector<Type>> blanks = solvedBlanks(*info, arguments);
    if (!blanks) {
        const std::expected<void, ErrorCause> fine = blanksFine(*info, arguments);
        if (fine) {
            throw std::logic_error("blanks a default can't solve told no clash");
        }
        return std::unexpected(fine.error());
    }
    return context.replaced(*info->parameterPatterns[parameter], Context::placeholdersOf(*info), *blanks);
}

// A default's value, as if the caller had written it: its parameter's written type, else its own (a written number
// an i64 or an f64). One that is no value, or doesn't fit, leaves its parameter without a local, so no call is made.
void BodyChecker::takeDefault(std::size_t parameter) {
    Operand value = asValue(pop());
    if (info->takesSeveral(parameter) && isOneThing(value)) {
        value = asSeveral(value);
    }
    const base::NameId name = info->parameterNames[parameter];
    const auto fail = [&](ErrorCause cause) { defaultFailed = defaultFailed.value_or(cause); };
    std::optional<Type> declared = info->parameterTypes[parameter];
    const std::optional<Type> written = declared ? declared : info->parameterPatterns[parameter];
    if (typeFromBroken(value, written)) {
        fail(context.brokenTypes.causeOf(*written));
        return;
    }
    const bool isEmpty = written && mayBecome(value, *written);
    if (const std::expected<void, ErrorCause> isOne = isEmpty ? std::expected<void, ErrorCause>{} : isValue(value);
        !isOne) {
        fail(isOne.error());
        return;
    }
    if (info->parameterPatterns[parameter]) {
        const TypeRead read = blankDefaultType(parameter, value);
        if (!read) {
            fail(read.error());
            return;
        }
        declared = *read;
    }
    // A choice of written lists takes the written type, as one such list does.
    if (declared && isWaiting(value)) {
        settleAs(value.id, *declared, value.span);
        value.type = typeOfLocal(value.id);
    }
    if (declared && !meets(value, *declared)) {
        fail(reportMisfit(value, *declared, info->parameterSpans[parameter],
                          std::format("`{}` is {}, but this is {}", context.names.text(name), describe(*declared),
                                      describeOperand(value))));
        return;
    }
    // Asked here too: at the definition a parameter's type may not be known yet, so whether it holds a list neither.
    if (const std::optional<ErrorCause> told = mayOwn(value, "", declared)) {
        fail(*told);
        return;
    }
    const Type type = declared.value_or(defaultType(value));
    const program::InstructionId stored =
        own(value, type, MovedInto::definition, std::string(context.names.text(name)));
    const auto local = static_cast<std::uint32_t>(body().locals.size());
    body().locals.push({.name = name, .type = type, .storage = program::LocalId{.value = local}});
    // A `mut` one with a default was reported; as a variable its call says nothing more.
    roles.push_back(info->parameterMuts[parameter] ? LocalRole::variable : LocalRole::parameter);
    emit({.op = program::Op::writeLocal, .first = local, .second = stored.value});
    parameterLocals[parameter] = local;
}

/*
 * The definition's copy called with every parameter, its value returned. The copy is found first, so a filler pauses
 * for one whose return type must be worked out, as a call in a body does (bodyNeededAt); a parameter left without a
 * local was reported, and the filler's type stays unknown, so its calls are silent.
 */
std::optional<std::uint32_t> BodyChecker::callFilled() {
    if (filledCalled) {
        return std::nullopt;
    }
    const auto definition = context.copies[*copy].definition;
    const base::Span callSpan = context.copies[*copy].madeBy.value();
    std::vector<Operand> arguments;
    for (const std::optional<std::uint32_t> local : parameterLocals) {
        if (!local) {
            filledCalled = true;
            filledUnknown = defaultFailed.value();
            return std::nullopt;
        }
        const Type type = body().locals[program::LocalId{.value = *local}].type;
        arguments.push_back({.kind = OperandKind::local, .span = callSpan, .type = type, .id = *local});
    }
    const OrderedArguments ordered = {.values = arguments, .given = std::vector<bool>(arguments.size(), true)};
    const Fit fit = argumentsFit(*info, ordered);
    if (fit.needs) {
        return fit.needs;
    }
    // The copy a call with these arguments makes, each `T` put in; a struct has none: its fields are put together here.
    const std::optional<std::vector<Type>> key = info->builds || !fit.fits() ? std::nullopt : copyKey(*info, ordered);
    const std::optional<std::uint32_t> needed = key ? context.copyFor(definition, *key, callSpan, copy) : std::nullopt;
    context.copies[*copy].fills = needed;
    const bool isNeededFirst = !info->returnWritten || (info->returnsMut && givesPlaces());
    if (needed && isNeededFirst && context.copies[*needed].state == BodyState::unchecked) {
        return needed;
    }
    if (needed && givesPlaces() && !context.copies[*needed].failed) {
        const std::uint32_t placed = placeCopyOf(*needed, callSpan);
        context.copies[*copy].fills = placed;
        if (context.copies[placed].state == BodyState::unchecked) {
            return placed;
        }
    }
    filledCalled = true;
    const Operand callee = {.kind = OperandKind::function, .span = callSpan, .id = definition};
    const Operand result = callFunction(callee, arguments, callSpan);
    if (result.kind == OperandKind::nothing) {
        filledReturn = Type::nothing;
    } else if (result.kind == OperandKind::error) {
        filledUnknown = causeOf(result);
    } else {
        filledReturn = result.type;
        const program::InstructionId given = giveBack(result, result.type);
        emit({.op = program::Op::returnValue, .type = result.type, .first = given.value});
    }
    return std::nullopt;
}

// A default naming its own parameter or one after it: out of reach, since only those to its left are known when it
// is worked out. Reported here, so the name isn't called unknown.
std::optional<diagnostics::Reported> BodyChecker::reportedLaterParameter(base::NameId name, base::Span span) {
    if (!defaultOf) {
        return std::nullopt;
    }
    const auto found = std::ranges::find_if(info->parameterNames,
                                            [&](base::NameId parameter) { return parameter.value == name.value; });
    if (found == info->parameterNames.end()) {
        return std::nullopt;
    }
    const std::string_view owner = context.names.text(info->parameterNames[*defaultOf]);
    const std::string_view used = context.names.text(name);
    const std::string message = static_cast<std::size_t>(found - info->parameterNames.begin()) == *defaultOf
                                    ? std::format("`{}`'s default can't use `{}` itself", owner, used)
                                    : std::format("`{}`'s default can't use `{}`, which comes after it", owner, used);
    return context.reportError(diagnostics::Kind::defaultUsesLaterParameter, span, message,
                               {{.text = info->builds ? "a default may use only the fields above it"
                                                      : "a default may use only the parameters to its left"}});
}

} // namespace check
