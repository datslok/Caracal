#include "check/checker.h"
#include "check/suggest.h"

#include <algorithm>
#include <format>
#include <optional>
#include <stdexcept>
#include <vector>

namespace check {

namespace {

std::optional<std::size_t> parameterNamed(const FunctionInfo& called, base::NameId name) {
    for (std::size_t index = 0; index < called.parameterNames.size(); ++index) {
        if (called.parameterNames[index].value == name.value) {
            return index;
        }
    }
    return std::nullopt;
}

// Where an argument stands in the call as written, from 0, a method's `self` before the first.
std::size_t placeOf(const std::vector<Operand>& arguments, std::size_t index) {
    return arguments[index].argumentPlace.value_or(index);
}

// The parameter an argument goes to: by its name, or else by its place; none if no parameter has either.
std::optional<std::size_t> parameterOf(const FunctionInfo& called, const std::vector<Operand>& arguments,
                                       std::size_t index) {
    if (arguments[index].argumentName) {
        return parameterNamed(called, *arguments[index].argumentName);
    }
    const std::size_t place = placeOf(arguments, index);
    return place < called.parameterNames.size() ? std::optional(place) : std::nullopt;
}

// What a call gives without writing it in the brackets: a method's `self`, or an unnamed function's own value.
std::size_t unwrittenArguments(const FunctionInfo& called) {
    return called.methodOf || called.isUnnamed ? 1 : 0;
}

// `takes 3 arguments`, or for a struct `has 2 fields`.
std::string takesHowMany(const FunctionInfo& called) {
    const std::size_t takes = called.parameterNames.size() - unwrittenArguments(called);
    return std::format("{} {} {}{}", called.builds ? "has" : "takes", takes, called.builds ? "field" : "argument",
                       takes == 1 ? "" : "s");
}

} // namespace

std::optional<OrderedArguments> argumentsInOrder(const FunctionInfo& called, const std::vector<Operand>& arguments) {
    std::vector<std::optional<std::size_t>> given(called.parameterNames.size());
    for (std::size_t index = 0; index < arguments.size(); ++index) {
        const std::optional<std::size_t> parameter = parameterOf(called, arguments, index);
        if (!parameter || given[*parameter]) {
            return std::nullopt;
        }
        given[*parameter] = index;
    }
    OrderedArguments ordered;
    for (std::size_t parameter = 0; parameter < given.size(); ++parameter) {
        ordered.given.push_back(given[parameter].has_value());
        if (given[parameter]) {
            ordered.values.push_back(arguments[*given[parameter]]);
        } else if (!called.defaults[parameter]) {
            return std::nullopt;
        }
    }
    return ordered;
}

/*
 * A named argument goes to its parameter, an unnamed one to the place it stands in, and two at one parameter are a
 * mistake (docs/design/arguments.md). Every mistake is told; a parameter a message's help names counts as given, so one
 * mistake gives one message. The values were already worked out left to right as written; only their order changes
 * here.
 */
std::expected<OrderedArguments, ErrorCause>
BodyChecker::matchArguments(const FunctionInfo& called, const Operand& callee, const std::vector<Operand>& arguments) {
    if (std::optional<OrderedArguments> ordered = argumentsInOrder(called, arguments)) {
        return *ordered;
    }
    const std::string_view name = context.nameOf(called);
    const std::size_t count = called.parameterNames.size();
    // The first mistake's cause: every mistake is told.
    std::optional<ErrorCause> broken;
    const auto told = [&](ErrorCause cause) { broken = broken.value_or(cause); };
    std::vector<std::optional<std::size_t>> given(count);
    // Settled before the first message, so its help names only a parameter no argument goes to.
    std::vector<bool> settled(count, false);
    for (std::size_t index = 0; index < arguments.size(); ++index) {
        if (const std::optional<std::size_t> parameter = parameterOf(called, arguments, index)) {
            settled[*parameter] = true;
        }
    }
    bool namedSeen = false;
    bool tooManyTold = false;
    for (std::size_t index = 0; index < arguments.size(); ++index) {
        const Operand& argument = arguments[index];
        namedSeen = namedSeen || argument.argumentName.has_value();
        const std::optional<std::size_t> parameter = parameterOf(called, arguments, index);
        if (!parameter && called.unreadMember) {
            told(*called.unreadMember);
        } else if (!parameter && argument.argumentName) {
            told(reportUnknownParameter(argument, called, settled));
        } else if (!parameter && !tooManyTold) {
            tooManyTold = true;
            told(namedSeen ? reportPastTheLast(argument, placeOf(arguments, index), called, settled)
                           : context.reportError(diagnostics::Kind::wrongArgumentCount, callee.span,
                                                 std::format("`{}` {}, but was given {}", name, takesHowMany(called),
                                                             arguments.size() - unwrittenArguments(called))));
        } else if (parameter && given[*parameter]) {
            told(argument.argumentName
                     ? context.reportError(
                           diagnostics::Kind::givenTwice, argument.argumentNameSpan,
                           std::format("`{}` is given twice", context.names.text(*argument.argumentName)))
                     : reportPlaceTaken(argument, *parameter, arguments[*given[*parameter]], called, settled));
        } else if (parameter) {
            given[*parameter] = index;
        }
    }
    std::vector<std::string_view> missing;
    for (std::size_t index = 0; index < count; ++index) {
        if (settled[index] || called.defaults[index]) {
            continue;
        }
        // One whose type is broken, as a field holding its own struct, couldn't be given: its mistake says it.
        const std::optional<program::Type> type = called.parameterTypes[index];
        if (type && isBroken(*type)) {
            told(context.brokenTypes.causeOf(*type));
            continue;
        }
        missing.push_back(context.names.text(called.parameterNames[index]));
    }
    if (!missing.empty()) {
        const std::string_view what = missing.size() == 1 ? "an argument" : "arguments";
        told(context.reportError(diagnostics::Kind::missingArgument, callee.span,
                                 called.builds
                                     ? std::format("{} {} missing", listed(missing), missing.size() == 1 ? "is" : "are")
                                     : std::format("`{}` needs {} for {}", name, what, listed(missing))));
    }
    if (!broken) {
        throw std::logic_error("arguments that don't match their parameters gave no message");
    }
    return std::unexpected(*broken);
}

// `f(1, c = 3, 2)`: `2` stands third, but `c` was given by its name before it.
diagnostics::Reported BodyChecker::reportPlaceTaken(const Operand& argument, std::size_t parameter,
                                                    const Operand& before, const FunctionInfo& called,
                                                    std::vector<bool>& settled) {
    const std::string_view taken = context.names.text(called.parameterNames[parameter]);
    return context.reportError(diagnostics::Kind::givenTwice, argument.span,
                               std::format("`{}` stands in `{}`'s place, but `{}` is already given `{}`",
                                           context.textOf(argument.span), taken, taken, context.textOf(before.span)),
                               nameWhatItIsFor(argument, called, settled));
}

// `f(b = 2, a = 1, 3, 4)` where `f` takes three.
diagnostics::Reported BodyChecker::reportPastTheLast(const Operand& argument, std::size_t place,
                                                     const FunctionInfo& called, std::vector<bool>& settled) {
    return context.reportError(diagnostics::Kind::wrongArgumentCount, argument.span,
                               std::format("`{}` stands in place {}, but `{}` {}", context.textOf(argument.span),
                                           place + 1 - unwrittenArguments(called), context.nameOf(called),
                                           takesHowMany(called)),
                               nameWhatItIsFor(argument, called, settled));
}

// An argument with no free place may be meant for a parameter nothing else goes to: a fix if there is one, each named
// if there are several. They then count as given.
std::vector<diagnostics::Help> BodyChecker::nameWhatItIsFor(const Operand& argument, const FunctionInfo& called,
                                                            std::vector<bool>& settled) {
    std::vector<std::string> open;
    for (std::size_t parameter = 0; parameter < settled.size(); ++parameter) {
        if (!settled[parameter]) {
            settled[parameter] = true;
            open.emplace_back(context.names.text(called.parameterNames[parameter]));
        }
    }
    if (open.empty()) {
        return {};
    }
    if (open.size() > 1) {
        return {{.text = "name the one it is for, " + eitherOf(open)}};
    }
    const std::string named = std::format("{} = {}", open.front(), context.textOf(argument.span));
    return {{.text = std::format("name the one it is for: `{}`", named),
             .fix = diagnostics::Fix{.edits = {{.span = argument.span, .text = named}}}}};
}

// The nearest parameter's name suggested, as for an unknown name; the parameter it suggests counts as given.
diagnostics::Reported BodyChecker::reportUnknownParameter(const Operand& argument, const FunctionInfo& called,
                                                          std::vector<bool>& settled) {
    const std::string_view typed = context.names.text(*argument.argumentName);
    std::vector<std::string_view> candidates;
    for (const base::NameId parameter : called.parameterNames) {
        candidates.push_back(context.names.text(parameter));
    }
    std::vector<diagnostics::Help> help;
    if (const std::optional<std::size_t> closest = closestName(typed, candidates)) {
        settled[*closest] = true;
        help.push_back({.text = std::format("did you mean `{}`?", candidates[*closest]),
                        .fix = diagnostics::Fix{.edits = {{.span = argument.argumentNameSpan,
                                                           .text = std::string(candidates[*closest])}}}});
    }
    return context.reportError(diagnostics::Kind::unknownParameter, argument.argumentNameSpan,
                               std::format("`{}` has no {} `{}`", context.names.text(called.name),
                                           called.builds ? "field" : "parameter", typed),
                               std::move(help));
}

} // namespace check
