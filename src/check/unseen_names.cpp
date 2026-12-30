#include "check/checker.h"

#include <algorithm>
#include <format>

// Help for a name that exists, but not here: a script's variable inside a function, a tuple's part without its tuple.

namespace check {

namespace {

bool fitsAConst(const Context& context, std::uint32_t node, std::vector<const FunctionInfo*>& met);

// Whether every default the struct may leave out is a formula a const's may be; its own fields are names too. `met`
// holds the structs looked at, each once.
bool defaultsFitAConst(const Context& context, const FunctionInfo& built, std::vector<const FunctionInfo*>& met) {
    if (std::ranges::contains(met, &built)) {
        return true;
    }
    met.push_back(&built);
    for (const std::optional<parse::NodeRange>& value : built.defaults) {
        for (std::size_t node = value ? value->begin : 0; value && node < value->end; ++node) {
            const auto at = static_cast<std::uint32_t>(node);
            const bool isField = context.node(at).kind == parse::NodeKind::name &&
                                 std::ranges::contains(built.parameterNames, context.nameAt(at));
            if (!isField && !fitsAConst(context, at, met)) {
                return false;
            }
        }
    }
    return true;
}

// Whether a const's formula may hold this node (docs/design/consts.md): numbers, true or false, operators, brackets,
// tuples, structs, the built-in maths functions, and the names of consts and types.
bool fitsAConst(const Context& context, std::uint32_t node, std::vector<const FunctionInfo*>& met) {
    switch (context.node(node).kind) {
    case parse::NodeKind::bindingName:
    case parse::NodeKind::typeAnnotation:
    case parse::NodeKind::integer:
    case parse::NodeKind::decimal:
    case parse::NodeKind::boolean:
    case parse::NodeKind::parenStart:
    case parse::NodeKind::paren:
    case parse::NodeKind::tuple:
    case parse::NodeKind::partName:
    case parse::NodeKind::namedPart:
    case parse::NodeKind::argumentName:
    case parse::NodeKind::namedArgument:
    case parse::NodeKind::callStart:
    case parse::NodeKind::call:
    case parse::NodeKind::prefixOperator:
    case parse::NodeKind::infixOperator:
        return true;
    case parse::NodeKind::name:
        switch (context.scopes.find(context.nameAt(node)).kind) {
        case BindingKind::type: {
            const Binding& binding = context.scopes.find(context.nameAt(node));
            return binding.builtIn ||
                   defaultsFitAConst(
                       context, context.functions[context.structDefinition(static_cast<program::Type>(binding.id))],
                       met);
        }
        case BindingKind::structWithBlanks:
            return defaultsFitAConst(context, context.functions[context.scopes.find(context.nameAt(node)).id], met);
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
    const auto begin = static_cast<std::uint32_t>(variable.definition->begin);
    // The last node is the definition itself.
    const auto end = static_cast<std::uint32_t>(variable.definition->end) - 1;
    std::vector<const FunctionInfo*> met;
    for (std::uint32_t node = begin; node < end; ++node) {
        if (!fitsAConst(context, node, met)) {
            return std::nullopt;
        }
    }
    const std::string_view line = context.textOf(context.spanUpTo(variable.definedAt, begin, end));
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

std::optional<diagnostics::Help> Context::lengthWithADot(base::Span span) const {
    const auto isBefore = [](const lex::Token& token, std::uint32_t offset) { return token.offset() < offset; };
    const auto end = tokens.tokens.end();
    const auto open = std::lower_bound(tokens.tokens.begin(), end, span.start.value, isBefore) + 1;
    if (open == end || open->kind() != lex::TokenKind::leftParen) {
        return std::nullopt;
    }
    diagnostics::Help help = {.text = "a list has its length with a dot, `xs.len()`"};
    bool needsBrackets = false;
    int depth = 1;
    auto close = open + 1;
    for (; close != end; ++close) {
        const lex::TokenKind kind = close->kind();
        if (kind == lex::TokenKind::rightParen || kind == lex::TokenKind::rightSquare) {
            if (--depth == 0) {
                break;
            }
        } else if (kind == lex::TokenKind::leftParen || kind == lex::TokenKind::leftSquare) {
            ++depth;
        } else if (depth == 1 && (kind == lex::TokenKind::comma || kind == lex::TokenKind::equal)) {
            return help;
        } else if (depth == 1 && (lex::isBinaryOperator(kind) || kind == lex::TokenKind::ifKeyword)) {
            needsBrackets = true;
        }
    }
    if (close == end || close == open + 1) {
        return help;
    }
    // `len(` goes and `)` becomes `.len()`; or the brackets stay, `(if c then xs else ys).len()`.
    const std::uint32_t kept = needsBrackets ? open->offset() : open->offset() + 1;
    const base::Span ending = {.start = {.value = close->offset() + (needsBrackets ? 1 : 0)},
                               .length = needsBrackets ? 0U : 1U};
    help.fix =
        diagnostics::Fix{.edits = {{.span = {.start = span.start, .length = kept - span.start.value}, .text = ""},
                                   {.span = ending, .text = ".len()"}}};
    return help;
}

// `low` alone, when a tuple or struct in reach has a part of that name: the first one defined, written out.
std::optional<diagnostics::Help> BodyChecker::lonePart(base::NameId name, base::Span span) {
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
        return diagnostics::Help{.text = std::format("it's a {} of `{}`: write `{}`",
                                                     isMethod                              ? "method"
                                                     : context.program.types.isTuple(type) ? "part"
                                                                                           : "field",
                                                     tuple, part),
                                 .fix = diagnostics::Fix{.edits = {{.span = span, .text = part}}}};
    }
    return std::nullopt;
}

// What a name defined nowhere in reach most likely is; none when nothing in reach is like it.
std::optional<diagnostics::Help> BodyChecker::meantInstead(base::NameId name, base::Span span) {
    const std::optional<diagnostics::Help> part = lonePart(name, span);
    return part ? part : context.closeName(name, span);
}

} // namespace check
