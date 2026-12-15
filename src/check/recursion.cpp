// A function calling itself before any `return` says what it gives: the message, and the first line that fixes it.

#include "check/checker.h"

#include <algorithm>
#include <format>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

namespace check {

using program::Type;

namespace {

// Text put in just after a token.
struct Insertion {
    base::Position after;
    std::string text;
};

// As Caracal writes it; none for nothing, which has no spelling yet (docs/DESIGN.md "Still open").
std::optional<std::string> spelling(const Context& context, Type type) {
    if (type == Type::nothing || context.program.types.isFunction(type)) {
        return std::nullopt;
    }
    return context.program.types.name(type, context.names);
}

// Each parameter left untyped gets the copy's type, and `-> returns` follows the `)`; nothing when a parameter's type
// has no spelling.
std::optional<std::vector<Insertion>> typesWritten(const Context& context, const CopyInfo& copy,
                                                   const std::string& returns) {
    const FunctionInfo& info = context.functions[copy.definition];
    std::vector<Insertion> insertions;
    std::size_t next = 0;
    for (std::size_t index = 0; index < info.parameterTypes.size(); ++index) {
        // A filler has the types of the given parameters only: one left out keeps its line as written.
        if (!copy.given.empty() && !copy.given[index]) {
            continue;
        }
        const Type type = copy.parameterTypes[next++];
        if (info.parameterTypes[index] || info.parameterInterfaces[index] || info.parameterPatterns[index] ||
            info.parameterSignatures[index]) {
            continue;
        }
        const std::optional<std::string> name = spelling(context, type);
        if (!name) {
            return std::nullopt;
        }
        const base::Span span = info.parameterSpans[index];
        insertions.push_back({.after = {.value = span.start.value + span.length}, .text = ": " + *name});
    }
    // Inside a default, an unnamed function has parameters of its own.
    int unnamedDepth = 0;
    for (auto node = static_cast<std::uint32_t>(info.nodes.begin); node < info.bodyBegin; ++node) {
        const parse::NodeKind kind = context.node(node).kind;
        unnamedDepth += kind == parse::NodeKind::unnamedStart ? 1 : 0;
        unnamedDepth -= kind == parse::NodeKind::unnamedFunction ? 1 : 0;
        if (kind == parse::NodeKind::parameters && unnamedDepth == 0) {
            const base::Span closing = context.nodeSpan(node);
            insertions.push_back({.after = {.value = closing.start.value + closing.length}, .text = " -> " + returns});
        }
    }
    return insertions;
}

/*
 * The first line, from the name to `:=`, with the insertions made. Written on one line: a gap holding a line end (and
 * maybe a comment) between brackets becomes one space, or none just inside them.
 */
std::string firstLine(const Context& context, const FunctionInfo& info, const std::vector<Insertion>& insertions) {
    const lex::TokenIndex first = context.node(static_cast<std::uint32_t>(info.nodes.begin)).token;
    const lex::TokenIndex last = context.node(static_cast<std::uint32_t>(info.nodes.end - 1)).token;
    std::string line;
    auto insertion = insertions.begin();
    for (lex::TokenIndex token = first; token.value <= last.value; ++token.value) {
        const base::Span span = context.spanOf(token);
        if (token.value > first.value) {
            const lex::TokenIndex before = {.value = token.value - 1};
            const base::Span previous = context.spanOf(before);
            const base::Position gapStart = {.value = previous.start.value + previous.length};
            const std::string_view gap =
                context.textOf({.start = gapStart, .length = span.start.value - gapStart.value});
            const bool insideBracket = context.tokens.tokens[before].kind() == lex::TokenKind::leftParen ||
                                       context.tokens.tokens[token].kind() == lex::TokenKind::rightParen;
            if (!gap.contains('\n')) {
                line += gap;
            } else if (!insideBracket) {
                line += ' ';
            }
        }
        line += context.textOf(span);
        for (; insertion != insertions.end() && insertion->after.value == span.start.value + span.length; ++insertion) {
            line += insertion->text;
        }
    }
    return line;
}

// The first line with every type written; the return type `...` when no `return` gave one, then not a fix.
std::optional<diagnostics::Help> typesHelp(const Context& context, const CopyInfo& copy) {
    std::optional<std::string> returns = copy.returnType && !isBroken(*copy.returnType)
                                             ? spelling(context, *copy.returnType)
                                             : std::optional<std::string>();
    // What a blank is in this copy goes by the blank's name, so the line holds for every call.
    const FunctionInfo& definition = context.functions[copy.definition];
    const std::vector<Type> blanks = context.blankTypes(definition, copy.parameterTypes, copy.given);
    if (const auto blank = std::ranges::find(blanks, copy.returnType.value_or(Type::nothing)); blank != blanks.end()) {
        // A `p: Pair`'s has no name to write.
        const Blank& found = definition.blanks[static_cast<std::size_t>(blank - blanks.begin())];
        returns = found.unnamedOf ? std::nullopt : std::optional<std::string>(context.names.text(found.name));
    }
    const std::optional<std::vector<Insertion>> insertions = typesWritten(context, copy, returns.value_or("..."));
    if (!insertions) {
        return std::nullopt;
    }
    const std::string line = firstLine(context, context.functions[copy.definition], *insertions);
    if (!returns) {
        return diagnostics::Help{.text = "write what it gives after `->`: " + line};
    }
    diagnostics::Fix fix;
    for (const Insertion& insertion : *insertions) {
        fix.edits.push_back({.span = {.start = insertion.after, .length = 0}, .text = insertion.text});
    }
    return diagnostics::Help{.text = line, .fix = fix};
}

/*
 * The types written, then the other fix when a `return` inside an `if` or a loop is below the call: the base case moved
 * up, the usual shape of recursion (the user's choice, docs/design/functions.md).
 */
std::vector<diagnostics::Help> recursionHelp(const Context& context, const CopyInfo& copy) {
    if (context.functions[copy.definition].isUnnamed) {
        return {{.text = "give it a name, as in `f(x) -> f64 :=`"}};
    }
    std::vector<diagnostics::Help> helps;
    if (std::optional<diagnostics::Help> types = typesHelp(context, copy)) {
        helps.push_back(std::move(*types));
    }
    if (copy.baseCaseLine) {
        const std::string move =
            std::format("move the base case, with its `return` on line {}, above the call", *copy.baseCaseLine);
        helps.push_back({.text = helps.empty() ? move : "or " + move});
    }
    return helps;
}

} // namespace

// Whether the body is a block with no `return` of a value, so its text says it gives nothing (the user's rule,
// docs/design/functions.md). Asked once a copy, when it calls itself before any `return`.
bool Context::blockGivesNothing(const FunctionInfo& info) const {
    if (node(info.bodyBegin).kind != parse::NodeKind::blockStart) {
        return false;
    }
    for (auto at = info.bodyBegin; at < info.nodes.end; ++at) {
        if (node(at).kind == parse::NodeKind::returnValue) {
            return false;
        }
    }
    return true;
}

/*
 * A call of a function still open, so its return type is still to be worked out: it calls itself, directly or through
 * the functions paused above it (docs/design/functions.md). Told once for each caller and called function, when the
 * called copy's body ends.
 */
diagnostics::Reported BodyChecker::holdRecursion(std::uint32_t called) {
    const CopyInfo& calledCopy = context.copies[called];
    const std::optional<std::uint32_t> caller = copy ? std::optional(context.copies[*copy].definition) : std::nullopt;
    const auto told = std::ranges::find_if(context.reportedRecursion, [&](const ToldRecursion& one) {
        return one.caller == caller && one.called == calledCopy.definition;
    });
    if (told != context.reportedRecursion.end()) {
        return told->receipt;
    }
    const diagnostics::Held held = context.collector.hold();
    context.reportedRecursion.push_back({.caller = caller, .called = calledCopy.definition, .receipt = held.receipt});
    const auto at = std::ranges::find(context.openBodies, called);
    const std::uint32_t through = std::next(at) == context.openBodies.end() ? called : *std::next(at);
    const FunctionInfo& info = context.functions[calledCopy.definition];
    const FunctionInfo& throughInfo = context.functions[context.copies[through].definition];
    const std::string throughText =
        &throughInfo == &info ? std::string() : std::format(" through `{}`", context.nameOf(throughInfo));
    // A filler gives what the copy it calls gives: that copy's body says the type.
    context.pendingRecursion.push_back(
        {.copy = calledCopy.fills.value_or(called),
         .message = std::format("`{}` calls itself{} before any `return` says what it gives{}", context.nameOf(info),
                                throughText, info.isUnnamed ? "" : ", so write its return type after `->`"),
         .promise = held.promise});
    return held.receipt;
}

void Context::reportRecursion(std::uint32_t copy) {
    const auto ended = [copy](const PendingRecursion& pending) { return pending.copy == copy; };
    for (PendingRecursion& pending : pendingRecursion) {
        if (ended(pending)) {
            const diagnostics::Reported told =
                reportError(diagnostics::Kind::recursionNeedsReturnType, functions[copies[copy].definition].nameSpan,
                            std::move(pending.message), recursionHelp(*this, copies[copy]));
            collector.drop(pending.promise, told);
        }
    }
    std::erase_if(pendingRecursion, ended);
}

} // namespace check
