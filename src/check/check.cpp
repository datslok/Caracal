#include "check/check.h"

#include "check/checker.h"

#include <algorithm>
#include <format>
#include <utility>

namespace check {

namespace {

using program::Type;

void defineBuiltIns(Context& context) {
    for (const BuiltIn& builtIn : builtIns()) {
        if (const std::optional<base::NameId> name = context.names.find(builtIn.text)) {
            context.scopes.defineGlobal(*name, {.kind = builtIn.kind,
                                                .id = static_cast<std::uint32_t>(builtIn.type),
                                                .builtIn = true,
                                                .definedAt = {}});
        }
    }
}

// Every function gets its name before any body is read, so functions may be used above where they are defined.
std::vector<parse::NodeRange> collectFunctions(Context& context) {
    std::vector<parse::NodeRange> scriptStatements;
    std::vector<std::uint32_t> brokenDefinitions;
    for (const parse::NodeRange& statement : parse::topLevelStatements(context.tree)) {
        const auto last = static_cast<std::uint32_t>(statement.end - 1);
        if (context.node(last).kind != parse::NodeKind::function) {
            scriptStatements.push_back(statement);
            for (auto node = static_cast<std::uint32_t>(statement.begin); node < statement.end; ++node) {
                const parse::NodeKind kind = context.node(node).kind;
                const base::NameId name = context.nameAt(node);
                if (kind == parse::NodeKind::bindingName && !context.scriptVariables[name.value]) {
                    context.scriptVariables[name.value] = context.nodeSpan(node).start;
                }
                if (kind == parse::NodeKind::invalidDefinition && node + 1 == statement.end) {
                    brokenDefinitions.push_back(node);
                }
            }
            continue;
        }
        const auto first = static_cast<std::uint32_t>(statement.begin);
        FunctionInfo info = {.nodes = statement, .name = context.nameAt(first), .nameSpan = context.nodeSpan(first)};
        const auto id = static_cast<std::uint32_t>(context.functions.size());
        const Binding& existing = context.scopes.find(info.name);
        const std::string_view text = context.names.text(info.name);
        if (existing.kind == BindingKind::none) {
            context.scopes.defineGlobal(info.name,
                                        {.kind = BindingKind::function, .id = id, .definedAt = info.nameSpan.start});
            info.bound = true;
        } else if (existing.builtIn) {
            context.report(diagnostics::Kind::alreadyDefined, info.nameSpan, std::format("`{}` is built in", text),
                           {{.text = "pick another name"}});
        } else {
            context.report(diagnostics::Kind::alreadyDefined, info.nameSpan,
                           std::format("`{}` is already defined on line {}", text, context.lineOf(existing.definedAt)));
        }
        context.functions.push_back(std::move(info));
        context.program.functions.push(
            {.name = context.functions.back().name, .at = context.functions.back().nameSpan.start});
    }
    // A top-level line that couldn't be read: its name is accepted in silence everywhere.
    for (const std::uint32_t node : brokenDefinitions) {
        const base::NameId name = context.nameAt(node);
        if (context.scopes.find(name).kind == BindingKind::none) {
            context.scopes.defineGlobal(name, {.kind = BindingKind::broken, .definedAt = context.nodeSpan(node).start});
        }
    }
    return scriptStatements;
}

// A type written in a function's first line: so far one name, i64 or f64.
std::optional<Type> typeAt(Context& context, const TreeShape& shape, std::uint32_t typeRoot) {
    const std::uint32_t begin = shape.subtreeBegin(typeRoot);
    const base::Span span = context.nodeSpan(begin);
    if (begin != typeRoot || context.node(typeRoot).kind != parse::NodeKind::name) {
        context.report(diagnostics::Kind::notAType, span, "expected a type, such as i64 or f64");
        return std::nullopt;
    }
    const base::NameId name = context.nameAt(typeRoot);
    const Binding& binding = context.scopes.find(name);
    switch (binding.kind) {
    case BindingKind::type:
        return static_cast<Type>(binding.id);
    case BindingKind::typeNotBuilt:
        context.report(diagnostics::Kind::notBuiltYet, span,
                       std::format("`{}` isn't built yet; so far there are i64 and f64", context.names.text(name)));
        return std::nullopt;
    case BindingKind::none:
        context.reportUnknown(name, span);
        return std::nullopt;
    case BindingKind::broken:
        return std::nullopt;
    default:
        context.report(diagnostics::Kind::notAType, span, "expected a type, such as i64 or f64");
        return std::nullopt;
    }
}

void readSignature(Context& context, FunctionInfo& info) {
    const TreeShape shape(context.tree, info.nodes);
    const auto functionNode = static_cast<std::uint32_t>(info.nodes.end - 1);
    info.bodyBegin = shape.subtreeBegin(functionNode - 1);
    if (context.node(info.bodyBegin - 1).kind == parse::NodeKind::returnType) {
        info.returnWritten = true;
        info.returnType = typeAt(context, shape, info.bodyBegin - 2);
    }
    for (auto node = static_cast<std::uint32_t>(info.nodes.begin); node < info.bodyBegin; ++node) {
        const parse::NodeKind kind = context.node(node).kind;
        if (kind != parse::NodeKind::parameter && kind != parse::NodeKind::typedParameter) {
            continue;
        }
        const std::uint32_t nameNode = shape.subtreeBegin(node);
        const base::Span span = context.nodeSpan(nameNode);
        std::optional<Type> type;
        if (kind == parse::NodeKind::typedParameter) {
            type = typeAt(context, shape, node - 2);
        } else {
            context.report(diagnostics::Kind::notBuiltYet, span, "a parameter without a type isn't built yet",
                           {{.text = std::format("write one, as in `{}: f64`", context.textOf(span))}});
        }
        info.signatureBroken = info.signatureBroken || !type;
        info.parameterNames.push_back(context.nameAt(nameNode));
        info.parameterSpans.push_back(span);
        info.parameterTypes.push_back(type.value_or(Type::nothing));
    }
}

// The functions whose return type is left out that this one calls: their bodies must be checked first.
std::vector<std::uint32_t> callsToWorkOut(const Context& context, const FunctionInfo& info) {
    std::vector<std::uint32_t> called;
    for (std::uint32_t node = info.bodyBegin; node + 1 < info.nodes.end; ++node) {
        if (context.node(node).kind != parse::NodeKind::callStart ||
            context.node(node - 1).kind != parse::NodeKind::name) {
            continue;
        }
        const Binding& binding = context.scopes.find(context.nameAt(node - 1));
        const bool known = std::ranges::find(called, binding.id) != called.end();
        if (binding.kind == BindingKind::function && !context.functions[binding.id].returnWritten && !known) {
            called.push_back(binding.id);
        }
    }
    return called;
}

/*
 * The order to check bodies in: a function whose return type is left out after every such function it calls, found
 * by a depth-first walk with its own stack. A walk that comes back to a function still open has found a function
 * that calls itself, which must write its return type (docs/design/functions.md).
 */
std::vector<std::uint32_t> checkingOrder(Context& context) {
    enum class State : std::uint8_t { unseen, open, done };
    const std::size_t count = context.functions.size();
    std::vector<State> states(count, State::unseen);
    std::vector<std::vector<std::uint32_t>> calls(count);
    for (std::uint32_t id = 0; id < count; ++id) {
        if (!context.functions[id].returnWritten) {
            calls[id] = callsToWorkOut(context, context.functions[id]);
        }
    }
    std::vector<std::uint32_t> order;
    for (std::uint32_t root = 0; root < count; ++root) {
        if (context.functions[root].returnWritten || states[root] != State::unseen) {
            continue;
        }
        // Each open function and how many of its calls have been followed.
        std::vector<std::pair<std::uint32_t, std::size_t>> stack = {{root, 0}};
        states[root] = State::open;
        while (!stack.empty()) {
            auto& [current, next] = stack.back();
            if (next == calls[current].size()) {
                states[current] = State::done;
                order.push_back(current);
                stack.pop_back();
                continue;
            }
            const std::uint32_t callee = calls[current][next++];
            if (states[callee] == State::unseen) {
                states[callee] = State::open;
                stack.emplace_back(callee, 0);
                continue;
            }
            if (states[callee] != State::open) {
                continue;
            }
            const FunctionInfo& looped = context.functions[callee];
            const std::string_view name = context.names.text(looped.name);
            std::string message = std::format("`{}` calls itself, so write its return type after `->`", name);
            if (callee != current) {
                const auto at = std::ranges::find_if(stack, [&](const auto& open) { return open.first == callee; });
                message = std::format("`{}` calls itself through `{}`, so write its return type after `->`", name,
                                      context.names.text(context.functions[(at + 1)->first].name));
            }
            context.report(diagnostics::Kind::recursionNeedsReturnType, looped.nameSpan, std::move(message));
        }
    }
    for (std::uint32_t id = 0; id < count; ++id) {
        if (context.functions[id].returnWritten) {
            order.push_back(id);
        }
    }
    return order;
}

} // namespace

program::Program checkFile(const parse::Tree& tree, const lex::TokenizedFile& tokens, const base::Interner& names,
                           const source::SourceFiles& files, diagnostics::Collector& collector) {
    Context context = {.tree = tree,
                       .tokens = tokens,
                       .names = names,
                       .files = files,
                       .collector = collector,
                       .program = {},
                       .scopes = Scopes(names.size()),
                       .functions = {},
                       .scriptVariables = std::vector<std::optional<base::Position>>(names.size())};
    defineBuiltIns(context);
    const std::vector<parse::NodeRange> scriptStatements = collectFunctions(context);
    for (FunctionInfo& info : context.functions) {
        readSignature(context, info);
    }
    for (const std::uint32_t id : checkingOrder(context)) {
        BodyChecker body(context, program::FunctionId{.value = id}, &context.functions[id]);
        body.checkNodes({.begin = context.functions[id].bodyBegin, .end = context.functions[id].nodes.end - 1});
        body.finish();
    }
    context.program.script = context.program.functions.push({.name = {}, .at = files.position(tokens.file, 0)});
    BodyChecker script(context, context.program.script, nullptr);
    for (const parse::NodeRange& statement : scriptStatements) {
        script.checkNodes(statement);
    }
    script.finish();
    return std::move(context.program);
}

} // namespace check
