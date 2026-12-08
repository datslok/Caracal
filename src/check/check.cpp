#include "check/check.h"

#include "check/checker.h"
#include "parse/precedence.h"

#include <algorithm>
#include <format>
#include <memory>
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

bool isPlainDefinition(const Context& context, std::uint32_t node) {
    const parse::NodeKind kind = context.node(node).kind;
    return kind == parse::NodeKind::definition || kind == parse::NodeKind::typedDefinition;
}

// Whether the node is a name its line changes: before `=`, `+=` and the like, or one of several.
bool changesName(const Context& context, std::uint32_t node) {
    const parse::NodeKind kind = context.node(node).kind;
    const lex::TokenIndex next{.value = context.node(node).token.value + 1};
    return kind == parse::NodeKind::targetName ||
           (kind == parse::NodeKind::name && parse::isAssignment(context.tokens.tokens[next].kind()));
}

// Every function, struct and const of the script gets its name before any body is read, so they may be used above where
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
        if (context.node(last).kind == parse::NodeKind::structure) {
            const auto id = static_cast<std::uint32_t>(context.functions.size());
            const base::NameId name = context.nameAt(first);
            const Type type = context.program.types.intern(
                {.kind = program::BuiltKind::structure, .structName = name, .definition = id});
            FunctionInfo info = {.builds = type,
                                 .nodes = statement,
                                 .name = name,
                                 .nameSpan = context.nodeSpan(first),
                                 .returnWritten = true,
                                 .writtenReturnType = type};
            info.bound = bindGlobal(context, name, info.nameSpan, BindingKind::type, static_cast<std::uint32_t>(type));
            context.functions.push_back(std::move(info));
            continue;
        }
        if (context.node(last).kind != parse::NodeKind::function) {
            scriptStatements.push_back(statement);
            for (auto node = static_cast<std::uint32_t>(statement.begin); node < statement.end; ++node) {
                const parse::NodeKind kind = context.node(node).kind;
                const base::NameId name = context.nameAt(node);
                if (kind == parse::NodeKind::bindingName && !context.scriptVariables[name.value]) {
                    context.scriptVariables[name.value] = {
                        .definedAt = context.nodeSpan(node).start,
                        .definition = node == first && isPlainDefinition(context, last) ? std::optional(statement)
                                                                                        : std::nullopt};
                }
                if (changesName(context, node) && context.scriptVariables[name.value]) {
                    context.scriptVariables[name.value]->changes = true;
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

std::optional<Type> typeAt(Context& context, const TreeShape& shape, std::uint32_t typeRoot);

// `(low: f64, high: f64)` in a function's first line: each part's name if given, then its type.
std::optional<Type> tupleTypeAt(Context& context, const TreeShape& shape, std::uint32_t tupleRoot) {
    const std::uint32_t begin = shape.subtreeBegin(tupleRoot);
    std::vector<std::uint32_t> roots;
    // The parts' roots, last first: each subtree ends just before the next.
    for (std::uint32_t node = tupleRoot - 1; node > begin; node = shape.subtreeBegin(node) - 1) {
        roots.insert(roots.begin(), node);
    }
    program::BuiltType built = {.kind = program::BuiltKind::tuple};
    std::vector<PartName> names;
    bool fine = true;
    for (const std::uint32_t root : roots) {
        const parse::NodeKind kind = context.node(root).kind;
        const bool named = kind == parse::NodeKind::typedPart || kind == parse::NodeKind::namedPart;
        const std::uint32_t partBegin = shape.subtreeBegin(root);
        PartName name = {.span = joined(context.nodeSpan(partBegin), context.nodeSpan(root))};
        if (named) {
            name.name = context.nameAt(partBegin);
            name.nameSpan = context.nodeSpan(partBegin);
            name.typed = kind == parse::NodeKind::typedPart;
        }
        const std::optional<Type> type = typeAt(context, shape, named ? root - 1 : root);
        fine = type.has_value() && fine;
        built.parts.push_back(type.value_or(Type::nothing));
        names.push_back(name);
    }
    if (!fine || !context.partNamesFine(names, true, built.names)) {
        return std::nullopt;
    }
    return context.program.types.intern(std::move(built));
}

// A type written in a function's first line: a name, i64 or f64, a box's label, `Interval[f64]`, or a tuple's type.
std::optional<Type> typeAt(Context& context, const TreeShape& shape, std::uint32_t typeRoot) {
    if (context.node(typeRoot).kind == parse::NodeKind::index) {
        return boxTypeAt(context, shape, typeRoot);
    }
    if (context.node(typeRoot).kind == parse::NodeKind::tuple) {
        return tupleTypeAt(context, shape, typeRoot);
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

// The parameters, or a struct's fields, from the definition's first node to `end`.
void readParameters(Context& context, const TreeShape& shape, FunctionInfo& info, std::uint32_t end) {
    for (auto node = static_cast<std::uint32_t>(info.nodes.begin); node < end; ++node) {
        const parse::NodeKind kind = context.node(node).kind;
        const bool defaulted =
            kind == parse::NodeKind::defaultedParameter || kind == parse::NodeKind::typedDefaultedParameter;
        const bool typed = kind == parse::NodeKind::typedParameter || kind == parse::NodeKind::typedDefaultedParameter;
        if (kind != parse::NodeKind::parameter && !typed && !defaulted) {
            continue;
        }
        const std::uint32_t nameNode = shape.subtreeBegin(node);
        const base::Span span = context.nodeSpan(nameNode);
        // The type annotation's node comes just before the default's subtree, if there is one.
        const std::uint32_t annotation = defaulted ? shape.subtreeBegin(node - 1) - 1 : node - 1;
        std::optional<Type> type;
        if (typed) {
            type = typeAt(context, shape, annotation - 1);
            info.signatureBroken = info.signatureBroken || !type;
            type = type.value_or(Type::nothing);
        }
        std::optional<parse::NodeRange> defaultNodes;
        if (defaulted) {
            defaultNodes = parse::NodeRange{.begin = shape.subtreeBegin(node - 1), .end = node};
        }
        info.parameterNames.push_back(context.nameAt(nameNode));
        info.parameterSpans.push_back(span);
        info.parameterTypes.push_back(type);
        info.defaults.push_back(defaultNodes);
        info.brokenDefaults.push_back(false);
    }
}

void readSignature(Context& context, FunctionInfo& info) {
    const TreeShape shape(context.tree, info.nodes);
    const auto functionNode = static_cast<std::uint32_t>(info.nodes.end - 1);
    info.bodyBegin = shape.subtreeBegin(functionNode - 1);
    if (context.node(info.bodyBegin - 1).kind == parse::NodeKind::returnType) {
        info.returnWritten = true;
        info.writtenReturnType = typeAt(context, shape, info.bodyBegin - 2);
    }
    readParameters(context, shape, info, info.bodyBegin);
}

// A struct's fields, which also become its type's; a line that couldn't be read may be a field, so its struct's
// mistakes stay silent.
void readFields(Context& context, FunctionInfo& info) {
    const TreeShape shape(context.tree, info.nodes);
    readParameters(context, shape, info, static_cast<std::uint32_t>(info.nodes.end));
    for (auto node = static_cast<std::uint32_t>(info.nodes.begin); node < info.nodes.end; ++node) {
        info.signatureBroken = info.signatureBroken || context.node(node).hasError;
    }
    std::vector<Type> fields;
    for (std::size_t field = 0; field < info.parameterNames.size(); ++field) {
        const auto earlier = info.parameterNames.begin() + static_cast<std::ptrdiff_t>(field);
        if (std::find(info.parameterNames.begin(), earlier, *earlier) != earlier) {
            context.report(diagnostics::Kind::alreadyDefined, info.parameterSpans[field],
                           std::format("`{}` already has a field `{}`", context.names.text(info.name),
                                       context.names.text(*earlier)));
            info.signatureBroken = true;
        }
        fields.push_back(info.parameterTypes[field].value_or(Type::nothing));
    }
    context.program.types.setFields(*info.builds, std::move(fields), info.parameterNames);
}

// The definitions of the structs a value of this type holds side by side: a struct's own, or those in a tuple's parts.
void addStructsHeld(const Context& context, Type type, std::vector<std::uint32_t>& held) {
    if (context.program.types.isStruct(type)) {
        held.push_back(context.program.types.shape(type).definition);
    } else if (context.program.types.isTuple(type)) {
        for (const Type part : context.program.types.shape(type).parts) {
            addStructsHeld(context, part, held);
        }
    }
}

// A function with every type written has its one copy, made now in file order and checked whether called or not.
void makeWrittenCopy(Context& context, std::uint32_t definition) {
    std::vector<Type> types;
    for (const std::optional<Type>& type : context.functions[definition].parameterTypes) {
        if (!type) {
            return;
        }
        types.push_back(*type);
    }
    context.copyFor(definition, types);
}

/*
 * Each item marked in `walked` after every item it needs, found by a depth-first walk with its own stack, so a long
 * chain can't overflow the compiler's. A walk that comes back to an item still open has found a loop: `onLoop` hears
 * that item, the next one on the way round, which is the item itself when it needs itself, and the last, whose need
 * closes the loop. Items in a loop still come in the order, so each is checked once.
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
            onLoop(needed, needed == current ? needed : (at + 1)->first, current);
        }
    }
    return order;
}

/*
 * A struct holding itself, straight or through others, would have no end: each loop is reported once, at the field
 * that closes it, and that field's type taken as a mistake, so no walk over a struct's fields goes round.
 */
void reportStructsHoldingThemselves(Context& context) {
    std::vector<std::vector<std::uint32_t>> held(context.functions.size());
    std::vector<bool> walked(context.functions.size(), false);
    for (std::uint32_t id = 0; id < context.functions.size(); ++id) {
        if (!context.functions[id].builds) {
            continue;
        }
        walked[id] = true;
        for (const std::optional<Type>& field : context.functions[id].parameterTypes) {
            addStructsHeld(context, field.value_or(Type::nothing), held[id]);
        }
    }
    orderByNeeds(held, walked, [&](std::uint32_t looped, std::uint32_t, std::uint32_t last) {
        FunctionInfo& info = context.functions[last];
        bool told = false;
        std::vector<Type> fields;
        for (std::size_t field = 0; field < info.parameterTypes.size(); ++field) {
            std::vector<std::uint32_t> inField;
            addStructsHeld(context, info.parameterTypes[field].value_or(Type::nothing), inField);
            if (std::ranges::find(inField, looped) != inField.end()) {
                info.parameterTypes[field] = Type::nothing;
                if (!told) {
                    const std::string_view name = context.names.text(context.functions[looped].name);
                    const std::string through =
                        looped == last ? "" : std::format(", through `{}`", context.names.text(info.name));
                    context.report(diagnostics::Kind::structHoldsItself, info.parameterSpans[field],
                                   std::format("`{}` would hold itself{}, without end", name, through));
                    told = true;
                }
            }
            fields.push_back(info.parameterTypes[field].value_or(Type::nothing));
        }
        info.signatureBroken = true;
        context.program.types.setFields(*info.builds, std::move(fields), info.parameterNames);
    });
}

// A copy's body, opened to be checked.
std::unique_ptr<BodyChecker> startBody(Context& context, std::uint32_t copy) {
    context.copies[copy].state = BodyState::open;
    context.openBodies.push_back(copy);
    auto checker = std::make_unique<BodyChecker>(context, context.copies[copy].function, copy);
    // A filler queued its defaults itself.
    if (context.copies[copy].given.empty()) {
        const FunctionInfo& info = context.functions[context.copies[copy].definition];
        checker->queue({.begin = info.bodyBegin, .end = info.nodes.end - 1});
    }
    return checker;
}

/*
 * Checks a body and every body it needs first: a call of a function whose return type is left out pauses the caller,
 * its names hidden, until that function is checked. The paused bodies wait on a stack of the checker's own, so a long
 * chain of calls can't overflow the compiler's (docs/architecture/calls.md).
 */
void checkFrom(Context& context, std::unique_ptr<BodyChecker> first, std::optional<std::uint32_t> firstCopy) {
    std::vector<std::pair<std::unique_ptr<BodyChecker>, std::optional<std::uint32_t>>> stack;
    stack.emplace_back(std::move(first), firstCopy);
    while (!stack.empty()) {
        auto& [checker, copy] = stack.back();
        if (const std::optional<std::uint32_t> needed = checker->run()) {
            checker->hideNames();
            stack.emplace_back(startBody(context, *needed), *needed);
            continue;
        }
        checker->finish();
        if (copy) {
            context.reportRecursion(*copy);
            context.copies[*copy].state = BodyState::done;
            context.openBodies.pop_back();
        }
        stack.pop_back();
        if (!stack.empty()) {
            stack.back().first->showNames();
        }
    }
}

// Every copy not checked yet, in the order made: those no call needed checked first, as their return type is
// written; the copies they make join the end of the list.
void checkWaitingCopies(Context& context) {
    for (std::uint32_t copy = 0; copy < context.copies.size(); ++copy) {
        if (context.copies[copy].state == BodyState::unchecked) {
            checkFrom(context, startBody(context, copy), copy);
        }
    }
}

// Each definition no call made a copy of, in file order: its body checked once for what doesn't wait for a call. It
// never pauses, as its calls make no copies.
void checkUncalledDefinitions(Context& context) {
    for (std::uint32_t definition = 0; definition < context.functions.size(); ++definition) {
        const FunctionInfo& info = context.functions[definition];
        if (info.builds || !info.copies.empty()) {
            continue;
        }
        BodyChecker body(context, BodyChecker::UncalledDefinition{.definition = definition});
        body.checkNodes({.begin = info.bodyBegin, .end = info.nodes.end - 1});
        body.finish();
    }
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
    const std::vector<std::uint32_t> order = orderByNeeds(
        used, std::vector<bool>(count, true), [&](std::uint32_t looped, std::uint32_t through, std::uint32_t) {
            const ConstInfo& info = context.constants[looped];
            const std::string_view name = context.names.text(info.name);
            const std::string message = looped == through
                                            ? std::format("`{}` is worked out from itself", name)
                                            : std::format("`{}` is worked out from itself, through `{}`", name,
                                                          context.names.text(context.constants[through].name));
            context.report(diagnostics::Kind::constLoop, info.nameSpan, message);
        });
    BodyChecker consts(context, std::nullopt, std::nullopt);
    for (const std::uint32_t id : order) {
        consts.workOutScriptConst(id);
    }
    consts.finishConsts();
}

} // namespace

program::Program checkFile(const parse::Tree& tree, const lex::TokenizedFile& tokens, const base::Interner& names,
                           const lex::Options& options, const Options& checkOptions, const source::SourceFiles& files,
                           diagnostics::Collector& collector) {
    Context context = {.tree = tree,
                       .tokens = tokens,
                       .names = names,
                       .options = options,
                       .checkOptions = checkOptions,
                       .files = files,
                       .collector = collector,
                       .program = {},
                       .scopes = Scopes(names.size()),
                       .functions = {},
                       .copies = {},
                       .openBodies = {},
                       .reportedRecursion = {},
                       .pendingRecursion = {},
                       .constants = {},
                       .scriptVariables = std::vector<std::optional<ScriptVariable>>(names.size())};
    defineBuiltIns(context);
    const std::vector<parse::NodeRange> scriptStatements = collectDefinitions(context);
    for (FunctionInfo& info : context.functions) {
        if (info.builds) {
            readFields(context, info);
        }
    }
    reportStructsHoldingThemselves(context);
    for (std::uint32_t id = 0; id < context.functions.size(); ++id) {
        if (!context.functions[id].builds) {
            readSignature(context, context.functions[id]);
            makeWrittenCopy(context, id);
        }
    }
    workOutScriptConsts(context);
    // After the consts, which a default may use; before any call, which may leave one out.
    for (std::uint32_t id = 0; id < context.functions.size(); ++id) {
        BodyChecker(context, BodyChecker::DefinitionDefaults{.definition = id}).checkDefaults();
    }
    // The script's function follows the functions with every type written, so each of theirs is its place in the
    // file; copies made for calls come after.
    context.program.script = context.program.functions.push({.name = {}, .at = files.position(tokens.file, 0)});
    checkWaitingCopies(context);
    auto script = std::make_unique<BodyChecker>(context, context.program.script, std::nullopt);
    for (const parse::NodeRange& statement : scriptStatements) {
        script->queue(statement);
    }
    checkFrom(context, std::move(script), std::nullopt);
    checkWaitingCopies(context);
    checkUncalledDefinitions(context);
    context.reportCopyMessages();
    return std::move(context.program);
}

} // namespace check
