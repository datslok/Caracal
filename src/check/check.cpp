#include "check/check.h"

#include "check/checker.h"
#include "parse/parse.h"
#include "parse/precedence.h"
#include "program/joined_files.h"
#include "program/window_functions.h"

#include <algorithm>
#include <format>
#include <memory>
#include <set>
#include <utility>

namespace check {

namespace {

using program::Type;

void defineBuiltIns(Context& context) {
    for (const BuiltIn& builtIn : builtIns()) {
        if (const std::optional<base::NameId> name = context.names.find(builtIn.text)) {
            const std::uint32_t id = builtIn.kind == BindingKind::interface ? context.addOrdered(*name) : builtIn.id;
            context.scopes.defineEverywhere(*name, {.kind = builtIn.kind, .id = id, .builtIn = true, .definedAt = {}});
        }
    }
    // Not among builtIns, so no message suggests one.
    for (std::uint32_t id = 0; id < program::windowFunctions.size(); ++id) {
        if (const std::optional<base::NameId> name = context.names.find(program::windowFunctions[id].name)) {
            context.scopes.defineEverywhere(
                *name, {.kind = BindingKind::windowFunction, .id = id, .builtIn = true, .definedAt = {}});
        }
    }
}

// Gives a script's function or const its name for the whole file, or reports the name taken; whether it got it.
bool bindGlobal(Context& context, base::NameId name, base::Span span, BindingKind kind, std::uint32_t id) {
    const Binding& existing = context.scopes.findTaken(name);
    Binding binding = {.kind = kind, .id = id, .definedAt = span.start};
    // For every file; the program's own of that name is found before it.
    if (existing.kind == BindingKind::none && context.isGivenToProgram(name, span.start)) {
        binding.yields = program::isAnimationName(context.names.text(name));
        context.scopes.defineEverywhere(name, binding);
        return true;
    }
    if (existing.kind == BindingKind::none) {
        context.scopes.defineGlobal(name, binding);
        return true;
    }
    context.reportTaken(name, span, existing);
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

// The token after the parts read from the name at `token`: the `=` of `spots[0].x = 5`.
lex::TokenIndex afterParts(const Context& context, lex::TokenIndex token) {
    const auto kindAt = [&](lex::TokenIndex at) { return context.tokens.tokens[at].kind(); };
    ++token.value;
    while (kindAt(token) == lex::TokenKind::dot || kindAt(token) == lex::TokenKind::leftSquare) {
        if (kindAt(token) == lex::TokenKind::dot) {
            token.value += 2;
            continue;
        }
        for (int open = 0; kindAt(token) != lex::TokenKind::endOfFile; ++token.value) {
            open += kindAt(token) == lex::TokenKind::leftSquare ? 1 : 0;
            open -= kindAt(token) == lex::TokenKind::rightSquare ? 1 : 0;
            if (open == 0) {
                ++token.value;
                break;
            }
        }
    }
    return token;
}

// Whether the node is a name its line changes, or changes a part of: before `=`, `+=` and the like, or one of several.
bool changesName(const Context& context, const parse::NodeRange& statement, std::uint32_t node) {
    const parse::NodeKind kind = context.node(node).kind;
    if (kind == parse::NodeKind::targetName) {
        return true;
    }
    if (kind != parse::NodeKind::name) {
        return false;
    }
    const lex::TokenIndex next = afterParts(context, context.node(node).token);
    if (parse::isAssignment(context.tokens.tokens[next].kind())) {
        return true;
    }
    // One of several, `green[0], x = 5, 1`: its last token is its targetPlace's.
    for (std::uint32_t after = node + 1; after < statement.end; ++after) {
        if (context.node(after).token.value >= next.value) {
            return false;
        }
        if (context.node(after).kind == parse::NodeKind::targetPlace) {
            return true;
        }
    }
    return false;
}

// A line that couldn't be read that may define an operator, its receipt: it starts with a bracket or a sign and holds
// a `:`, as its sides do, or a `:=`.
std::optional<ErrorCause> mayDefineOperator(const Context& context, std::uint32_t node) {
    const lex::TokenKind start = context.tokenKind(node);
    if (context.node(node).kind != parse::NodeKind::errorStatement ||
        (start != lex::TokenKind::leftParen && start != lex::TokenKind::minus && start != lex::TokenKind::leftSquare)) {
        return std::nullopt;
    }
    for (lex::TokenIndex token = context.node(node).token;; ++token.value) {
        switch (context.tokens.tokens[token].kind()) {
        case lex::TokenKind::colon:
        case lex::TokenKind::colonEqual:
            return context.tree.errorReceipts.at({.value = node});
        case lex::TokenKind::endOfLine:
        case lex::TokenKind::endOfFile:
            return std::nullopt;
        default:
            break;
        }
    }
}

// The roots of a struct's or an interface's lines, in order, those that couldn't be read too.
std::vector<std::uint32_t> memberLines(const TreeShape& shape, const parse::NodeRange& structure) {
    // The block's end and the struct's node come last.
    const std::uint32_t blockStart = shape.subtreeBegin(static_cast<std::uint32_t>(structure.end - 2));
    std::vector<std::uint32_t> lines;
    for (auto root = static_cast<std::uint32_t>(structure.end - 3); root > blockStart;
         root = shape.subtreeBegin(root) - 1) {
        lines.push_back(root);
    }
    std::ranges::reverse(lines);
    return lines;
}

// A struct's methods, each a definition of its own after the struct's; their names belong to the struct, not the file.
void collectMethods(Context& context, std::uint32_t structId) {
    const parse::NodeRange structure = context.functions[structId].nodes;
    const TreeShape shape(context.tree, structure);
    for (const std::uint32_t line : memberLines(shape, structure)) {
        if (context.node(line).kind != parse::NodeKind::function) {
            continue;
        }
        const std::uint32_t begin = shape.subtreeBegin(line);
        context.functions[structId].methods.push_back(static_cast<std::uint32_t>(context.functions.size()));
        context.functions.push_back({.methodOf = context.functions[structId].builds,
                                     .nodes = {.begin = begin, .end = line + 1},
                                     .name = context.nameAt(begin),
                                     .nameSpan = context.nodeSpan(begin),
                                     .bound = true});
    }
}

// Every function, struct and const of the script gets its name before any body is read, so they may be used above where
// they are defined.
std::vector<parse::NodeRange> collectDefinitions(Context& context) {
    std::vector<parse::NodeRange> scriptStatements;
    std::vector<std::uint32_t> brokenDefinitions;
    for (const parse::NodeRange& statement : parse::topLevelStatements(context.tree)) {
        const auto first = static_cast<std::uint32_t>(statement.begin);
        const auto last = static_cast<std::uint32_t>(statement.end - 1);
        context.enterFileOf(statement);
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
            if (context.node(first + 1).kind == parse::NodeKind::blanksStart) {
                // Its type waits for its blanks (readStructBlanks).
                const base::Span span = context.nodeSpan(first);
                const bool bound = bindGlobal(context, name, span, BindingKind::structWithBlanks, id);
                context.functions.push_back(
                    {.builds = Type::nothing, .nodes = statement, .name = name, .nameSpan = span, .bound = bound});
                collectMethods(context, id);
                continue;
            }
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
            collectMethods(context, id);
            continue;
        }
        if (context.node(last).kind == parse::NodeKind::interfaceDefinition) {
            const auto id = static_cast<std::uint32_t>(context.interfaces.size());
            context.interfaces.push_back(
                {.nodes = statement, .name = context.nameAt(first), .nameSpan = context.nodeSpan(first)});
            bindGlobal(context, context.nameAt(first), context.nodeSpan(first), BindingKind::interface, id);
            continue;
        }
        if (context.node(last).kind != parse::NodeKind::function) {
            if (!context.unreadOperator) {
                context.unreadOperator = mayDefineOperator(context, last);
            }
            scriptStatements.push_back(statement);
            for (auto node = static_cast<std::uint32_t>(statement.begin); node < statement.end; ++node) {
                const parse::NodeKind kind = context.node(node).kind;
                const base::NameId name = context.nameAt(node);
                // An unnamed function's input is no variable of the script's.
                const bool isInput =
                    node + 1 < statement.end && context.node(node + 1).kind == parse::NodeKind::parameter;
                if (kind == parse::NodeKind::bindingName && !isInput && !context.scriptVariables[name.value]) {
                    context.scriptVariables[name.value] = {
                        .definedAt = context.nodeSpan(node).start,
                        .definition = node == first && isPlainDefinition(context, last) ? std::optional(statement)
                                                                                        : std::nullopt};
                }
                if (changesName(context, statement, node) && context.scriptVariables[name.value]) {
                    context.scriptVariables[name.value]->changes = true;
                }
                if (kind == parse::NodeKind::invalidDefinition && node + 1 == statement.end) {
                    brokenDefinitions.push_back(node);
                }
            }
            continue;
        }
        if (context.tokenKind(first) != lex::TokenKind::name) {
            // An operator's definition: its symbol is its parametersStart's, after its blanks (parse/node_kinds.def).
            std::uint32_t symbol = first + 1;
            if (context.node(symbol).kind == parse::NodeKind::blanksStart) {
                symbol = TreeShape(context.tree, statement).closingOf(symbol) + 1;
            }
            context.functions.push_back({.symbol = context.tokenKind(symbol),
                                         .nodes = statement,
                                         .name = {},
                                         .nameSpan = context.nodeSpan(symbol)});
            continue;
        }
        FunctionInfo info = {.nodes = statement, .name = context.nameAt(first), .nameSpan = context.nodeSpan(first)};
        const auto id = static_cast<std::uint32_t>(context.functions.size());
        info.bound = bindGlobal(context, info.name, info.nameSpan, BindingKind::function, id);
        context.functions.push_back(std::move(info));
    }
    // A top-level line that couldn't be read: its name is accepted in silence everywhere.
    for (const std::uint32_t node : brokenDefinitions) {
        context.enterFileOf({.begin = node, .end = node + 1});
        const base::NameId name = context.nameAt(node);
        if (context.scopes.findTaken(name).kind == BindingKind::none) {
            context.scopes.defineGlobal(
                name, Binding::broken(context.tree.errorReceipts.at({.value = node}), context.nodeSpan(node).start));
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
    case BindingKind::interface:
        return {.span = span, .brokenBy = context.reportInterfaceAsType(span)};
    case BindingKind::none:
        return {.span = span, .brokenBy = context.reportUnknown(context.nameAt(partRoot), span)};
    case BindingKind::broken:
        return {.span = span, .brokenBy = binding.cause};
    default:
        return {.span = span};
    }
}

// A label's part as a struct's blank reads it: a type, or the cause of its not being one.
LabelPart typedPart(TypeRead read, base::Span span) {
    if (!read) {
        return {.span = span, .brokenBy = read.error()};
    }
    return {.type = *read, .span = span};
}

TypeRead typeAt(Context& context, const TreeShape& shape, std::uint32_t typeRoot);

// `Interval[f64]` or `Pair[f64]` in a function's first line: the label's name, `[`, the parts, `]`.
TypeRead labelledTypeAt(Context& context, const TreeShape& shape, std::uint32_t indexRoot) {
    const std::uint32_t begin = shape.subtreeBegin(indexRoot);
    const base::Span labelSpan = context.nodeSpan(begin);
    const Binding& label =
        context.node(begin).kind == parse::NodeKind::name ? context.scopes.find(context.nameAt(begin)) : Binding{};
    const bool isStruct = label.kind == BindingKind::structWithBlanks;
    if (label.kind == BindingKind::type) {
        return std::unexpected(context.reportNoBlank(labelSpan));
    }
    if (label.kind != BindingKind::box && !isStruct) {
        return std::unexpected(
            context.reportError(diagnostics::Kind::notAType, labelSpan, "expected a type, such as i64 or f64"));
    }
    const bool isList =
        label.kind == BindingKind::box && static_cast<program::BuiltKind>(label.id) == program::BuiltKind::list;
    std::vector<std::uint32_t> roots;
    // The parts' roots, last first: each subtree ends just before the next.
    for (std::uint32_t node = indexRoot - 1; node > begin + 1; node = shape.subtreeBegin(node) - 1) {
        roots.insert(roots.begin(), node);
    }
    std::vector<LabelPart> parts;
    for (const std::uint32_t root : roots) {
        const base::Span span = joined(context.nodeSpan(shape.subtreeBegin(root)), context.nodeSpan(root));
        parts.push_back(isStruct || isList ? typedPart(typeAt(context, shape, root), span)
                                           : labelPartAt(context, shape, root));
    }
    if (isStruct) {
        return context.writtenKind(label.id, labelSpan, parts);
    }
    return context.boxType(static_cast<program::BuiltKind>(label.id), labelSpan, parts);
}

// `(low: f64, high: f64)` in a function's first line: each part's name if given, then its type.
TypeRead tupleTypeAt(Context& context, const TreeShape& shape, std::uint32_t tupleRoot) {
    const std::uint32_t begin = shape.subtreeBegin(tupleRoot);
    std::vector<std::uint32_t> roots;
    // The parts' roots, last first: each subtree ends just before the next.
    for (std::uint32_t node = tupleRoot - 1; node > begin; node = shape.subtreeBegin(node) - 1) {
        roots.insert(roots.begin(), node);
    }
    program::BuiltType built = {.kind = program::BuiltKind::tuple};
    std::vector<PartName> names;
    std::optional<ErrorCause> broken;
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
        const TypeRead type = typeAt(context, shape, named ? root - 1 : root);
        if (!type) {
            broken = broken.value_or(type.error());
            continue;
        }
        built.parts.push_back(*type);
        names.push_back(name);
    }
    if (broken) {
        return std::unexpected(*broken);
    }
    if (const std::optional<diagnostics::Reported> clash = context.partNamesBroken(names, true, built.names)) {
        return std::unexpected(*clash);
    }
    return context.program.types.intern(std::move(built));
}

// A type that may be `f64*`: then the list of them, and `isSeveral`.
TypeRead severalAt(Context& context, const TreeShape& shape, std::uint32_t typeRoot, bool& isSeveral) {
    isSeveral = context.node(typeRoot).kind == parse::NodeKind::severalType;
    if (!isSeveral) {
        return typeAt(context, shape, typeRoot);
    }
    const base::Span span = joined(context.nodeSpan(shape.subtreeBegin(typeRoot)), context.nodeSpan(typeRoot - 1));
    return context.boxType(program::BuiltKind::list, span, {typedPart(typeAt(context, shape, typeRoot - 1), span)});
}

// A type written in a function's first line: a name, i64 or f64, a box's label, `Interval[f64]`, or a tuple's type.
TypeRead typeAt(Context& context, const TreeShape& shape, std::uint32_t typeRoot) {
    if (context.node(typeRoot).kind == parse::NodeKind::index) {
        return labelledTypeAt(context, shape, typeRoot);
    }
    if (context.node(typeRoot).kind == parse::NodeKind::tuple) {
        return tupleTypeAt(context, shape, typeRoot);
    }
    if (context.node(typeRoot).kind == parse::NodeKind::thisType) {
        return context.thisType();
    }
    if (context.node(typeRoot).kind == parse::NodeKind::severalType) {
        const base::Span type = joined(context.nodeSpan(shape.subtreeBegin(typeRoot)), context.nodeSpan(typeRoot - 1));
        return std::unexpected(context.reportMisplacedStar(type, context.nodeSpan(typeRoot)));
    }
    if (context.node(typeRoot).kind == parse::NodeKind::nothingType) {
        return context.program.types.nothingValue();
    }
    const std::uint32_t begin = shape.subtreeBegin(typeRoot);
    const base::Span span = context.nodeSpan(begin);
    if (context.node(typeRoot).kind == parse::NodeKind::conversion) {
        return std::unexpected(context.reportFunctionType(joined(span, context.nodeSpan(typeRoot - 1))));
    }
    if (begin != typeRoot || context.node(typeRoot).kind != parse::NodeKind::name) {
        return std::unexpected(
            context.reportError(diagnostics::Kind::notAType, span, "expected a type, such as i64 or f64"));
    }
    const base::NameId name = context.nameAt(typeRoot);
    const Binding& binding = context.scopes.find(name);
    switch (binding.kind) {
    case BindingKind::type:
        return static_cast<Type>(binding.id);
    case BindingKind::box:
        return std::unexpected(context.reportBareBox(static_cast<program::BuiltKind>(binding.id), span));
    case BindingKind::structWithBlanks:
        return std::unexpected(context.reportBareStruct(binding.id, span));
    case BindingKind::interface:
        return std::unexpected(context.reportInterfaceAsType(span));
    case BindingKind::none:
        return std::unexpected(context.reportUnknown(name, span));
    case BindingKind::broken:
        return std::unexpected(binding.cause.value());
    default:
        return std::unexpected(
            context.reportError(diagnostics::Kind::notAType, span, "expected a type, such as i64 or f64"));
    }
}

// What the words after the `->` of a function's type say; those in the wrong order were told by the parser.
program::GivenBack givenBackAfter(const Context& context, lex::TokenIndex arrow) {
    bool isMut = false;
    for (std::uint32_t index = arrow.value + 1;; ++index) {
        switch (context.tokens.tokens[{.value = index}].kind()) {
        case lex::TokenKind::lookKeyword:
            return program::GivenBack::look;
        case lex::TokenKind::sliceKeyword:
            return program::GivenBack::sliceToChange;
        case lex::TokenKind::mutKeyword:
            isMut = true;
            break;
        default:
            return isMut ? program::GivenBack::toChange : program::GivenBack::own;
        }
    }
}

// The words before an input of a function's type; those in the wrong place were told by the parser.
struct InputWords {
    bool keep = false;
    bool mut = false;
    bool slice = false;
};

InputWords wordsBefore(const Context& context, lex::TokenIndex input) {
    InputWords words;
    for (std::uint32_t index = input.value - 1;; --index) {
        switch (context.tokens.tokens[{.value = index}].kind()) {
        case lex::TokenKind::keepKeyword:
            words.keep = true;
            break;
        case lex::TokenKind::mutKeyword:
            words.mut = true;
            break;
        case lex::TokenKind::sliceKeyword:
            words.slice = true;
            break;
        default:
            return words;
        }
    }
}

// `(f64, i64) -> f64`, a function's type in a first line: its inputs, brackets round several, and what it gives.
TypeRead signatureAt(Context& context, const TreeShape& shape, std::uint32_t typeRoot) {
    const std::uint32_t inputsRoot = shape.subtreeBegin(typeRoot - 1) - 1;
    const std::uint32_t begin = shape.subtreeBegin(inputsRoot);
    std::vector<std::uint32_t> roots = {inputsRoot};
    const parse::NodeKind kind = context.node(inputsRoot).kind;
    if (kind == parse::NodeKind::tuple || kind == parse::NodeKind::paren) {
        roots.clear();
        // The inputs' roots, last first: each subtree ends just before the next.
        for (std::uint32_t node = inputsRoot - 1; node > begin; node = shape.subtreeBegin(node) - 1) {
            roots.insert(roots.begin(), node);
        }
    }
    const lex::TokenIndex arrow = context.node(typeRoot).token;
    program::BuiltType built = {.kind = program::BuiltKind::signature,
                                .givenBack = givenBackAfter(context, arrow),
                                .givesNoValue = context.node(typeRoot - 1).kind == parse::NodeKind::nothingType};
    roots.push_back(typeRoot - 1);
    std::optional<ErrorCause> broken;
    for (const std::uint32_t root : roots) {
        const base::Span span = joined(context.nodeSpan(shape.subtreeBegin(root)), context.nodeSpan(root));
        if (context.node(root).kind == parse::NodeKind::typedPart) {
            const diagnostics::Reported told = context.reportError(diagnostics::Kind::notBuiltYet, span,
                                                                   "a name in a function's type isn't built yet");
            broken = broken.value_or(told);
            continue;
        }
        const bool isAnswer = root == typeRoot - 1;
        const bool mayBeSeveral = isAnswer && built.givenBack == program::GivenBack::own;
        const TypeRead type =
            mayBeSeveral ? severalAt(context, shape, root, built.givesSeveral) : typeAt(context, shape, root);
        if (!type) {
            broken = broken.value_or(type.error());
        } else {
            // `keep mut`, told by the parser, is read as `keep`.
            const InputWords words = wordsBefore(context, context.node(shape.subtreeBegin(root)).token);
            const bool changes = words.mut && !words.keep;
            const bool isInput = root != typeRoot - 1;
            built.parts.push_back(*type);
            built.keeps.push_back(words.keep);
            built.muts.push_back(changes);
            built.slices.push_back(isInput && changes && words.slice && !refuseSliceOf(context, *type, span));
        }
    }
    if (broken) {
        return std::unexpected(*broken);
    }
    built.element = built.parts.back();
    built.parts.pop_back();
    built.keeps.pop_back();
    built.muts.pop_back();
    built.slices.pop_back();
    if (!std::ranges::contains(built.keeps, true)) {
        built.keeps.clear();
    }
    if (!std::ranges::contains(built.muts, true)) {
        built.muts.clear();
    }
    if (!std::ranges::contains(built.slices, true)) {
        built.slices.clear();
    }
    return context.program.types.intern(std::move(built));
}

// `f: List[f64] -> look f64`, or a look where no input holds one: told, and the type taken without its `look`. With a
// blank, a call decides it.
Type signatureLookChecked(Context& context, const FunctionInfo& info, Type signature, base::NameId parameter,
                          base::Span returnedSpan) {
    program::BuiltType built = context.program.types.shape(signature);
    const auto holdsBlank = [&](Type type) { return context.holdsBlank(info, type); };
    if (built.givenBack != program::GivenBack::look || holdsBlank(built.element) ||
        std::ranges::any_of(built.parts, holdsBlank)) {
        return signature;
    }
    const bool isSmall = !context.program.types.holdsList(built.element);
    // A kept input is the function's own, so there is nothing of the caller's to look at.
    std::vector<Type> lent;
    for (std::size_t input = 0; input < built.parts.size(); ++input) {
        if (!built.keepsInput(input)) {
            lent.push_back(built.parts[input]);
        }
    }
    if (!isSmall && !context.looksAllowed(lent, built.element).empty()) {
        return signature;
    }
    const bool keepsIt = !context.looksAllowed(built.parts, built.element).empty();
    const std::string type = context.program.types.name(built.element, context.names,
                                                        static_cast<std::size_t>(context.checkOptions.maxTypeDepth));
    context.report(diagnostics::Kind::misplacedLook, returnedSpan,
                   isSmall   ? std::format("there is nothing to look at: `{}` is small, so it is copied", type)
                   : keepsIt ? std::format("there is nothing to look at: `{}` keeps the `{}`, so it gives back its own",
                                           context.names.text(parameter), type)
                             : std::format("there is nothing to look at: `{}` is given no `{}`, so it gives a new one",
                                           context.names.text(parameter), type),
                   {{.text = "take out the `look`"}});
    built.givenBack = program::GivenBack::own;
    return context.program.types.intern(std::move(built));
}

// The interface a function's parameter takes, if its type is one's name; a field, an operator's side and an interface's
// own parameters take none yet.
std::optional<std::uint32_t> interfaceAt(const Context& context, const FunctionInfo& info, std::uint32_t typeRoot) {
    if (info.builds || info.symbol || info.isAsked || context.node(typeRoot).kind != parse::NodeKind::name) {
        return std::nullopt;
    }
    const Binding& binding = context.scopes.find(context.nameAt(typeRoot));
    return binding.kind == BindingKind::interface ? std::optional(binding.id) : std::nullopt;
}

// `p: Pair`, a pair of anything (the user's rule, docs/design/structs.md): `Pair[T]` with a `T` the function can't
// name, asking what the struct's own does. Only a function's parameter may be one.
std::optional<Type> bareStructAt(Context& context, FunctionInfo& info, std::uint32_t typeRoot) {
    if (info.builds || info.symbol || info.isAsked || context.node(typeRoot).kind != parse::NodeKind::name) {
        return std::nullopt;
    }
    const Binding& binding = context.scopes.find(context.nameAt(typeRoot));
    // With no blanks, theirs had a mistake, already told.
    if (binding.kind != BindingKind::structWithBlanks || context.functions[binding.id].blanks.empty()) {
        return std::nullopt;
    }
    const std::uint32_t definition = binding.id;
    std::vector<Type> types;
    for (const Blank& blank : context.functions[definition].blanks) {
        types.push_back(context.newPlaceholder(blank.name));
        info.blanks.push_back({.name = blank.name,
                               .span = context.nodeSpan(typeRoot),
                               .placeholder = types.back(),
                               .interfaces = blank.interfaces,
                               .unnamedOf = definition});
    }
    return context.kindOf(definition, std::move(types));
}

// A condition on a blank, `Adds` in `T: Adds`: an interface's name. When it isn't one, the cause of the mistake told.
std::optional<ErrorCause> readCondition(Context& context, Blank& blank, std::uint32_t node) {
    const base::NameId name = context.nameAt(node);
    const base::Span span = context.nodeSpan(node);
    const Binding& binding = context.scopes.find(name);
    if (binding.kind == BindingKind::interface) {
        if (!std::ranges::contains(blank.interfaces, binding.id)) {
            blank.interfaces.push_back(binding.id);
        }
        return std::nullopt;
    }
    if (binding.kind == BindingKind::none) {
        return context.reportUnknown(name, span);
    }
    if (binding.kind == BindingKind::broken) {
        return binding.cause;
    }
    return context.reportError(
        diagnostics::Kind::blankDefinition, span,
        std::format("a condition is an interface, but `{}` isn't one", context.names.text(name)));
}

// `[T: Adds, U]` and `where U: HasArea`: each blank defined, for the rest of the first line, with its conditions.
void readBlanks(Context& context, FunctionInfo& info) {
    bool afterWhere = false;
    std::optional<std::size_t> current;
    for (auto node = static_cast<std::uint32_t>(info.nodes.begin); node < info.bodyBegin; ++node) {
        const parse::NodeKind kind = context.node(node).kind;
        afterWhere = afterWhere || kind == parse::NodeKind::whereStart;
        if (kind == parse::NodeKind::condition && current) {
            if (const std::optional<ErrorCause> broken = readCondition(context, info.blanks[*current], node)) {
                info.breakSignature(*broken);
            }
        }
        if (kind != parse::NodeKind::blank) {
            continue;
        }
        const base::NameId name = context.nameAt(node);
        const base::Span span = context.nodeSpan(node);
        const auto known = std::ranges::find(info.blanks, name, &Blank::name);
        if (afterWhere) {
            current =
                known == info.blanks.end() ? std::nullopt : std::optional<std::size_t>(known - info.blanks.begin());
            if (!current) {
                info.breakSignature(context.reportError(
                    diagnostics::Kind::blankDefinition, span,
                    std::format("`{0}` isn't a blank here; blanks go after the function's name, as in `{1}[{0}]`",
                                context.names.text(name), context.names.text(info.name))));
            }
            continue;
        }
        const Binding& existing = context.scopes.findTaken(name);
        current = std::nullopt;
        if (existing.kind != BindingKind::none) {
            info.breakSignature(context.reportError(diagnostics::Kind::alreadyDefined, span,
                                                    context.takenBy(name, existing), {{.text = "pick another name"}}));
            continue;
        }
        const Type placeholder = context.newPlaceholder(name);
        current = info.blanks.size();
        info.blanks.push_back({.name = name, .span = span, .placeholder = placeholder});
        context.scopes.define(
            name, {.kind = BindingKind::type, .id = static_cast<std::uint32_t>(placeholder), .definedAt = span.start});
    }
}

// A blank in no parameter's type, or no field's: a call couldn't say what it stands for.
void reportUnusedBlanks(Context& context, FunctionInfo& info) {
    std::vector<Type> used(info.blanks.size(), Type::nothing);
    for (const std::optional<Type>& pattern : info.parameterPatterns) {
        if (pattern) {
            context.matchBlanks(info, *pattern, *pattern, used);
        }
    }
    // A function's type says its blanks too: `T` in `f: () -> T` by what the function gives.
    for (const std::optional<Type>& signature : info.parameterSignatures) {
        if (signature) {
            context.matchBlanks(info, *signature, *signature, used);
        }
    }
    for (std::size_t index = 0; index < info.blanks.size(); ++index) {
        // An unnamed one is unused only for a `self: Pair`, already told.
        if (info.brokenSignature || used[index] != Type::nothing || info.blanks[index].unnamedOf) {
            continue;
        }
        const std::string_view name = context.names.text(info.blanks[index].name);
        info.breakSignature(
            context.reportError(diagnostics::Kind::blankDefinition, info.blanks[index].span,
                                std::format("no {1} is a `{0}`, so a call can't say what `{0}` is", name,
                                            info.builds ? "field" : "parameter"),
                                {{.text = std::format("give it to one, as in `x: {}`, or take it out", name)}}));
    }
}

// A field written `use motion: Body`, the next of the struct's: it lends only if it holds a struct, its own fields and
// methods to lend (docs/design/embedding.md). One whose type is wrong was told already.
void readLender(Context& context, FunctionInfo& info, std::optional<Type> held, base::Span nameSpan) {
    if (!held || *held == Type::nothing) {
        return;
    }
    if (!context.program.types.isStruct(*held) || context.isPlaceholder(*held)) {
        const std::string is =
            context.isPlaceholder(*held)
                ? std::format("a `{}`, which may be any type", context.names.text(context.placeholder(*held).like.name))
                : context.describe(*held);
        context.report(
            diagnostics::Kind::useNeedsStruct, nameSpan,
            std::format("`use` lends a struct's fields and methods, but `{}` is {}", context.textOf(nameSpan), is),
            {{.text = "take out the `use`"}});
        return;
    }
    info.lends.push_back(static_cast<std::uint32_t>(info.parameterNames.size()));
}

// Where the parameter named at `name` says `word`: `mut` or `keep`, before its name, or `slice`, after its colon; on
// the other side the parser told it and read it as if in its place. In a function's type, those after the colon are its
// input's.
std::optional<lex::TokenIndex> wordOf(const Context& context, lex::TokenIndex name, lex::TokenKind word) {
    const auto kindAt = [&](std::uint32_t index) { return context.tokens.tokens[{.value = index}].kind(); };
    const auto isWord = [&](std::uint32_t index) {
        return kindAt(index) == lex::TokenKind::mutKeyword || kindAt(index) == lex::TokenKind::keepKeyword ||
               kindAt(index) == lex::TokenKind::sliceKeyword;
    };
    for (std::uint32_t index = name.value; index > 0 && isWord(index - 1); --index) {
        if (kindAt(index - 1) == word) {
            return lex::TokenIndex{.value = index - 1};
        }
    }
    if (kindAt(name.value + 1) != lex::TokenKind::colon || parse::isFunctionType(context.tokens, name.value + 2)) {
        return std::nullopt;
    }
    for (std::uint32_t index = name.value + 2; isWord(index); ++index) {
        if (kindAt(index) == word) {
            return lex::TokenIndex{.value = index};
        }
    }
    return std::nullopt;
}

// The `slice` a `mut` parameter says before its type, `written` being that type's node; none before what is no list,
// told.
std::optional<lex::TokenIndex> sliceSaid(Context& context, lex::TokenIndex name, std::optional<Type> type,
                                         std::uint32_t written) {
    const std::optional<lex::TokenIndex> said = wordOf(context, name, lex::TokenKind::sliceKeyword);
    if (!said || (type && isBroken(*type))) {
        return std::nullopt;
    }
    const bool isRefused = refuseSliceOf(context, type.value_or(Type::nothing), context.nodeSpan(written)).has_value();
    return isRefused ? std::nullopt : said;
}

// Reads the node if it is a parameter, or a struct's field; whether it was one.
bool readParameter(Context& context, const TreeShape& shape, FunctionInfo& info, std::uint32_t node) {
    const parse::NodeKind kind = context.node(node).kind;
    const bool defaulted =
        kind == parse::NodeKind::defaultedParameter || kind == parse::NodeKind::typedDefaultedParameter;
    const bool typed = kind == parse::NodeKind::typedParameter || kind == parse::NodeKind::typedDefaultedParameter;
    if (kind != parse::NodeKind::parameter && !typed && !defaulted) {
        return false;
    }
    const std::uint32_t nameNode = shape.subtreeBegin(node);
    const lex::TokenIndex token = context.node(nameNode).token;
    // Beside `keep`, `mut` is a mistake already told.
    const bool isMut = wordOf(context, token, lex::TokenKind::mutKeyword).has_value() &&
                       !wordOf(context, token, lex::TokenKind::keepKeyword);
    // The type annotation's node comes just before the default's subtree, if there is one.
    const std::uint32_t annotation = defaulted ? shape.subtreeBegin(node - 1) - 1 : node - 1;
    const std::optional<std::uint32_t> interface = typed ? interfaceAt(context, info, annotation - 1) : std::nullopt;
    std::optional<Type> type;
    std::optional<Type> pattern;
    std::optional<Type> signature;
    bool isSeveral = false;
    if (typed && !info.builds && !info.symbol && !info.isAsked &&
        context.node(annotation - 1).kind == parse::NodeKind::conversion) {
        const base::NameId name = context.nameAt(nameNode);
        const base::Span returned = context.nodeSpan(shape.subtreeBegin(annotation - 2));
        const TypeRead read = signatureAt(context, shape, annotation - 1).and_then([&](Type written) {
            return signatureMutChecked(context, info, written, name, returned);
        });
        if (!read) {
            info.breakSignature(read.error());
        }
        signature = read ? std::optional(signatureLookChecked(context, info, *read, name, returned)) : std::nullopt;
        type = read ? std::nullopt : std::optional(context.brokenTypes.make(read.error()));
    } else if (typed && !interface) {
        type = bareStructAt(context, info, annotation - 1);
        if (!type) {
            const bool mayBeSeveral = !info.builds && !info.symbol && !info.isAsked && !isMut;
            const TypeRead read = mayBeSeveral ? severalAt(context, shape, annotation - 1, isSeveral)
                                               : typeAt(context, shape, annotation - 1);
            if (!read) {
                info.breakSignature(read.error());
            }
            type = read ? *read : context.brokenTypes.make(read.error());
        }
        pattern = context.holdsBlank(info, *type) ? type : std::nullopt;
        type = pattern ? std::nullopt : type;
    }
    std::optional<parse::NodeRange> defaultNodes;
    if (defaulted) {
        defaultNodes = parse::NodeRange{.begin = shape.subtreeBegin(node - 1), .end = node};
    }
    context.anyMut = context.anyMut || isMut;
    // `keep` is taken on any type, a small value copied, and on `self` (the user's choices, parameters.md).
    const bool isKept = wordOf(context, token, lex::TokenKind::keepKeyword).has_value();
    if (info.builds && context.tokens.tokens[{.value = token.value - 1}].kind() == lex::TokenKind::useKeyword) {
        readLender(context, info, type ? type : pattern, context.nodeSpan(nameNode));
    }
    info.parameterNames.push_back(context.nameAt(nameNode));
    info.parameterSpans.push_back(context.nodeSpan(nameNode));
    info.parameterTokens.push_back(token);
    info.parameterMuts.push_back(isMut);
    info.parameterKeeps.push_back(isKept);
    info.parameterSeveral.push_back(isSeveral);
    info.parameterSlices.push_back(
        isMut && typed ? sliceSaid(context, token, type ? type : pattern, shape.subtreeBegin(annotation - 1))
                       : std::nullopt);
    info.parameterTypes.push_back(type);
    info.parameterInterfaces.push_back(interface);
    info.parameterSignatures.push_back(signature);
    info.parameterPatterns.push_back(pattern);
    info.defaults.push_back(defaultNodes);
    info.brokenDefaults.emplace_back();
    return true;
}

// A method without `self` first: told, with the fix; its calls are then accepted in silence, and its body still knows
// `self`, if any method in the file writes it.
void reportMissingSelf(Context& context, FunctionInfo& info, std::optional<base::NameId> self) {
    const std::string_view name = context.names.text(info.name);
    const lex::TokenIndex token = context.node(static_cast<std::uint32_t>(info.nodes.begin)).token;
    if (self && std::ranges::contains(info.parameterNames, *self)) {
        info.breakSignature(
            context.reportError(diagnostics::Kind::methodNeedsSelf, info.nameSpan,
                                std::format("`self` comes first in a method, before `{}`'s other parameters", name)));
        return;
    }
    lex::TokenIndex open = {.value = token.value + 1};
    while (context.tokens.tokens[open].kind() != lex::TokenKind::leftParen) {
        ++open.value;
    }
    const base::Span bracket = context.spanOf(open);
    const base::Position inside = {.value = bracket.start.value + bracket.length};
    const std::string added = info.parameterNames.empty() ? "self" : "self, ";
    info.breakSignature(context.reportError(
        diagnostics::Kind::methodNeedsSelf, info.nameSpan,
        std::format("a method's first parameter is `self`, what it is called on, as in `{}({}", name,
                    info.parameterNames.empty() ? "self)`" : "self, ...)`"),
        {{.text = "add `self`",
          .fix = diagnostics::Fix{.edits = {{.span = {.start = inside, .length = 0}, .text = added}}}}}));
    if (!self) {
        return;
    }
    info.parameterNames.insert(info.parameterNames.begin(), *self);
    info.parameterSpans.insert(info.parameterSpans.begin(), info.nameSpan);
    info.parameterTokens.insert(info.parameterTokens.begin(), token);
    const bool hasBlanks = context.holdsBlank(info, *info.methodOf);
    info.parameterMuts.insert(info.parameterMuts.begin(), true);
    info.parameterKeeps.insert(info.parameterKeeps.begin(), false);
    info.parameterSeveral.insert(info.parameterSeveral.begin(), false);
    info.parameterSlices.insert(info.parameterSlices.begin(), std::nullopt);
    info.parameterTypes.insert(info.parameterTypes.begin(), hasBlanks ? std::nullopt : info.methodOf);
    info.parameterInterfaces.insert(info.parameterInterfaces.begin(), std::nullopt);
    info.parameterSignatures.insert(info.parameterSignatures.begin(), std::nullopt);
    info.parameterPatterns.insert(info.parameterPatterns.begin(), hasBlanks ? info.methodOf : std::nullopt);
    info.defaults.insert(info.defaults.begin(), std::nullopt);
    info.brokenDefaults.insert(info.brokenDefaults.begin(), std::nullopt);
}

// A method's `self`: first, of its struct's type whether that is written or not, and never with a default.
void readSelf(Context& context, FunctionInfo& info) {
    const std::optional<base::NameId> self = context.names.find("self");
    if (!self || info.parameterNames.empty() || info.parameterNames.front() != *self) {
        reportMissingSelf(context, info, self);
        return;
    }
    const std::optional<Type> written = info.parameterTypes.front();
    const std::optional<Type> pattern = info.parameterPatterns.front();
    const bool otherType =
        (written && !isBroken(*written) && *written != *info.methodOf) || (pattern && *pattern != *info.methodOf);
    if (otherType || info.parameterInterfaces.front() || info.parameterSignatures.front()) {
        context.report(diagnostics::Kind::methodNeedsSelf, info.parameterSpans.front(),
                       std::format("`self` is always {} here, so it needs no type", context.describe(*info.methodOf)));
    }
    const bool hasBlanks = context.holdsBlank(info, *info.methodOf);
    info.parameterTypes.front() = hasBlanks ? std::nullopt : info.methodOf;
    info.parameterInterfaces.front() = std::nullopt;
    info.parameterSignatures.front() = std::nullopt;
    info.parameterPatterns.front() = hasBlanks ? info.methodOf : std::nullopt;
    if (info.defaults.front()) {
        context.report(diagnostics::Kind::methodNeedsSelf, info.parameterSpans.front(),
                       "`self` is what the method is called on, so it takes no default");
        info.defaults.front() = std::nullopt;
    }
}

/*
 * A method of `Pair[T]` is `swapped[T](self: Pair[T])` to the checker: blanks of its own named as the struct's, with
 * its conditions, so its `where T: Adds` asks only of this method's `T` (docs/architecture/struct-blanks.md).
 */
void giveStructBlanks(Context& context, FunctionInfo& info) {
    if (!info.methodOf || context.program.types.shape(*info.methodOf).blankTypes.empty()) {
        return;
    }
    const std::uint32_t structure = context.program.types.shape(*info.methodOf).definition;
    std::vector<Type> placeholders;
    for (const Blank& blank : context.functions[structure].blanks) {
        placeholders.push_back(context.newPlaceholder(blank.name));
        info.blanks.push_back({.name = blank.name,
                               .span = blank.span,
                               .placeholder = placeholders.back(),
                               .interfaces = blank.interfaces,
                               .ofStruct = true});
        context.scopes.define(blank.name, {.kind = BindingKind::type,
                                           .id = static_cast<std::uint32_t>(placeholders.back()),
                                           .definedAt = blank.span.start});
    }
    info.methodOf = context.kindOf(structure, std::move(placeholders));
}

void readSignature(Context& context, FunctionInfo& info) {
    const TreeShape shape(context.tree, info.nodes);
    const auto functionNode = static_cast<std::uint32_t>(info.nodes.end - 1);
    // An interface's line ends where a body would begin.
    info.bodyBegin = info.isAsked ? functionNode : shape.subtreeBegin(functionNode - 1);
    info.bodyStart = context.nodeSpan(functionNode).start;
    context.enterFileOf(info.nodes);
    context.scopes.open();
    giveStructBlanks(context, info);
    readBlanks(context, info);
    std::uint32_t last = info.bodyBegin - 1;
    if (context.node(last).kind == parse::NodeKind::whereConditions) {
        last = shape.subtreeBegin(last) - 1;
    }
    const parse::NodeKind returned = context.node(last).kind;
    info.returnsLook = returned == parse::NodeKind::lookReturnType;
    info.returnsSlice = returned == parse::NodeKind::sliceReturnType;
    info.returnsMut = info.returnsSlice || returned == parse::NodeKind::mutReturnType;
    if (info.returnsPart() || returned == parse::NodeKind::returnType) {
        info.returnWritten = true;
        info.returnTypeSpan = context.nodeSpan(shape.subtreeBegin(last - 1));
        const bool mayBeSeveral = !info.returnsPart() && !info.isAsked;
        const TypeRead read =
            mayBeSeveral ? severalAt(context, shape, last - 1, info.returnsSeveral) : typeAt(context, shape, last - 1);
        info.writtenReturnType = read ? *read : context.brokenTypes.make(read.error());
        if (info.returnsSeveral) {
            info.returnTypeSpan = joined(info.returnTypeSpan, context.nodeSpan(last - 1));
        }
        if (context.node(last - 1).kind == parse::NodeKind::nothingType) {
            // No value, not nothing held as one.
            info.writtenReturnType = Type::nothing;
        }
    }
    for (auto node = static_cast<std::uint32_t>(info.nodes.begin); node < info.bodyBegin; ++node) {
        // An unnamed function in a default has inputs of its own.
        if (context.node(node).kind == parse::NodeKind::unnamedStart) {
            node = shape.closingOf(node);
        }
        readParameter(context, shape, info, node);
    }
    context.scopes.close();
    if (info.methodOf) {
        readSelf(context, info);
    }
    reportUnusedBlanks(context, info);
    checkWrittenReturn(context, info);
}

// A name a struct's line gives a field or a method.
struct Member {
    base::NameId name;
    bool isMethod;
};

// One name means one thing in a struct (the user's rule): told where a line gives a name again.
void addMember(Context& context, FunctionInfo& info, std::vector<Member>& members, Member added, base::Span span) {
    const auto earlier = std::ranges::find(members, added.name, &Member::name);
    if (earlier == members.end()) {
        members.push_back(added);
        return;
    }
    std::vector<diagnostics::Help> help;
    if (earlier->isMethod != added.isMethod) {
        help.push_back({.text = "a field and a method can't share a name; rename one of them"});
    }
    info.breakSignature(
        context.reportError(diagnostics::Kind::alreadyDefined, span,
                            std::format("`{}` already has a {} `{}`", context.names.text(info.name),
                                        earlier->isMethod ? "method" : "field", context.names.text(added.name)),
                            std::move(help)));
}

// `where T: Adds` ending an `implements` line, from its `whereStart`: the struct's blanks, each with its own conditions
// and the line's; for a mistake, the cause of the first told.
std::expected<std::vector<Blank>, ErrorCause> readImplementsWhere(Context& context, FunctionInfo& info,
                                                                  std::uint32_t start, std::uint32_t end) {
    std::vector<Blank> blanks = info.blanks;
    std::optional<ErrorCause> broken;
    std::optional<std::size_t> current;
    for (std::uint32_t node = start + 1; node < end; ++node) {
        const parse::NodeKind kind = context.node(node).kind;
        if (kind == parse::NodeKind::condition && current) {
            if (const std::optional<ErrorCause> wrong = readCondition(context, blanks[*current], node)) {
                broken = broken.value_or(*wrong);
            }
        }
        if (kind != parse::NodeKind::blank) {
            continue;
        }
        const base::NameId name = context.nameAt(node);
        const auto known = std::ranges::find(blanks, name, &Blank::name);
        current = known == blanks.end() ? std::nullopt : std::optional<std::size_t>(known - blanks.begin());
        if (!current) {
            const std::string_view structName = context.names.text(info.name);
            const diagnostics::Reported told = context.reportError(
                diagnostics::Kind::blankDefinition, context.nodeSpan(node),
                info.blanks.empty() ? std::format("`{}` has no blanks, so its `implements` has no `where`", structName)
                                    : std::format("`{}` isn't a blank of `{}`", context.names.text(name), structName));
            broken = broken.value_or(told);
        }
    }
    if (broken) {
        return std::unexpected(*broken);
    }
    return blanks;
}

// `implements HasArea, Drawable`: each name an interface's, once; a `where` after them holds for each.
void readImplements(Context& context, FunctionInfo& info, parse::NodeRange line) {
    // The names are between the start and the line's own node, or its `where`.
    const auto lineNode = static_cast<std::uint32_t>(line.end - 1);
    auto namesEnd = static_cast<std::uint32_t>(line.begin + 1);
    while (namesEnd < lineNode && context.node(namesEnd).kind == parse::NodeKind::name) {
        ++namesEnd;
    }
    std::vector<Implemented> said;
    for (auto node = static_cast<std::uint32_t>(line.begin + 1); node < namesEnd; ++node) {
        const base::NameId name = context.nameAt(node);
        const base::Span span = context.nodeSpan(node);
        const Binding& binding = context.scopes.find(name);
        if (binding.kind == BindingKind::none) {
            context.reportUnknown(name, span);
        } else if (binding.kind == BindingKind::interface) {
            if (std::ranges::contains(info.implemented, binding.id, &Implemented::interface) ||
                std::ranges::contains(said, binding.id, &Implemented::interface)) {
                context.report(diagnostics::Kind::alreadyDefined, span,
                               std::format("`{}` already implements `{}`", context.names.text(info.name),
                                           context.names.text(name)));
                continue;
            }
            said.push_back({.interface = binding.id, .span = span});
        } else if (binding.kind != BindingKind::broken) {
            context.report(diagnostics::Kind::interfaceLine, span,
                           std::format("a struct implements interfaces, but `{}` isn't one", context.names.text(name)));
        }
    }
    if (namesEnd < lineNode) {
        const std::expected<std::vector<Blank>, ErrorCause> blanks =
            readImplementsWhere(context, info, namesEnd, lineNode);
        if (!blanks) {
            return;
        }
        // Each its own placeholders, filled from its own blanks (Context::givePlaceholders).
        for (Implemented& one : said) {
            one.blanks = *blanks;
            for (Blank& blank : one.blanks) {
                blank.placeholder = context.newPlaceholder(blank.name);
            }
        }
    }
    info.implemented.append_range(said);
}

// Checks one line of an interface, its first line read as a function's: every type written, and no defaults.
void checkAsked(Context& context, InterfaceInfo& interface, FunctionInfo& asked) {
    const auto refuse = [&](base::Span span, std::string message) {
        const diagnostics::Reported told =
            context.reportError(diagnostics::Kind::interfaceLine, span, std::move(message));
        interface.brokenBy = interface.brokenBy.value_or(told);
    };
    for (std::size_t index = 0; index < asked.parameterTypes.size(); ++index) {
        if (!asked.parameterTypes[index]) {
            refuse(asked.parameterSpans[index], std::format("a parameter in an interface has its type, as in `{}: f64`",
                                                            context.names.text(asked.parameterNames[index])));
        }
        if (asked.defaults[index]) {
            refuse(asked.parameterSpans[index], "a default goes in each struct, not in an interface");
        }
    }
    if (!asked.symbol) {
        const auto same = [&](const FunctionInfo& other) { return !other.symbol && other.name == asked.name; };
        if (std::ranges::any_of(interface.asked, same)) {
            refuse(asked.nameSpan, std::format("`{}` already asks for `{}`", context.names.text(interface.name),
                                               context.names.text(asked.name)));
        }
    } else if (!asked.brokenSignature && !std::ranges::contains(asked.parameterTypes, context.thisType())) {
        refuse(asked.nameSpan, "an operator in an interface has `ThisType` on some side");
    }
    const bool returnBroken = asked.writtenReturnType && isBroken(*asked.writtenReturnType);
    if (asked.asksWritten && asked.writtenReturnType && !returnBroken &&
        *asked.writtenReturnType != context.thisType()) {
        refuse(asked.nameSpan, std::format("this line says what can be a `ThisType`: `{} -> ThisType`",
                                           context.names.text(asked.name)));
    }
    if (asked.brokenSignature) {
        interface.brokenBy = interface.brokenBy.value_or(*asked.brokenSignature);
    }
    if (returnBroken) {
        interface.brokenBy = interface.brokenBy.value_or(context.brokenTypes.causeOf(*asked.writtenReturnType));
    }
}

void readInterface(Context& context, InterfaceInfo& interface) {
    const TreeShape shape(context.tree, interface.nodes);
    context.enterFileOf(interface.nodes);
    for (const std::uint32_t line : memberLines(shape, interface.nodes)) {
        const std::uint32_t begin = shape.subtreeBegin(line);
        FunctionInfo asked = {.isAsked = true, .nodes = {.begin = begin, .end = line + 1}, .name = {}, .nameSpan = {}};
        const bool isNamed = context.tokenKind(begin) == lex::TokenKind::name;
        asked.name = isNamed ? context.nameAt(begin) : base::NameId{};
        asked.nameSpan = context.nodeSpan(isNamed ? begin : begin + 1);
        if (readParameter(context, shape, asked, line)) {
            asked.asksField = true;
            asked.returnWritten = true;
            asked.writtenReturnType = asked.parameterTypes.front();
        } else if (context.node(line).kind == parse::NodeKind::requirement) {
            if (isNamed &&
                context.tokens.tokens[{.value = context.node(begin).token.value + 1}].kind() == lex::TokenKind::arrow) {
                asked.asksWritten = context.names.text(asked.name) == "writtenWhole" ? OperandKind::wholeNumber
                                                                                     : OperandKind::decimalNumber;
            } else if (isNamed) {
                asked.methodOf = context.thisType();
            } else {
                asked.symbol = context.tokenKind(begin + 1);
            }
            readSignature(context, asked);
        } else {
            // A line that couldn't be read.
            interface.brokenBy = interface.brokenBy.value_or(context.tree.errorReceipts.at({.value = line}));
            continue;
        }
        checkAsked(context, interface, asked);
        interface.asked.push_back(std::move(asked));
    }
}

// A struct's blanks, and the type it is inside itself, `Pair[T]`; before any type is read, as one may be `Pair[f64]`.
void readStructBlanks(Context& context, std::uint32_t definition) {
    FunctionInfo& info = context.functions[definition];
    const TreeShape shape(context.tree, info.nodes);
    info.bodyBegin = shape.subtreeBegin(static_cast<std::uint32_t>(info.nodes.end - 2));
    context.enterFileOf(info.nodes);
    context.scopes.open();
    readBlanks(context, info);
    context.scopes.close();
    info.builds = context.kindOf(definition, Context::placeholdersOf(info));
    info.returnWritten = true;
    info.writtenReturnType = info.builds;
    for (const std::uint32_t method : info.methods) {
        context.functions[method].methodOf = info.builds;
    }
}

// A field's type, each blank in it its placeholder; a broken type for one written wrong.
Type fieldType(const FunctionInfo& info, std::size_t field) {
    const std::optional<Type> pattern = info.parameterPatterns[field];
    return pattern ? *pattern : info.parameterTypes[field].value_or(Type::nothing);
}

// A struct's fields, which also become its type's; a line that couldn't be read may be a field, so its struct's
// mistakes stay silent. A mistake inside a method's body is the method's own.
void readFields(Context& context, FunctionInfo& info) {
    const TreeShape shape(context.tree, info.nodes);
    std::vector<Member> members;
    context.enterFileOf(info.nodes);
    context.scopes.open();
    for (const Blank& blank : info.blanks) {
        context.scopes.define(blank.name, {.kind = BindingKind::type,
                                           .id = static_cast<std::uint32_t>(blank.placeholder),
                                           .definedAt = blank.span.start});
    }
    for (const std::uint32_t line : memberLines(shape, info.nodes)) {
        if (readParameter(context, shape, info, line)) {
            addMember(context, info, members, {.name = info.parameterNames.back(), .isMethod = false},
                      info.parameterSpans.back());
        } else if (context.node(line).kind == parse::NodeKind::function) {
            const std::uint32_t start = shape.subtreeBegin(line);
            addMember(context, info, members, {.name = context.nameAt(start), .isMethod = true},
                      context.nodeSpan(start));
        } else if (context.node(line).kind == parse::NodeKind::implementsLine) {
            readImplements(context, info, {.begin = shape.subtreeBegin(line), .end = line + 1});
        } else if (context.node(line).kind == parse::NodeKind::checkLine) {
            info.checks.push_back(line);
        } else {
            // A line that couldn't be read.
            info.unreadMember = context.tree.errorReceipts.at({.value = line});
            info.breakSignature(*info.unreadMember);
        }
    }
    if (info.parameterNames.empty() && !info.brokenSignature) {
        info.breakSignature(
            context.reportError(diagnostics::Kind::expectedBlock, info.nameSpan,
                                std::format("`{}` has no fields; a struct needs at least one, as in " "`x: f64`",
                                            context.names.text(info.name))));
    }
    context.scopes.close();
    reportUnusedBlanks(context, info);
    std::vector<Type> fields;
    for (std::size_t field = 0; field < info.parameterTypes.size(); ++field) {
        fields.push_back(fieldType(info, field));
    }
    context.program.types.setFields(*info.builds, std::move(fields), info.parameterNames);
}

bool holdsItsBlank(const Context& context, std::uint32_t definition, std::size_t blank,
                   std::vector<std::pair<std::uint32_t, std::size_t>>& asked);

/*
 * Whether a value of this type holds one of the blank's itself, not only in a list: `Pair[T]` does, `Stack[T]` with its
 * `items: List[T]` doesn't. `asked` holds the structs on the way here, as one may hold itself, told later.
 */
bool holdsBeside(const Context& context, Type type, Type blank,
                 std::vector<std::pair<std::uint32_t, std::size_t>>& asked) {
    if (type == blank) {
        return true;
    }
    const program::TypeTable& types = context.program.types;
    if (types.isTuple(type)) {
        return std::ranges::any_of(types.shape(type).parts,
                                   [&](Type part) { return holdsBeside(context, part, blank, asked); });
    }
    if (!types.isStruct(type) || context.isPlaceholder(type)) {
        return false;
    }
    const program::BuiltType& shape = types.shape(type);
    for (std::size_t index = 0; index < shape.blankTypes.size(); ++index) {
        if (holdsBeside(context, shape.blankTypes[index], blank, asked) &&
            holdsItsBlank(context, shape.definition, index, asked)) {
            return true;
        }
    }
    return false;
}

bool holdsItsBlank(const Context& context, std::uint32_t definition, std::size_t blank,
                   std::vector<std::pair<std::uint32_t, std::size_t>>& asked) {
    if (std::ranges::contains(asked, std::pair(definition, blank))) {
        return false;
    }
    asked.emplace_back(definition, blank);
    const FunctionInfo& info = context.functions[definition];
    return std::ranges::any_of(context.program.types.shape(*info.builds).parts, [&](Type field) {
        return holdsBeside(context, field, info.blanks[blank].placeholder, asked);
    });
}

// The definitions of the structs a value of this type holds side by side: a struct's own, and those in its blanks,
// where a field holds that blank beside the others; or those in a tuple's parts; with `throughLists`, also those its
// lists do.
void addStructsHeld(const Context& context, Type type, bool throughLists, std::vector<std::uint32_t>& held) {
    if (context.isPlaceholder(type)) {
        return;
    }
    if (context.program.types.isStruct(type)) {
        const program::BuiltType& shape = context.program.types.shape(type);
        held.push_back(shape.definition);
        for (std::size_t blank = 0; blank < shape.blankTypes.size(); ++blank) {
            std::vector<std::pair<std::uint32_t, std::size_t>> asked;
            if (throughLists || holdsItsBlank(context, shape.definition, blank, asked)) {
                addStructsHeld(context, shape.blankTypes[blank], throughLists, held);
            }
        }
    } else if (context.program.types.isTuple(type)) {
        for (const Type part : context.program.types.shape(type).parts) {
            addStructsHeld(context, part, throughLists, held);
        }
    } else if (throughLists && context.program.types.isList(type)) {
        addStructsHeld(context, context.program.types.shape(type).element, throughLists, held);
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
 * that closes it, and that field's type taken as a mistake, so no walk over a struct's fields goes round. One holding
 * itself through a list, a tree, has an end, but isn't built yet: `throughLists` finds those, once the others are told.
 */
void reportStructsHoldingThemselves(Context& context, bool throughLists) {
    std::vector<std::vector<std::uint32_t>> held(context.functions.size());
    std::vector<bool> walked(context.functions.size(), false);
    for (std::uint32_t id = 0; id < context.functions.size(); ++id) {
        if (!context.functions[id].builds || context.functions[id].oneKindOf) {
            continue;
        }
        walked[id] = true;
        for (std::size_t field = 0; field < context.functions[id].parameterTypes.size(); ++field) {
            addStructsHeld(context, fieldType(context.functions[id], field), throughLists, held[id]);
        }
    }
    orderByNeeds(held, walked, [&](std::uint32_t looped, std::uint32_t, std::uint32_t last) {
        FunctionInfo& info = context.functions[last];
        std::optional<diagnostics::Reported> told;
        std::vector<Type> fields;
        for (std::size_t field = 0; field < info.parameterTypes.size(); ++field) {
            std::vector<std::uint32_t> inField;
            addStructsHeld(context, fieldType(info, field), throughLists, inField);
            if (std::ranges::find(inField, looped) != inField.end()) {
                if (!told) {
                    const std::string_view name = context.names.text(context.functions[looped].name);
                    const std::string through =
                        looped == last ? "" : std::format(", through `{}`,", context.names.text(info.name));
                    told =
                        throughLists
                            ? context.reportError(
                                  diagnostics::Kind::notBuiltYet, info.parameterSpans[field],
                                  std::format("a `{}` holding a list of its own kind{} isn't built yet", name, through))
                            : context.reportError(diagnostics::Kind::structHoldsItself, info.parameterSpans[field],
                                                  std::format("`{}` would hold itself{} without end", name,
                                                              through.empty() ? "," : through));
                }
                info.parameterTypes[field] = context.brokenTypes.make(*told);
                info.parameterPatterns[field] = std::nullopt;
            }
            fields.push_back(fieldType(info, field));
        }
        info.breakSignature(told.value());
        context.program.types.setFields(*info.builds, std::move(fields), info.parameterNames);
    });
}

// A copy's body, opened to be checked.
std::unique_ptr<BodyChecker> startBody(Context& context, std::uint32_t copy) {
    context.copies[copy].state = BodyState::open;
    context.openBodies.push_back(copy);
    const CopyInfo& opened = context.copies[copy];
    auto checker =
        std::make_unique<BodyChecker>(context, opened.scratch ? std::nullopt : std::optional(opened.function), copy);
    // A filler queued its defaults itself.
    if (opened.given.empty()) {
        const FunctionInfo& info = context.functions[opened.definition];
        // A struct's defaults are checked on their own (checkDefaults).
        if (opened.checks) {
            const TreeShape shape(context.tree, info.nodes);
            for (const std::uint32_t line : info.checks) {
                checker->queue({.begin = shape.subtreeBegin(line - 1), .end = line});
            }
            return checker;
        }
        // Where it is written its defaults come too, for the helpers they call; their values are left unused.
        for (std::size_t index = 0; info.writtenCopy == copy && index < info.defaults.size(); ++index) {
            if (info.defaults[index] && !info.brokenDefaults[index]) {
                checker->queue(*info.defaults[index]);
            }
        }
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
    const bool outer = context.checkingWritten;
    while (!stack.empty()) {
        auto& [checker, copy] = stack.back();
        // One checked where it is written, needed early by a struct still waiting, makes no copies for the program.
        context.checkingWritten = outer || (copy && context.copies[*copy].scratch);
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
    context.checkingWritten = outer;
}

} // namespace

void checkConstFiller(Context& context, std::uint32_t copy) {
    const bool outer = std::exchange(context.checkingWritten, false);
    checkFrom(context, startBody(context, copy), copy);
    context.checkingWritten = outer;
}

namespace {

// Every copy not checked yet, in the order made: those no call needed checked first, as their return type is
// written; the copies they make join the end of the list.
void checkWaitingCopies(Context& context) {
    for (std::uint32_t copy = 0; copy < context.copies.size(); ++copy) {
        if (context.copies[copy].state != BodyState::unchecked) {
            continue;
        }
        if (const std::optional<std::uint32_t> first = context.copies[copy].placesOf;
            first && context.copies[*first].failed) {
            context.copies[copy].state = BodyState::done;
            continue;
        }
        checkFrom(context, startBody(context, copy), copy);
    }
}

// Each `implements` line, whether its struct is used or not; a method whose return type is left out is checked first.
void checkImplements(Context& context) {
    for (std::uint32_t definition = 0; definition < context.functions.size(); ++definition) {
        // A struct with a blank is checked with placeholders, as a function where it is written: its copies are
        // scratch, the program's own already made.
        context.checkingWritten = !context.functions[definition].blanks.empty();
        context.enterFileOf(context.functions[definition].nodes);
        const std::size_t lines = context.functions[definition].implemented.size();
        for (std::size_t line = 0; line < lines; ++line) {
            std::optional<std::uint32_t> needed;
            do {
                BodyChecker checker(context, std::nullopt, std::nullopt);
                needed = checker.checkImplemented({.definition = definition, .line = line});
                checker.finishConsts();
                if (needed) {
                    checkFrom(context, startBody(context, *needed), *needed);
                }
            } while (needed);
        }
        // Those copies' own copies are scratch too.
        if (context.checkingWritten) {
            checkWaitingCopies(context);
        }
    }
    context.checkingWritten = false;
    checkWaitingCopies(context);
}

// Each type written in a struct's blank with a condition; last, once each line has its types where it is written.
void checkWrittenConditions(Context& context) {
    context.checkingWritten = true;
    for (const auto& [at, written] : context.writtenConditions) {
        std::optional<std::uint32_t> needed;
        do {
            BodyChecker checker(context, std::nullopt, std::nullopt);
            needed = checker.checkWrittenCondition(at.second, written);
            checker.finishConsts();
            if (needed) {
                checkFrom(context, startBody(context, *needed), *needed);
            }
        } while (needed);
    }
    // Those made for a method whose body tells whether it takes a slice.
    checkWaitingCopies(context);
    context.checkingWritten = false;
}

/*
 * Each unnamed function no call made a copy of, its inputs anything: `adder[T](k: T) := x => k + x`. As a copy, so one
 * mistake in several bodies that made it is told once, with the calls behind them. The copies its own calls make are
 * checked too where it is made by a function checked where it is written; elsewhere each could make another, without
 * end. Grows with the unnamed functions made and never called.
 */
void checkUncalledUnnamed(Context& context) {
    const bool outer = std::exchange(context.checkingWritten, true);
    std::uint32_t next = 0;
    while (next < context.functions.size()) {
        for (; next < context.functions.size(); ++next) {
            const FunctionInfo& info = context.functions[next];
            // One whose answer is dropped stands for the one it is made from, whose answer nothing asks for.
            const bool isVersion = info.madeFrom && !info.returnWritten;
            if (!info.isUnnamed || isVersion || !info.copies.empty() || context.isGivenToDrop(next)) {
                continue;
            }
            std::vector<Type> types(info.parameterTypes.size(), Type::nothing);
            types.front() = *info.parameterTypes.front();
            const std::optional<std::uint32_t> maker = info.madeInCopy;
            const std::optional<base::Span> call = maker ? context.copies[*maker].madeBy : std::nullopt;
            const std::optional<std::uint32_t> made = context.copyFor(next, types, call, call ? maker : std::nullopt);
            if (!made) {
                continue;
            }
            context.copies[*made].inputsUnknown = true;
            context.copies[*made].makesNoCopies =
                !maker || call || !context.copies[*maker].scratch || context.copies[*maker].makesNoCopies;
            checkFrom(context, startBody(context, *made), *made);
        }
        // Their calls' copies, which may make more.
        checkWaitingCopies(context);
    }
    context.checkingWritten = outer;
}

/*
 * Each function taking an interface, or with blanks, checked once where it is written, called or not, with the types
 * standing for any that fit (docs/architecture/interface-check.md). Last, so a copy the program needs is already made:
 * every copy made here is scratch.
 */
void checkWhereWritten(Context& context) {
    context.checkingWritten = true;
    for (std::uint32_t definition = 0; definition < context.functions.size(); ++definition) {
        if (!context.functions[definition].standIns.empty() && !context.functions[definition].builds) {
            const std::vector<Type> standIns = context.functions[definition].standIns;
            const std::optional<std::uint32_t> made = context.copyFor(definition, standIns);
            context.functions[definition].writtenCopy = made;
        }
        // A struct with a blank: its checks, `low <= high` for any `T` that fits, told once for every kind.
        const FunctionInfo& info = context.functions[definition];
        if (info.builds && !info.blanks.empty() && !info.checks.empty() && !info.brokenSignature) {
            context.makeCheckCopy(definition, context.program.types.shape(*info.builds).parts);
        }
    }
    checkWaitingCopies(context);
    checkUncalledUnnamed(context);
    context.checkingWritten = false;
}

// Each definition no call made a copy of, in file order: its body checked once for what doesn't wait for a call. It
// never pauses, as its calls make no copies.
void checkUncalledDefinitions(Context& context) {
    for (std::uint32_t definition = 0; definition < context.functions.size(); ++definition) {
        const FunctionInfo& info = context.functions[definition];
        if (info.builds || info.isAsked || info.isUnnamed || !info.copies.empty()) {
            continue;
        }
        BodyChecker body(context, BodyChecker::UncalledDefinition{.definition = definition});
        body.checkNodes({.begin = info.bodyBegin, .end = info.nodes.end - 1});
        body.finish();
    }
}

/*
 * The script's consts a script's const is worked out from: those its formula names, and those the defaults its structs
 * leave out name. Only those left out, so `const size := Ball(1, 3).radius` is fine where `radius`'s default is `size`.
 * Grows with the formula and those defaults, each read once.
 */
class ConstsUsed {
public:
    explicit ConstsUsed(const Context& context) : context(context) {}

    std::vector<std::uint32_t> of(const ConstInfo& info) {
        waiting.push_back(info.nodes);
        for (std::size_t next = 0; next < waiting.size(); ++next) {
            read(waiting[next]);
        }
        return used;
    }

private:
    // What a build gives: the places of its unnamed arguments, named ones counted, and the names of the rest.
    struct Given {
        std::vector<std::size_t> places = {};
        std::vector<base::NameId> names = {};
    };

    void read(parse::NodeRange range) {
        const TreeShape shape(context.tree, range);
        file = context.fileOf(range);
        for (auto node = static_cast<std::uint32_t>(range.begin); node < range.end; ++node) {
            const parse::NodeKind kind = context.node(node).kind;
            if (kind == parse::NodeKind::callStart) {
                readCall(shape, node);
            }
            if (kind != parse::NodeKind::name) {
                continue;
            }
            const Binding& binding = context.scopes.findGlobal(context.nameAt(node), file);
            if (binding.kind == BindingKind::constant && !std::ranges::contains(used, binding.id)) {
                used.push_back(binding.id);
            }
        }
    }

    void readCall(const TreeShape& shape, std::uint32_t callStart) {
        // `Pair` of `Pair(1, 2)` and of `Pair[f32](1, 2)`.
        const bool isIndexed = context.node(callStart - 1).kind == parse::NodeKind::index;
        const std::uint32_t callee = isIndexed ? shape.subtreeBegin(callStart - 1) : callStart - 1;
        const std::optional<std::uint32_t> structure = structNamed(callee);
        if (!structure) {
            return;
        }
        std::vector<std::uint32_t> arguments;
        for (std::uint32_t node = shape.closingOf(callStart) - 1; node > callStart;
             node = shape.subtreeBegin(node) - 1) {
            arguments.push_back(node);
        }
        std::ranges::reverse(arguments);
        Given given;
        for (std::size_t place = 0; place < arguments.size(); ++place) {
            if (context.node(arguments[place]).kind == parse::NodeKind::namedArgument) {
                given.names.push_back(context.nameAt(shape.subtreeBegin(arguments[place])));
            } else {
                given.places.push_back(place);
            }
        }
        addLeftOut(*structure, given);
    }

    std::optional<std::uint32_t> structNamed(std::uint32_t node) const {
        if (context.node(node).kind != parse::NodeKind::name) {
            return std::nullopt;
        }
        const Binding& binding = context.scopes.findGlobal(context.nameAt(node), file);
        if (binding.kind == BindingKind::structWithBlanks) {
            return binding.id;
        }
        const bool isStruct = binding.kind == BindingKind::type && !binding.builtIn;
        return isStruct ? structOf(static_cast<Type>(binding.id)) : std::nullopt;
    }

    std::optional<std::uint32_t> structOf(std::optional<Type> type) const {
        const bool isStruct =
            type && !isBroken(*type) && context.program.types.isStruct(*type) && !context.isPlaceholder(*type);
        return isStruct ? std::optional(context.program.types.shape(*type).definition) : std::nullopt;
    }

    std::optional<std::uint32_t> structHeld(const FunctionInfo& info, std::size_t field) const {
        return structOf(info.parameterTypes[field] ? info.parameterTypes[field] : info.parameterPatterns[field]);
    }

    // Whether a build may give the name: a field's, or one a `use` part lends.
    bool takes(std::uint32_t structure, base::NameId name) const {
        const FunctionInfo& info = context.functions[structure];
        return std::ranges::contains(info.parameterNames, name) ||
               std::ranges::any_of(info.lends, [&](std::uint32_t part) {
                   const std::optional<std::uint32_t> held = structHeld(info, part);
                   return held && takes(*held, name);
               });
    }

    // The defaults of the fields not given; a part given by the fields it lends is built, leaving its others out.
    void addLeftOut(std::uint32_t structure, const Given& given) {
        const FunctionInfo& info = context.functions[structure];
        for (std::size_t field = 0; field < info.parameterNames.size(); ++field) {
            if (std::ranges::contains(given.places, field) ||
                std::ranges::contains(given.names, info.parameterNames[field])) {
                continue;
            }
            Given lent;
            const bool lends = std::ranges::contains(info.lends, field);
            const std::optional<std::uint32_t> held = lends ? structHeld(info, field) : std::nullopt;
            for (const base::NameId name : given.names) {
                if (held && !std::ranges::contains(info.parameterNames, name) && takes(*held, name)) {
                    lent.names.push_back(name);
                }
            }
            if (!lent.names.empty()) {
                addLeftOut(*held, lent);
            } else if (info.defaults[field] && seen.insert(info.defaults[field]->begin).second) {
                waiting.push_back(*info.defaults[field]);
            }
        }
    }

    const Context& context;
    // That of the formula or default being read.
    source::FileId file = {};
    std::vector<std::uint32_t> used;
    // The formula, then each default left out, once.
    std::vector<parse::NodeRange> waiting;
    std::set<std::size_t> seen;
};

/*
 * The script's consts, worked out before any body, each after the consts it is worked out from (Zig's order-free
 * top level, docs/design/consts.md); a loop of them is reported once and its consts stay silent where used.
 */
void workOutScriptConsts(Context& context) {
    const std::size_t count = context.constants.size();
    std::vector<std::vector<std::uint32_t>> used(count);
    for (std::uint32_t id = 0; id < count; ++id) {
        used[id] = ConstsUsed(context).of(context.constants[id]);
    }
    const std::vector<std::uint32_t> order = orderByNeeds(
        used, std::vector<bool>(count, true), [&](std::uint32_t looped, std::uint32_t through, std::uint32_t) {
            ConstInfo& info = context.constants[looped];
            const std::string_view name = context.names.text(info.name);
            const std::string message = looped == through
                                            ? std::format("`{}` is worked out from itself", name)
                                            : std::format("`{}` is worked out from itself, through `{}`", name,
                                                          context.names.text(context.constants[through].name));
            // The loop's way back to it is the one use met before it is worked out.
            info.loopTold = context.reportError(diagnostics::Kind::constLoop, info.nameSpan, message);
        });
    BodyChecker consts(context, std::nullopt, std::nullopt);
    for (const std::uint32_t id : order) {
        context.enterFileOf(context.constants[id].nodes);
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
                       .brokenTypes = {},
                       .functions = {},
                       .copies = {},
                       .openBodies = {},
                       .reportedRecursion = {},
                       .pendingRecursion = {},
                       .constants = {},
                       .scriptVariables = std::vector<std::optional<ScriptVariable>>(names.size())};
    defineBuiltIns(context);
    const std::vector<parse::NodeRange> scriptStatements = collectDefinitions(context);
    // The kinds of structs with blanks join the list as they are named.
    const std::size_t definitions = context.functions.size();
    for (std::uint32_t id = 0; id < definitions; ++id) {
        if (context.functions[id].builds == Type::nothing) {
            readStructBlanks(context, id);
        }
    }
    for (std::uint32_t id = 0; id < definitions; ++id) {
        if (context.functions[id].builds) {
            readFields(context, context.functions[id]);
        }
    }
    reportStructsHoldingThemselves(context, false);
    reportStructsHoldingThemselves(context, true);
    context.giveWaitingFields();
    for (InterfaceInfo& interface : context.interfaces) {
        if (!interface.builtIn) {
            readInterface(context, interface);
        }
    }
    for (std::uint32_t id = 0; id < context.functions.size(); ++id) {
        if (!context.functions[id].builds) {
            readSignature(context, context.functions[id]);
            if (context.functions[id].symbol) {
                context.addOperator(id);
            }
            makeWrittenCopy(context, id);
        }
    }
    for (std::uint32_t id = 0; id < context.functions.size(); ++id) {
        const FunctionInfo& info = context.functions[id];
        // A struct with a blank: each kind's, made by its first build (BodyChecker::checksOf).
        if (info.builds && info.blanks.empty() && !info.oneKindOf && !info.checks.empty() && !info.brokenSignature) {
            context.makeCheckCopy(id, context.program.types.shape(*info.builds).parts);
        }
    }
    context.checksLists = std::ranges::any_of(context.functions, [&](const FunctionInfo& info) {
        return info.builds && !info.checks.empty() && context.program.types.holdsList(*info.builds);
    });
    context.anyChecks = std::ranges::any_of(
        context.functions, [](const FunctionInfo& info) { return info.builds && !info.checks.empty(); });
    context.givePlaceholders();
    workOutScriptConsts(context);
    // After the consts, which a default may use; before any call, which may leave one out.
    for (std::uint32_t id = 0; id < context.functions.size(); ++id) {
        // An unnamed function, made in a const's formula, has none; one kind of a struct has the struct's.
        if (!context.functions[id].isUnnamed && !context.functions[id].oneKindOf) {
            BodyChecker(context, BodyChecker::DefinitionDefaults{.definition = id}).checkDefaults();
        }
    }
    for (const auto& [type, kind] : context.kinds) {
        const FunctionInfo& origin = context.functions[*context.functions[kind].oneKindOf];
        context.functions[kind].brokenDefaults = origin.brokenDefaults;
        context.functions[kind].parameterClashes = origin.parameterClashes;
    }
    // The script's function follows the functions with every type written, so each of theirs is its place in the
    // file; copies made for calls come after.
    context.program.script = context.program.functions.push({.name = {}, .at = files.position(tokens.file, 0)});
    checkWaitingCopies(context);
    context.scopes.enterFile(tokens.file);
    auto script = std::make_unique<BodyChecker>(context, context.program.script, std::nullopt);
    for (const parse::NodeRange& statement : scriptStatements) {
        script->queue(statement);
    }
    checkFrom(context, std::move(script), std::nullopt);
    checkWaitingCopies(context);
    checkImplements(context);
    checkWhereWritten(context);
    checkUncalledDefinitions(context);
    // Those the uncalled bodies made.
    checkUncalledUnnamed(context);
    checkWrittenConditions(context);
    settleWindowCalls(context);
    runConstChecks(context);
    context.reportCopyMessages();
    return std::move(context.program);
}

} // namespace check
