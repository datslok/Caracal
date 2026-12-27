#include "check/checker.h"

#include <deque>
#include <format>
#include <map>
#include <set>
#include <tuple>

// Windows given to functions that change them (docs/design/slices-as-inputs.md): a function whose first line writes
// `mut xs: List[f64]` takes only whole lists. With no type written its body tells, and every body it hands that list
// to: a window keeps its size, so one changing the size can't take it, nor one handing it where a whole list is asked.
// Settled once every body is checked, so a call may come before the body it calls, or lie inside it. Its cost grows
// with the calls handing a list on, each followed once.

namespace check {

namespace {

// Why a parameter's size changes: a line of its own body, or the call handing it to one that does.
struct Reason {
    std::optional<std::size_t> resized = std::nullopt;
    std::optional<std::size_t> handed = std::nullopt;
};

// Adds every parameter handed on, however deep, to one of those waiting, each with the nearest call leading there: a
// breadth-first walk back along the calls handing a list on.
void followBack(const WindowCalls& calls, std::map<ListParameter, Reason>& reasons,
                std::deque<ListParameter>& waiting) {
    std::map<ListParameter, std::vector<std::size_t>> handedTo;
    for (std::size_t index = 0; index < calls.handed.size(); ++index) {
        handedTo[calls.handed[index].to].push_back(index);
    }
    while (!waiting.empty()) {
        const auto into = handedTo.find(waiting.front());
        waiting.pop_front();
        if (into == handedTo.end()) {
            continue;
        }
        for (const std::size_t index : into->second) {
            const ListParameter from = calls.handed[index].from;
            if (reasons.emplace(from, Reason{.handed = index}).second) {
                waiting.push_back(from);
            }
        }
    }
}

// Every parameter whose size changes, replaced whole or not, each with the nearest reason, from the lines that change
// one.
std::map<ListParameter, Reason> spread(const WindowCalls& calls, bool replaces) {
    std::map<ListParameter, Reason> reasons;
    std::deque<ListParameter> waiting;
    for (std::size_t index = 0; index < calls.resized.size(); ++index) {
        const ParameterResized& resized = calls.resized[index];
        if ((resized.change == SizeChange::replaces) == replaces &&
            reasons.emplace(resized.parameter, Reason{.resized = index}).second) {
            waiting.push_back(resized.parameter);
        }
    }
    followBack(calls, reasons, waiting);
    return reasons;
}

std::string_view functionOf(const Context& context, std::uint32_t copy) {
    return context.nameOf(context.functions[context.copies[copy].definition]);
}

// Of a definition's copy, never a filler's, which numbers only the given ones.
std::string parameterName(const Context& context, ListParameter parameter) {
    const FunctionInfo& definition = context.functions[context.copies[parameter.copy].definition];
    return std::format("`{}`", context.names.text(definition.parameterNames[parameter.parameter]));
}

// A filler is never seen (docs/design/functions.md): past one, to the copy it hands the list to.
void passFillers(const Context& context, ListParameter& reached, Reason& reason,
                 const std::map<ListParameter, Reason>& reasons) {
    while (reason.handed && !context.copies[reached.copy].given.empty()) {
        reached = context.windowCalls.handed[*reason.handed].to;
        reason = reasons.at(reached);
    }
}

// "adds to `xs`", or "adds to it".
std::string saidOf(SizeChange change, std::string_view list) {
    switch (change) {
    case SizeChange::adds:
        return std::format("adds to {}", list);
    case SizeChange::removes:
        return std::format("takes elements out of {}", list);
    case SizeChange::empties:
        return std::format("empties {}", list);
    case SizeChange::changesRoom:
        return list == "it" ? "changes its room" : std::format("changes the room of {}", list);
    case SizeChange::replaces:
        break;
    }
    return std::format("replaces {}", list);
}

diagnostics::Help copyForOwn(std::string_view window, base::Span argument) {
    return copyInstead(std::format("for a list of its own, copy it: `{}.copy()`", window), argument);
}

// The message, its notes following the list from the call down to the line that changes its size.
diagnostics::Diagnostic cantResize(const Context& context, const WindowGiven& given,
                                   const std::map<ListParameter, Reason>& reasons) {
    const WindowCalls& calls = context.windowCalls;
    const std::string_view window = context.textOf(given.argument);
    ListParameter reached = given.to;
    Reason reason = reasons.at(reached);
    passFillers(context, reached, reason, reasons);
    const std::string parameter = parameterName(context, reached);
    const std::string does = reason.resized ? saidOf(calls.resized[*reason.resized].change, parameter)
                                            : std::format("changes the size of {}", parameter);
    std::vector<diagnostics::Note> notes;
    while (reason.handed) {
        const ParameterHanded& handed = calls.handed[*reason.handed];
        notes.push_back({.text = std::format("`{}` gives it to `{}` here", functionOf(context, handed.from.copy),
                                             functionOf(context, handed.to.copy)),
                         .span = handed.at});
        reached = handed.to;
        reason = reasons.at(reached);
        passFillers(context, reached, reason, reasons);
    }
    const ParameterResized& resized = calls.resized[reason.resized.value()];
    notes.push_back(
        {.text = std::format("`{}` {} here", functionOf(context, resized.parameter.copy), saidOf(resized.change, "it")),
         .span = resized.at});
    if (!given.asked.empty()) {
        return {.kind = diagnostics::Kind::sliceCantResize,
                .span = given.argument,
                .message = std::format("`{}` {}, but `{}` may give it a slice, which can't change size",
                                       functionOf(context, given.to.copy), does, given.asked),
                .notes = std::move(notes),
                .help = {{.text = given.wholeHelp}}};
    }
    return {.kind = diagnostics::Kind::sliceCantResize,
            .span = given.argument,
            .message = std::format("`{}` {}, but `{}` {} a slice, which can't change size",
                                   functionOf(context, given.to.copy), does, window, given.isPicked ? "may be" : "is"),
            .notes = std::move(notes),
            .help = {copyForOwn(window, given.argument)}};
}

// Every parameter handed on to where only a whole list is taken, each with the nearest call leading there.
std::map<ListParameter, Reason> spreadWhole(const WindowCalls& calls) {
    std::map<ListParameter, Reason> reasons;
    std::deque<ListParameter> waiting;
    for (std::size_t index = 0; index < calls.handed.size(); ++index) {
        const ParameterHanded& handed = calls.handed[index];
        if (handed.whole && reasons.emplace(handed.from, Reason{.handed = index}).second) {
            waiting.push_back(handed.from);
        }
    }
    followBack(calls, reasons, waiting);
    return reasons;
}

// "`double` takes only a whole list for `xs`, but `u[0 .. 1]` is a slice".
diagnostics::Diagnostic takesWhole(Context& context, const WholeAsked& whole, base::Span argument, bool mayBeList) {
    const FunctionInfo& called = context.functions[whole.definition];
    const std::string input = whole.signature ? "" : std::format(" for {}", context.inputName(called, whole.parameter));
    const std::string_view window = context.textOf(argument);
    const std::optional<diagnostics::Help> say = takeSliceHelp(context, whole);
    return {.kind = diagnostics::Kind::wrongArgumentType,
            .span = argument,
            .message = std::format("`{}` takes only a whole list{}, but `{}` {} a slice", wholeAsker(context, whole),
                                   input, window, mayBeList ? "may be" : "is"),
            .help = {say ? *say : copyForOwn(window, argument)}};
}

// The same for a function with no type written, its notes following the list down to the call asking for a whole one.
diagnostics::Diagnostic needsWhole(Context& context, const WindowGiven& given,
                                   const std::map<ListParameter, Reason>& reasons) {
    const WindowCalls& calls = context.windowCalls;
    ListParameter reached = given.to;
    Reason reason = reasons.at(reached);
    passFillers(context, reached, reason, reasons);
    const std::string parameter = parameterName(context, reached);
    std::vector<diagnostics::Note> notes;
    const ParameterHanded* handed = &calls.handed[*reason.handed];
    while (!handed->whole) {
        ListParameter to = handed->to;
        reason = reasons.at(to);
        passFillers(context, to, reason, reasons);
        notes.push_back({.text = std::format("`{}` gives it to `{}` here", functionOf(context, handed->from.copy),
                                             functionOf(context, to.copy)),
                         .span = handed->at});
        handed = &calls.handed[*reason.handed];
    }
    notes.push_back({.text = std::format("`{}` gives it to `{}` here, which takes only a whole list",
                                         functionOf(context, handed->from.copy), wholeAsker(context, *handed->whole)),
                     .span = handed->at});
    const std::string_view window = context.textOf(given.argument);
    const std::string gives = given.asked.empty()
                                  ? std::format("`{}` {} a slice", window, given.isPicked ? "may be" : "is")
                                  : std::format("`{}` may give it a slice", given.asked);
    std::vector<diagnostics::Help> help;
    if (const std::optional<diagnostics::Help> say = takeSliceHelp(context, *handed->whole)) {
        help.push_back(*say);
    }
    if (!given.asked.empty()) {
        help.push_back({.text = given.wholeHelp});
    } else if (help.empty()) {
        help.push_back(copyForOwn(window, given.argument));
    }
    return {.kind = diagnostics::Kind::wrongArgumentType,
            .span = given.argument,
            .message = std::format("`{}` needs a whole list for {}, but {}", functionOf(context, given.to.copy),
                                   parameter, gives),
            .notes = std::move(notes),
            .help = std::move(help)};
}

} // namespace

// A function's body may change the size of its `mut` list parameter, or hand it to one that may.
void BodyChecker::noteSizeChange(const Operand& list, SizeChange change, base::Span at) {
    for (const std::uint32_t parameter : parametersThatAre(list)) {
        context.windowCalls.resized.push_back(
            {.parameter = {.copy = *copy, .parameter = parameter}, .change = change, .at = at});
    }
}

// This body's own parameters the list may be, whole: one of them, or what `same(xs)` gave back.
std::vector<std::uint32_t> BodyChecker::parametersThatAre(const Operand& list) {
    const std::optional<ListPlace> place = copy ? placeOfList(list) : std::nullopt;
    std::vector<std::uint32_t> found;
    if (!place) {
        return found;
    }
    for (const ListPlace& one : everyPlace(*place)) {
        if (one.path.empty() && one.variable < parameterCount()) {
            found.push_back(one.variable);
        }
    }
    return found;
}

// Whether the type the function is called through says that it may be given a slice there.
bool BodyChecker::saysSlice(const Operand& callee, std::size_t parameter) const {
    const std::size_t unwritten = callee.writtenParts.size();
    return callee.signature && parameter >= unwritten &&
           context.program.types.shape(*callee.signature).slicesInput(parameter - unwritten);
}

// Each window this call gives to a parameter that may change, and each of this body's own list parameters it hands
// on whole; numbered among the arguments given, as the called copy numbers its parameters. One that `callee`'s written
// type says may be a slice was settled where the function was given (noteTakesSlices). A function that only reads is
// asked too, as the type it is called through may say `mut List[f64]`.
void BodyChecker::noteWindowCalls(const FunctionInfo& called, const Operand& callee, const OrderedArguments& arguments,
                                  std::uint32_t made, base::Span callSpan) {
    std::uint32_t at = 0;
    for (std::size_t index = 0; index < arguments.given.size(); ++index) {
        if (!arguments.given[index]) {
            continue;
        }
        const Operand& argument = arguments.values[at];
        const ListParameter to = {.copy = made, .parameter = at++};
        if (!context.program.types.isList(argument.type)) {
            continue;
        }
        const std::optional<WholeAsked> whole = wholeAsked(called, callee, index);
        if (!whole && (!called.parameterMuts[index] || saysSlice(callee, index))) {
            continue;
        }
        const bool isPicked = pickedWindow(argument) != nullptr;
        const GivenLook* window = windowLook(argument);
        if (window != nullptr || isPicked) {
            const bool mayBeList = isPicked || window->word || mayBeWhole(argument);
            context.windowCalls.given.push_back(
                {.to = to, .argument = argument.span, .whole = whole, .isPicked = mayBeList});
            continue;
        }
        for (const std::uint32_t parameter : parametersThatAre(argument)) {
            context.windowCalls.handed.push_back(
                {.from = {.copy = *copy, .parameter = parameter}, .to = to, .at = callSpan, .whole = whole});
        }
    }
}

// Where a function is checked as written, a call of what an interface or a function's type asks for has no body to wait
// for: a window given where only a whole list is taken is told at once.
std::optional<ErrorCause> BodyChecker::refuseSliceAsked(const FunctionInfo& called, const Operand& callee,
                                                        const OrderedArguments& arguments) {
    std::optional<ErrorCause> told;
    for (std::size_t index = 0; index < arguments.values.size(); ++index) {
        const Operand& argument = arguments.values[index];
        const GivenLook* window = windowLook(argument);
        const bool isPicked = pickedWindow(argument) != nullptr;
        const std::optional<WholeAsked> whole =
            window != nullptr || isPicked ? wholeAsked(called, callee, index) : std::nullopt;
        if (!whole) {
            continue;
        }
        const bool mayBeList = isPicked || window->word || mayBeWhole(argument);
        diagnostics::Diagnostic said = takesWhole(context, *whole, argument.span, mayBeList);
        const ErrorCause cause =
            context.reportError(said.kind, argument.span, std::move(said.message), std::move(said.help));
        context.windowCalls.toldAsWritten.push_back(argument.span);
        told = told.value_or(cause);
    }
    return told;
}

// The parameters of methods told to need whole lists where their interface may give a slice.
static std::set<std::pair<std::uint32_t, std::uint32_t>>
toldByInterface(const Context& context, const std::map<ListParameter, Reason>& resizing,
                const std::map<ListParameter, Reason>& wholes, const std::map<ListParameter, Reason>& replacing) {
    std::set<std::pair<std::uint32_t, std::uint32_t>> found;
    for (const WindowGiven& given : context.windowCalls.given) {
        const bool isTold = resizing.contains(given.to) || wholes.contains(given.to) || replacing.contains(given.to);
        if (given.isByInterface && isTold) {
            found.emplace(context.copies[given.to.copy].definition, given.to.parameter);
        }
    }
    return found;
}

// Told once for each window written, though several copies of the function around it give it. A method told for its
// interface isn't told again where a call gives it a slice: the function taking the interface asked rightly.
void settleWindowCalls(Context& context) {
    const WindowCalls& calls = context.windowCalls;
    if (calls.given.empty()) {
        return;
    }
    const std::map<ListParameter, Reason> resizing = spread(calls, false);
    const std::map<ListParameter, Reason> replacing = spread(calls, true);
    const std::map<ListParameter, Reason> wholes = spreadWhole(calls);
    const std::set<std::pair<std::uint32_t, std::uint32_t>> byInterface =
        toldByInterface(context, resizing, wholes, replacing);
    // By place, and for an interface by method too, as one `implements` may promise several.
    std::set<std::tuple<std::uint32_t, std::uint32_t, std::uint32_t>> told;
    for (const base::Span& written : calls.toldAsWritten) {
        told.emplace(written.start.value, written.length, 0);
    }
    for (const WindowGiven& given : calls.given) {
        const CopyInfo& taking = context.copies[given.to.copy];
        const std::tuple<std::uint32_t, std::uint32_t, std::uint32_t> place = {
            given.argument.start.value, given.argument.length, given.isByInterface ? taking.definition + 1 : 0};
        const bool isCovered = !given.isByInterface && taking.given.empty() &&
                               byInterface.contains({taking.definition, given.to.parameter});
        if (isCovered || told.contains(place)) {
            continue;
        }
        if (resizing.contains(given.to)) {
            // By its body even where its first line says it, as that names the line.
            context.collector.report(cantResize(context, given, resizing));
        } else if (given.whole) {
            context.collector.report(takesWhole(context, *given.whole, given.argument, given.isPicked));
        } else if (wholes.contains(given.to)) {
            context.collector.report(needsWhole(context, given, wholes));
        } else if (replacing.contains(given.to)) {
            context.collector.report(
                {.kind = diagnostics::Kind::notBuiltYet,
                 .span = given.argument,
                 .message = std::format(
                     "giving a slice to a function that replaces its list whole, as `{}` does, isn't built yet",
                     functionOf(context, given.to.copy))});
        } else {
            continue;
        }
        told.insert(place);
    }
}

} // namespace check
