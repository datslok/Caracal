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
            context.scopes.defineGlobal(*name,
                                        {.kind = builtIn.kind, .id = builtIn.id, .builtIn = true, .definedAt = {}});
        }
    }
}

// Gives a script's function or const its name for the whole file, or reports the name taken; whether it got it.
bool bindGlobal(Context& context, base::NameId name, base::Span span, BindingKind kind, std::uint32_t id) {
    const Binding& existing = context.scopes.find(name);
    const std::string_view text = context.names.text(name);
    if (existing.kind == BindingKind::none) {
        context.scopes.defineGlobal(name, {.kind = kind, .id = id, .definedAt = span.start});
        return true;
    }
    if (existing.builtIn) {
        context.report(diagnostics::Kind::alreadyDefined, span, std::format("`{}` is built in", text),
                       {{.text = "pick another name"}});
        return false;
    }
    context.report(diagnostics::Kind::alreadyDefined, span,
                   std::format("`{}` is already defined on line {}", text, context.lineOf(existing.definedAt)));
    return false;
}

bool isConstStatement(const Context& context, const parse::NodeRange& statement) {
    const parse::NodeKind last = context.node(static_cast<std::uint32_t>(statement.end - 1)).kind;
    return last == parse::NodeKind::constDefinition || last == parse::NodeKind::typedConstDefinition;
}

// Every function and const of the script gets its name before any body is read, so they may be used above where
// they are defined.
std::vector<parse::NodeRange> collectDefinitions(Context& context) {
    std::vector<parse::NodeRange> scriptStatements;
    std::vector<std::uint32_t> brokenDefinitions;
    for (const parse::NodeRange& statement : parse::topLevelStatements(context.tree)) {
        const auto first = static_cast<std::uint32_t>(statement.begin);
        const auto last = static_cast<std::uint32_t>(statement.end - 1);
        if (isConstStatement(context, statement)) {
            const auto id = static_cast<std::uint32_t>(context.constants.size());
            context.constants.push_back(
                {.nodes = statement, .name = context.nameAt(first), .nameSpan = context.nodeSpan(first)});
            bindGlobal(context, context.nameAt(first), context.nodeSpan(first), BindingKind::constant, id);
            continue;
        }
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
        FunctionInfo info = {.nodes = statement, .name = context.nameAt(first), .nameSpan = context.nodeSpan(first)};
        const auto id = static_cast<std::uint32_t>(context.functions.size());
        info.bound = bindGlobal(context, info.name, info.nameSpan, BindingKind::function, id);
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

// A part inside a box's `[ ]` in a function's first line: a type's name, or anything else, which names no type here.
LabelPart labelPartAt(Context& context, const TreeShape& shape, std::uint32_t partRoot) {
    const std::uint32_t begin = shape.subtreeBegin(partRoot);
    const base::Span span = joined(context.nodeSpan(begin), context.nodeSpan(partRoot));
    if (begin != partRoot || context.node(partRoot).kind != parse::NodeKind::name) {
        return {.span = span};
    }
    const Binding& binding = context.scopes.find(context.nameAt(partRoot));
    switch (binding.kind) {
    case BindingKind::type:
        return {.type = static_cast<Type>(binding.id), .span = span};
    case BindingKind::none:
        context.reportUnknown(context.nameAt(partRoot), span);
        return {.span = span, .broken = true};
    case BindingKind::broken:
        return {.span = span, .broken = true};
    default:
        return {.span = span};
    }
}

// `Interval[f64]` in a function's first line: the label's name, `[`, the parts, `]`.
std::optional<Type> boxTypeAt(Context& context, const TreeShape& shape, std::uint32_t indexRoot) {
    const std::uint32_t begin = shape.subtreeBegin(indexRoot);
    const base::Span labelSpan = context.nodeSpan(begin);
    const Binding& label =
        context.node(begin).kind == parse::NodeKind::name ? context.scopes.find(context.nameAt(begin)) : Binding{};
    if (label.kind != BindingKind::box) {
        context.report(diagnostics::Kind::notAType, labelSpan, "expected a type, such as i64 or f64");
        return std::nullopt;
    }
    std::vector<LabelPart> parts;
    // The parts' roots, last first: each subtree ends just before the next.
    for (std::uint32_t node = indexRoot - 1; node > begin + 1; node = shape.subtreeBegin(node) - 1) {
        parts.insert(parts.begin(), labelPartAt(context, shape, node));
    }
    return context.boxType(static_cast<program::BuiltKind>(label.id), labelSpan, parts);
}

// A type written in a function's first line: a name, i64 or f64, or a box's label, `Interval[f64]`.
std::optional<Type> typeAt(Context& context, const TreeShape& shape, std::uint32_t typeRoot) {
    if (context.node(typeRoot).kind == parse::NodeKind::index) {
        return boxTypeAt(context, shape, typeRoot);
    }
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
    case BindingKind::box:
        context.reportBareBox(static_cast<program::BuiltKind>(binding.id), span);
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
 * Each item marked in `walked` after every item it needs, found by a depth-first walk with its own stack, so a long
 * chain can't overflow the compiler's. A walk that comes back to an item still open has found a loop: `onLoop` hears
 * that item and the next one on the way round, which is the item itself when it needs itself. Items in a loop still
 * come in the order, so each is checked once.
 */
template <typename OnLoop>
std::vector<std::uint32_t> orderByNeeds(const std::vector<std::vector<std::uint32_t>>& needs,
                                        const std::vector<bool>& walked, OnLoop onLoop) {
    enum class State : std::uint8_t { unseen, open, done };
    std::vector<State> states(needs.size(), State::unseen);
    std::vector<std::uint32_t> order;
    for (std::uint32_t root = 0; root < needs.size(); ++root) {
        if (!walked[root] || states[root] != State::unseen) {
            continue;
        }
        // Each open item and how many of its needs have been followed.
        std::vector<std::pair<std::uint32_t, std::size_t>> stack = {{root, 0}};
        states[root] = State::open;
        while (!stack.empty()) {
            auto& [current, next] = stack.back();
            if (next == needs[current].size()) {
                states[current] = State::done;
                order.push_back(current);
                stack.pop_back();
                continue;
            }
            const std::uint32_t needed = needs[current][next++];
            if (states[needed] == State::unseen) {
                states[needed] = State::open;
                stack.emplace_back(needed, 0);
                continue;
            }
            if (states[needed] != State::open) {
                continue;
            }
            const auto at = std::ranges::find_if(stack, [&](const auto& open) { return open.first == needed; });
            onLoop(needed, needed == current ? needed : (at + 1)->first);
        }
    }
    return order;
}

/*
 * The order to check bodies in: a function whose return type is left out after every such function it calls. A
 * function that calls itself, directly or through others, must write its return type (docs/design/functions.md).
 */
std::vector<std::uint32_t> checkingOrder(Context& context) {
    const std::size_t count = context.functions.size();
    std::vector<std::vector<std::uint32_t>> calls(count);
    std::vector<bool> walked(count);
    for (std::uint32_t id = 0; id < count; ++id) {
        walked[id] = !context.functions[id].returnWritten;
        if (walked[id]) {
            calls[id] = callsToWorkOut(context, context.functions[id]);
        }
    }
    std::vector<std::uint32_t> order = orderByNeeds(calls, walked, [&](std::uint32_t looped, std::uint32_t through) {
        const FunctionInfo& info = context.functions[looped];
        const std::string_view name = context.names.text(info.name);
        const std::string message =
            looped == through ? std::format("`{}` calls itself, so write its return type after `->`", name)
                              : std::format("`{}` calls itself through `{}`, so write its return type after `->`", name,
                                            context.names.text(context.functions[through].name));
        context.report(diagnostics::Kind::recursionNeedsReturnType, info.nameSpan, message);
    });
    for (std::uint32_t id = 0; id < count; ++id) {
        if (context.functions[id].returnWritten) {
            order.push_back(id);
        }
    }
    return order;
}

// The script's consts a script's const is worked out from.
std::vector<std::uint32_t> constsUsed(const Context& context, const ConstInfo& info) {
    std::vector<std::uint32_t> used;
    for (auto node = static_cast<std::uint32_t>(info.nodes.begin); node < info.nodes.end; ++node) {
        if (context.node(node).kind != parse::NodeKind::name) {
            continue;
        }
        const Binding& binding = context.scopes.find(context.nameAt(node));
        if (binding.kind == BindingKind::constant && std::ranges::find(used, binding.id) == used.end()) {
            used.push_back(binding.id);
        }
    }
    return used;
}

/*
 * The script's consts, worked out before any body, each after the consts it is worked out from (Zig's order-free
 * top level, docs/design/syntax.md); a loop of them is reported once and its consts stay silent where used.
 */
void workOutScriptConsts(Context& context) {
    const std::size_t count = context.constants.size();
    std::vector<std::vector<std::uint32_t>> used(count);
    for (std::uint32_t id = 0; id < count; ++id) {
        used[id] = constsUsed(context, context.constants[id]);
    }
    const std::vector<std::uint32_t> order =
        orderByNeeds(used, std::vector<bool>(count, true), [&](std::uint32_t looped, std::uint32_t through) {
            const ConstInfo& info = context.constants[looped];
            const std::string_view name = context.names.text(info.name);
            const std::string message = looped == through
                                            ? std::format("`{}` is worked out from itself", name)
                                            : std::format("`{}` is worked out from itself, through `{}`", name,
                                                          context.names.text(context.constants[through].name));
            context.report(diagnostics::Kind::constLoop, info.nameSpan, message);
        });
    BodyChecker consts(context, program::FunctionId{}, nullptr);
    for (const std::uint32_t id : order) {
        consts.workOutScriptConst(id);
    }
    consts.finishConsts();
}

} // namespace

program::Program checkFile(const parse::Tree& tree, const lex::TokenizedFile& tokens, const base::Interner& names,
                           const lex::Options& options, const source::SourceFiles& files,
                           diagnostics::Collector& collector) {
    Context context = {.tree = tree,
                       .tokens = tokens,
                       .names = names,
                       .options = options,
                       .files = files,
                       .collector = collector,
                       .program = {},
                       .scopes = Scopes(names.size()),
                       .functions = {},
                       .constants = {},
                       .scriptVariables = std::vector<std::optional<base::Position>>(names.size())};
    defineBuiltIns(context);
    const std::vector<parse::NodeRange> scriptStatements = collectDefinitions(context);
    for (FunctionInfo& info : context.functions) {
        readSignature(context, info);
    }
    workOutScriptConsts(context);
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
