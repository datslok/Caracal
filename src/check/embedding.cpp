#include "check/checker.h"
#include "check/suggest.h"

#include <algorithm>
#include <format>
#include <vector>

// Embedding (docs/design/embedding.md): a field written `use motion: Body` lends its struct what `b.motion.x` reaches,
// read as `b.x` when the struct has no `x` of its own. Finding a name looks through the parts, then their parts, so
// its cost grows with the parts a struct holds, never with the program.

namespace check {

using program::Type;

namespace {

// "`position` is lent by both `motion` and `shape`"
std::string lentBy(std::string_view name, const std::vector<std::string_view>& parts) {
    return std::format("`{}` is lent by {}{}", name, parts.size() == 2 ? "both " : "", listed(parts));
}

} // namespace

// "`a`, `b` or `c`"
std::string eitherOf(const std::vector<std::string>& choices) {
    std::vector<std::string> quoted;
    for (const std::string& choice : choices) {
        quoted.push_back(std::format("`{}`", choice));
    }
    return listedOr(quoted);
}

// The same, each quoted already: "`a`, `b` or inside `c`".
std::string listedOr(const std::vector<std::string>& choices) {
    std::string text;
    for (std::size_t index = 0; index < choices.size(); ++index) {
        const char* before = index == 0 ? "" : index + 1 == choices.size() ? " or " : ", ";
        text += before + choices[index];
    }
    return text;
}

// The struct's `use` fields that reach the name, in file order: more than one, and it is reached only through each.
std::vector<std::uint32_t> BodyChecker::partsLending(Type type, base::NameId name) const {
    std::vector<std::uint32_t> lenders;
    const std::vector<Type>& parts = context.program.types.shape(type).parts;
    for (const std::uint32_t part : structInfo(type).lends) {
        if (reaches(parts[part], name)) {
            lenders.push_back(part);
        }
    }
    return lenders;
}

// Whether `x.name` means something for a struct of this type: its own field or method, or a part's.
bool BodyChecker::reaches(Type type, base::NameId name) const {
    if (!context.program.types.isStruct(type)) {
        return false;
    }
    if (std::ranges::contains(context.program.types.shape(type).names, name) || methodNamed(type, name)) {
        return true;
    }
    return !partsLending(type, name).empty();
}

// The struct whose own field or method `x.name` is: this one, or the part's that lends it. Itself when nothing reaches
// it, or two parts lend it, so the caller finds it missing.
Type BodyChecker::holderOf(Type type, base::NameId name) const {
    if (!context.program.types.isStruct(type) || std::ranges::contains(context.program.types.shape(type).names, name) ||
        methodNamed(type, name)) {
        return type;
    }
    const std::vector<std::uint32_t> lenders = partsLending(type, name);
    return lenders.size() == 1 ? holderOf(context.program.types.shape(type).parts[lenders.front()], name) : type;
}

std::vector<std::string_view> BodyChecker::lenderNames(Type type, const std::vector<std::uint32_t>& lenders) const {
    std::vector<std::string_view> parts;
    for (const std::uint32_t part : lenders) {
        parts.push_back(context.names.text(context.program.types.shape(type).names[part]));
    }
    return parts;
}

// An interface asks for a name two parts lend: the struct doesn't fit, as `b.position` alone is an error.
bool BodyChecker::lentByTwo(Type type, const FunctionInfo& asked, Fit& fit) const {
    if (!context.program.types.isStruct(type)) {
        return false;
    }
    const std::vector<std::uint32_t> lenders = partsLending(type, asked.name);
    if (lenders.size() < 2) {
        return false;
    }
    fit.misfits.push_back(
        {.asked = &asked, .why = "its " + lentBy(context.names.text(asked.name), lenderNames(type, lenders))});
    return true;
}

// Every name the struct's parts lend, for a misspelt one's closest: their methods too, when one may be meant.
void BodyChecker::addLentNames(Type type, std::vector<std::string_view>& names, bool methodsToo) const {
    const program::BuiltType& shape = context.program.types.shape(type);
    for (const std::uint32_t part : structInfo(type).lends) {
        const Type held = shape.parts[part];
        if (!context.program.types.isStruct(held)) {
            continue;
        }
        for (const base::NameId name : context.program.types.shape(held).names) {
            names.push_back(context.names.text(name));
        }
        for (const std::uint32_t method : methodsToo ? structInfo(held).methods : std::vector<std::uint32_t>{}) {
            names.push_back(context.names.text(context.functions[method].name));
        }
        addLentNames(held, names, methodsToo);
    }
}

// The names a method uses on `self`, and those its struct's methods it calls there use in turn: each method looked at
// once, so the cost grows with the struct's methods.
void BodyChecker::addUsedOnSelf(std::uint32_t method, std::vector<base::NameId>& used,
                                std::vector<std::uint32_t>& seen) const {
    if (std::ranges::contains(seen, method)) {
        return;
    }
    seen.push_back(method);
    const FunctionInfo& info = context.functions[method];
    const base::NameId self = info.parameterNames.front();
    for (auto node = static_cast<std::uint32_t>(info.nodes.begin) + 1; node < info.nodes.end; ++node) {
        if (context.node(node).kind != parse::NodeKind::dotName ||
            context.node(node - 1).kind != parse::NodeKind::name || context.nameAt(node - 1) != self) {
            continue;
        }
        const base::NameId name = context.nameAt(node);
        if (!std::ranges::contains(used, name)) {
            used.push_back(name);
        }
        if (const std::optional<std::uint32_t> called = methodNamed(*info.methodOf, name)) {
            addUsedOnSelf(*called, used, seen);
        }
    }
}

// `b.run()`, lent by `motion`, where Body's `run` uses a `step` that Ball hides with its own: `run` keeps Body's, so
// what looks like overriding isn't (the user's rule). Warned at each such call.
void BodyChecker::warnHiddenFromLent(const Operand& whole, std::uint32_t part, base::NameId wanted,
                                     base::Span nameSpan) {
    const program::BuiltType& shape = context.program.types.shape(whole.type);
    const Type holder = holderOf(shape.parts[part], wanted);
    const std::optional<std::uint32_t> method = methodNamed(holder, wanted);
    if (!method) {
        return;
    }
    std::vector<base::NameId> used;
    std::vector<std::uint32_t> seen;
    addUsedOnSelf(*method, used, seen);
    std::vector<std::string_view> hidden;
    for (const base::NameId name : used) {
        if (std::ranges::contains(shape.names, name) || methodNamed(whole.type, name)) {
            hidden.push_back(context.names.text(name));
        }
    }
    if (hidden.empty()) {
        return;
    }
    const std::string_view inner = context.names.text(context.program.types.shape(holder).structName);
    const std::string_view outer = context.names.text(shape.structName);
    context.report(diagnostics::Kind::hiddenFromLent, nameSpan,
                   std::format("`{}`'s `{}` uses {}, which {} `{}`'s own, not `{}`'s", inner,
                               context.names.text(wanted), listed(hidden), hidden.size() == 1 ? "is" : "are", inner,
                               outer),
                   {{.text = std::format("write `{}.{}.{}` to show `{}`'s own is meant", context.textOf(whole.span),
                                         context.names.text(shape.names[part]), context.names.text(wanted), inner)}});
}

// `b.position` when `motion` and `shape` both lend one: each is written through its part.
diagnostics::Reported BodyChecker::reportLentByTwo(const Operand& whole, const std::vector<std::uint32_t>& lenders,
                                                   std::uint32_t node) {
    const std::string_view wanted = context.names.text(context.nameAt(node));
    const std::string_view written = context.textOf(whole.span);
    const std::vector<std::string_view> parts = lenderNames(whole.type, lenders);
    std::vector<std::string> throughEach;
    for (const std::string_view part : parts) {
        throughEach.push_back(std::format("{}.{}.{}", written, part, wanted));
    }
    return context.reportError(diagnostics::Kind::lentByTwo, context.nodeSpan(node), lentBy(wanted, parts),
                               {{.text = "write it through its part: " + eitherOf(throughEach)}});
}

/*
 * `Ball(position = p, radius = r)`: the lent fields named are handed to their part, built as `Body(position = p)`
 * would be, so its left-out fields take its defaults and its own parts lend in turn (the user's rule). The values were
 * worked out in the order written; the part takes the place of its first. The cause, when a mistake was told.
 */
std::expected<std::vector<Operand>, ErrorCause> BodyChecker::withLentFieldsBuilt(const FunctionInfo& called,
                                                                                 const Operand& callee,
                                                                                 const std::vector<Operand>& written,
                                                                                 base::Span callSpan) {
    const Type type = *called.builds;
    // Copied: building a part may make new types, moving the shapes.
    const std::vector<base::NameId> names = context.program.types.shape(type).names;
    const std::vector<Type> fieldTypes = context.program.types.shape(type).parts;
    std::vector<std::vector<Operand>> forPart(names.size());
    std::vector<std::size_t> partPlace(names.size());
    std::vector<Operand> arguments;
    std::optional<ErrorCause> unknown;
    for (std::size_t index = 0; index < written.size(); ++index) {
        const Operand& argument = written[index];
        const bool lent = argument.argumentName && !std::ranges::contains(names, *argument.argumentName);
        const std::vector<std::uint32_t> lenders =
            lent ? partsLending(type, *argument.argumentName) : std::vector<std::uint32_t>{};
        if (lent && lenders.empty()) {
            const diagnostics::Reported told = reportNoFieldNorLent(type, argument);
            unknown = unknown.value_or(told);
            continue;
        }
        if (lenders.empty()) {
            arguments.push_back(argument);
            arguments.back().argumentPlace = index;
            continue;
        }
        if (lenders.size() > 1) {
            return std::unexpected(reportLentByTwoBuilt(type, lenders, argument));
        }
        if (forPart[lenders.front()].empty()) {
            partPlace[lenders.front()] = arguments.size();
            arguments.push_back({});
        }
        forPart[lenders.front()].push_back(argument);
    }
    if (unknown) {
        return std::unexpected(*unknown);
    }
    for (std::uint32_t part = 0; part < names.size(); ++part) {
        if (forPart[part].empty()) {
            continue;
        }
        if (givenWhole(written, part, names[part])) {
            const Operand& first = forPart[part].front();
            return std::unexpected(context.reportError(diagnostics::Kind::givenTwice, first.argumentNameSpan,
                                                       std::format("`{}` is given twice: `{}` holds it too",
                                                                   context.names.text(*first.argumentName),
                                                                   context.names.text(names[part]))));
        }
        Operand built = buildPart(called, fieldTypes[part], forPart[part], callee.span, callSpan);
        if (built.kind == OperandKind::error) {
            return std::unexpected(causeOf(built));
        }
        built.argumentName = names[part];
        built.argumentNameSpan = forPart[part].front().argumentNameSpan;
        arguments[partPlace[part]] = built;
    }
    return arguments;
}

// Whether the call gives the part itself, by position or by its name.
bool BodyChecker::givenWhole(const std::vector<Operand>& written, std::uint32_t part, base::NameId name) const {
    const bool byPosition = part < written.size() && !written[part].argumentName;
    return byPosition || std::ranges::contains(written, std::optional(name), &Operand::argumentName);
}

// A part built from its lent fields: one with the struct's blank, `use limits: Pair[T]`, takes its kind from them. A
// lent field left out is told at the struct's name, `Ball`, where the call is written.
Operand BodyChecker::buildPart(const FunctionInfo& called, Type part, const std::vector<Operand>& fields,
                               base::Span calleeSpan, base::Span callSpan) {
    const Operand builder =
        context.holdsBlank(called, part)
            ? Operand{.kind = OperandKind::structWithBlanks,
                      .span = calleeSpan,
                      .id = context.program.types.shape(part).definition}
            : Operand{.kind = OperandKind::function, .span = calleeSpan, .id = context.structDefinition(part)};
    Operand built = callFunction(builder, fields, callSpan);
    built.span = fields.front().span;
    return built;
}

// `Ball(positon = 1)`: neither a field nor lent; the closest of both is offered.
diagnostics::Reported BodyChecker::reportNoFieldNorLent(Type type, const Operand& argument) {
    const std::string_view typed = context.names.text(*argument.argumentName);
    std::vector<std::string_view> candidates;
    for (const base::NameId name : context.program.types.shape(type).names) {
        candidates.push_back(context.names.text(name));
    }
    addLentNames(type, candidates, false);
    std::vector<diagnostics::Help> help;
    if (const std::optional<std::size_t> closest = closestName(typed, candidates)) {
        help.push_back({.text = std::format("did you mean `{}`?", candidates[*closest]),
                        .fix = diagnostics::Fix{.edits = {{.span = argument.argumentNameSpan,
                                                           .text = std::string(candidates[*closest])}}}});
    }
    return context.reportError(diagnostics::Kind::unknownParameter, argument.argumentNameSpan,
                               std::format("`{}` has no field `{}`, nor does a part lend one",
                                           context.names.text(context.program.types.shape(type).structName), typed),
                               std::move(help));
}

// `Ball(position = 1)` when `motion` and `shape` both lend `position`: it is given through its part.
diagnostics::Reported BodyChecker::reportLentByTwoBuilt(Type type, const std::vector<std::uint32_t>& lenders,
                                                        const Operand& argument) {
    const std::string_view wanted = context.names.text(*argument.argumentName);
    const std::vector<std::string_view> parts = lenderNames(type, lenders);
    std::vector<std::string> throughEach;
    for (std::size_t index = 0; index < parts.size(); ++index) {
        const Type held = context.program.types.shape(type).parts[lenders[index]];
        throughEach.push_back(std::format("{} = {}({} = ...)", parts[index],
                                          context.names.text(context.program.types.shape(held).structName), wanted));
    }
    return context.reportError(diagnostics::Kind::lentByTwo, argument.argumentNameSpan, lentBy(wanted, parts),
                               {{.text = "give it through its part: " + eitherOf(throughEach)}});
}

} // namespace check
