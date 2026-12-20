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

} // namespace

std::optional<OrderedArguments> argumentsInOrder(const FunctionInfo& called, const std::vector<Operand>& arguments) {
    std::vector<std::optional<std::size_t>> given(called.parameterNames.size());
    bool namedSeen = false;
    for (std::size_t index = 0; index < arguments.size(); ++index) {
        std::optional<std::size_t> parameter = index;
        if (arguments[index].argumentName) {
            namedSeen = true;
            parameter = parameterNamed(called, *arguments[index].argumentName);
        } else if (namedSeen) {
            return std::nullopt;
        }
        if (!parameter || *parameter >= given.size() || given[*parameter]) {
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
 * Unnamed arguments fill the parameters from the left, then each named one its parameter (docs/design/functions.md).
 * Every mistake is told; a parameter a message's fix would fill counts as given, so one mistake gives one message.
 * The values were already worked out left to right as written; only their order changes here.
 */
std::expected<OrderedArguments, ErrorCause>
BodyChecker::matchArguments(const FunctionInfo& called, const Operand& callee, const std::vector<Operand>& arguments) {
    if (std::optional<OrderedArguments> ordered = argumentsInOrder(called, arguments)) {
        return *ordered;
    }
    const std::string_view name = context.nameOf(called);
    const std::size_t count = called.parameterNames.size();
    std::size_t placed = 0;
    while (placed < arguments.size() && !arguments[placed].argumentName) {
        ++placed;
    }
    // The first mistake's cause: every mistake is told.
    std::optional<ErrorCause> broken;
    const auto told = [&](ErrorCause cause) { broken = broken.value_or(cause); };
    if (placed > count && called.unreadMember) {
        told(*called.unreadMember);
    } else if (placed > count) {
        // A method's `self`, or an unnamed function's own value, isn't written in the brackets, so it isn't counted.
        const std::size_t unwritten = called.methodOf || called.isUnnamed ? 1 : 0;
        const std::size_t takes = count - unwritten;
        told(context.reportError(
            diagnostics::Kind::wrongArgumentCount, callee.span,
            std::format("`{}` {} {}{}, but was given {}", name, called.builds ? "has" : "takes", takes,
                        (called.builds ? " field" : " argument") + std::string(takes == 1 ? "" : "s"),
                        arguments.size() - unwritten)));
    }
    std::vector<std::optional<std::size_t>> given(count);
    std::vector<bool> settled(count, false);
    for (std::size_t index = 0; index < placed && index < count; ++index) {
        given[index] = index;
        settled[index] = true;
    }
    // A name written further on settles its parameter before an unnamed argument's help picks one.
    for (std::size_t index = placed; index < arguments.size(); ++index) {
        if (arguments[index].argumentName) {
            if (const std::optional<std::size_t> parameter = parameterNamed(called, *arguments[index].argumentName)) {
                settled[*parameter] = true;
            }
        }
    }
    for (std::size_t index = placed; index < arguments.size(); ++index) {
        const Operand& argument = arguments[index];
        if (!argument.argumentName) {
            told(reportUnnamedAfterNamed(argument, called, settled));
            continue;
        }
        const std::optional<std::size_t> parameter = parameterNamed(called, *argument.argumentName);
        if (!parameter) {
            told(called.unreadMember ? *called.unreadMember : reportUnknownParameter(argument, called, settled));
            continue;
        }
        if (given[*parameter]) {
            told(context.reportError(diagnostics::Kind::givenTwice, argument.argumentNameSpan,
                                     std::format("`{}` is given twice", context.names.text(*argument.argumentName))));
            continue;
        }
        given[*parameter] = index;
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

// Named for the first parameter still to be given, the one it would fill once named: `damping = 0.3`.
diagnostics::Reported BodyChecker::reportUnnamedAfterNamed(const Operand& argument, const FunctionInfo& called,
                                                           std::vector<bool>& settled) {
    std::vector<diagnostics::Help> help;
    const auto open = std::ranges::find(settled, false);
    if (open != settled.end()) {
        *open = true;
        const auto parameter = static_cast<std::size_t>(open - settled.begin());
        const std::string named =
            std::format("{} = {}", context.names.text(called.parameterNames[parameter]), context.textOf(argument.span));
        help.push_back({.text = std::format("name this one too: `{}`", named),
                        .fix = diagnostics::Fix{.edits = {{.span = argument.span, .text = named}}}});
    }
    return context.reportError(diagnostics::Kind::unnamedAfterNamed, argument.span,
                               "an unnamed argument can't follow a named one", std::move(help));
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
