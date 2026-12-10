#include "check/checker.h"

#include <algorithm>
#include <format>

// Help for a name that exists, but not here: a script's variable inside a function, a tuple's part without its tuple.

namespace check {

namespace {

// Whether a const's formula may hold this node (docs/design/syntax.md): numbers, true or false, operators, brackets,
// the built-in maths functions, and the names of consts and types.
bool fitsAConst(const Context& context, std::uint32_t node) {
    switch (context.node(node).kind) {
    case parse::NodeKind::bindingName:
    case parse::NodeKind::typeAnnotation:
    case parse::NodeKind::integer:
    case parse::NodeKind::decimal:
    case parse::NodeKind::boolean:
    case parse::NodeKind::parenStart:
    case parse::NodeKind::paren:
    case parse::NodeKind::callStart:
    case parse::NodeKind::call:
    case parse::NodeKind::prefixOperator:
    case parse::NodeKind::infixOperator:
        return true;
    case parse::NodeKind::name:
        switch (context.scopes.find(context.nameAt(node)).kind) {
        case BindingKind::type:
            // A struct's value is no const's yet.
            return context.scopes.find(context.nameAt(node)).builtIn;
        case BindingKind::constant:
        case BindingKind::maths:
        case BindingKind::pi:
        case BindingKind::infinity:
        case BindingKind::notANumber:
            return true;
        default:
            return false;
        }
    default:
        return false;
    }
}

// `const g := 9.81` for the script's `g := 9.81`, if `g` never changes and its formula may be a const's.
std::optional<diagnostics::Help> constInstead(const Context& context, const ScriptVariable& variable) {
    if (variable.changes || !variable.definition) {
        return std::nullopt;
    }
    std::uint32_t end = variable.definedAt.value;
    // The last node is the definition itself.
    for (auto node = static_cast<std::uint32_t>(variable.definition->begin); node + 1 < variable.definition->end;
         ++node) {
        if (!fitsAConst(context, node)) {
            return std::nullopt;
        }
        const base::Span span = context.nodeSpan(node);
        end = std::max(end, span.start.value + span.length);
    }
    const std::string_view line =
        context.textOf({.start = variable.definedAt, .length = end - variable.definedAt.value});
    if (line.contains('\n')) {
        return std::nullopt;
    }
    return diagnostics::Help{
        .text = std::format("it never changes, so it can be a const: `const {}`", line),
        .fix = diagnostics::Fix{.edits = {{.span = {.start = variable.definedAt, .length = 0}, .text = "const "}}}};
}

} // namespace

diagnostics::Reported BodyChecker::reportScriptVariable(base::NameId name, base::Span span,
                                                        const ScriptVariable& variable) {
    std::vector<diagnostics::Help> help;
    if (std::optional<diagnostics::Help> asConst = constInstead(context, variable)) {
        help.push_back(std::move(*asConst));
    }
    help.push_back({.text = help.empty() ? "pass it in as a parameter" : "or pass it in as a parameter"});
    return context.reportError(diagnostics::Kind::scriptVariableInFunction, span,
                               std::format("`{}` can't see the script's variable `{}`, defined on line {}",
                                           context.nameOf(*info), context.names.text(name),
                                           context.lineOf(variable.definedAt)),
                               std::move(help));
}

// `low` alone, when a tuple or struct in reach has a part of that name: the first one defined. Whether it was reported.
std::optional<diagnostics::Reported> BodyChecker::reportedLonePart(base::NameId name, base::Span span) {
    for (const base::NameId inReach : context.scopes.namesInReach()) {
        const Binding& binding = context.scopes.find(inReach);
        if (binding.kind != BindingKind::local || brokenLocals.contains(binding.id)) {
            continue;
        }
        const program::Type type = body().locals[program::LocalId{.value = binding.id}].type;
        const bool isMethod = context.program.types.isStruct(type) && methodNamed(type, name);
        if (!context.program.types.hasParts(type) ||
            (!isMethod && !std::ranges::contains(context.program.types.shape(type).names, name))) {
            continue;
        }
        const std::string_view tuple = context.names.text(inReach);
        const std::string part = std::format("{}.{}", tuple, context.names.text(name));
        return context.reportError(diagnostics::Kind::unknownName, span,
                                   std::format("`{}` isn't defined", context.names.text(name)),
                                   {{.text = std::format("it's a {} of `{}`: write `{}`",
                                                         isMethod                              ? "method"
                                                         : context.program.types.isTuple(type) ? "part"
                                                                                               : "field",
                                                         tuple, part),
                                     .fix = diagnostics::Fix{.edits = {{.span = span, .text = part}}}}});
    }
    return std::nullopt;
}

} // namespace check
