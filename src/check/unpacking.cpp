#include "check/checker.h"

#include <algorithm>
#include <format>

namespace check {

using program::Op;
using program::Type;

/*
 * `a, (b, _) := t`: each name becomes a new variable holding its part, found by position, nested brackets taking a
 * part that is a tuple itself; `_` keeps nothing (docs/design/tuples.md, names.md). When the value can't unpack,
 * the names are still defined, broken, so their later uses stay silent.
 */
void BodyChecker::unpack(std::uint32_t node) {
    statementReturns(false);
    const UnpackedLine line = takeUnpackedLine(node);
    if (line.bare) {
        unpackValues(line);
        return;
    }
    const Operand& value = line.values.front();
    const UnpackedPart whole = tupleToUnpack(value);
    unpackInto(line.targets, whole, whole ? value.type : Type::nothing, std::string(context.textOf(value.span)));
}

// The line's names, and its one value or its values after a `valuesStart`; their operands are popped.
BodyChecker::UnpackedLine BodyChecker::takeUnpackedLine(std::uint32_t node) {
    const std::vector<std::uint32_t> roots = subtreeRoots(shape->subtreeBegin(node) + 1, node);
    const auto marker = std::ranges::find_if(
        roots, [this](std::uint32_t root) { return context.node(root).kind == parse::NodeKind::valuesStart; });
    const bool bare = marker != roots.end();
    UnpackedLine line = {.targets = std::vector<std::uint32_t>(roots.begin(), bare ? marker : std::prev(roots.end())),
                         .values = {},
                         .bare = bare};
    line.values.resize(bare ? static_cast<std::size_t>(std::distance(std::next(marker), roots.end())) : 1);
    for (auto value = line.values.rbegin(); value != line.values.rend(); ++value) {
        *value = pop();
    }
    while (pop().kind != OperandKind::unpackStart) {
    }
    return line;
}

// What a message calls what the line gives values to.
std::string_view BodyChecker::targetsWord(const std::vector<std::uint32_t>& targets) const {
    const bool anyPlace = std::ranges::any_of(
        targets, [this](std::uint32_t target) { return context.node(target).kind == parse::NodeKind::targetPlace; });
    return anyPlace ? "places" : "names";
}

// Values without brackets: one for each name, else reported.
std::expected<void, diagnostics::Reported> BodyChecker::sameCount(const UnpackedLine& line) {
    if (line.values.size() == line.targets.size()) {
        return {};
    }
    return std::unexpected(context.reportError(diagnostics::Kind::wrongPartCount, spanOfTargets(line.targets),
                                               std::format("there are {} {} but {} values", line.targets.size(),
                                                           targetsWord(line.targets), line.values.size())));
}

// A tuple's parts, one for each name, else reported; `written` is how the tuple is written: `pair[1]`.
std::expected<void, diagnostics::Reported> BodyChecker::partsFit(const std::vector<std::uint32_t>& targets, Type type,
                                                                 const std::string& written) {
    const std::size_t count = context.program.types.shape(type).parts.size();
    if (count == targets.size()) {
        return {};
    }
    return std::unexpected(
        context.reportError(diagnostics::Kind::wrongPartCount, spanOfTargets(targets),
                            std::format("`{}` has {} parts, so it unpacks into {} {}, not {}", written, count, count,
                                        targetsWord(targets), targets.size())));
}

// The value as a tuple to take parts from; anything else is reported, unless already.
BodyChecker::UnpackedPart BodyChecker::tupleToUnpack(const Operand& value) {
    if (const std::expected<void, ErrorCause> fine = isValue(value); !fine) {
        return std::unexpected(fine.error());
    }
    const Type type = typeOf(value).value_or(Type::nothing);
    if (program::isBuilt(type) && context.program.types.isTuple(type)) {
        return wholeToUnpack(value, type);
    }
    return std::unexpected(context.reportError(
        diagnostics::Kind::mismatchedTypes, value.span,
        std::format("only a tuple unpacks into several names, but this is {}", describeOperand(value))));
}

// The tuple itself, moved out of its variable if it holds a list, as its parts go to new names.
BodyChecker::UnpackedPart BodyChecker::wholeToUnpack(Operand value, Type type) {
    if (const std::optional<ErrorCause> told = mayOwn(value, "", std::nullopt)) {
        return std::unexpected(*told);
    }
    return own(value, type, MovedInto::unpacking);
}

// `x, v := 0.0, 1.0`: each name takes its value as `x := 0.0` would; brackets take a tuple (the user's rule).
void BodyChecker::unpackValues(const UnpackedLine& line) {
    const std::expected<void, diagnostics::Reported> counted = sameCount(line);
    // Those whose names come later are still to be read, the next one last: `a, b := grid, grid[0]` is told.
    if (counted) {
        operands.insert(operands.end(), line.values.rbegin(), line.values.rend());
    }
    for (std::size_t index = 0; index < line.targets.size(); ++index) {
        const std::uint32_t target = line.targets[index];
        if (!counted) {
            unpackTarget(target, std::unexpected(counted.error()), Type::nothing, "");
            continue;
        }
        operands.pop_back();
        const Operand& value = line.values[index];
        if (context.node(target).kind == parse::NodeKind::bindingName) {
            const Operand binding = {.kind = OperandKind::binding,
                                     .span = context.nodeSpan(target),
                                     .id = context.nameAt(target).value,
                                     .second = static_cast<std::uint32_t>(body().instructions.size())};
            define(binding, value, std::nullopt);
            continue;
        }
        const std::expected<void, ErrorCause> fine = isValue(value);
        const Type type = fine ? defaultType(value) : Type::nothing;
        const UnpackedPart part = fine ? wholeToUnpack(value, type) : std::unexpected(fine.error());
        unpackTarget(target, part, type, std::string(context.textOf(value.span)));
    }
}

// The targets take the tuple's parts in order; `written` is how the tuple is written, for messages: `pair[1]`.
void BodyChecker::unpackInto(const std::vector<std::uint32_t>& targets, UnpackedPart whole, Type type,
                             const std::string& written) {
    if (whole) {
        if (const std::expected<void, diagnostics::Reported> fit = partsFit(targets, type, written); !fit) {
            whole = std::unexpected(fit.error());
        }
    }
    for (std::uint32_t index = 0; index < targets.size(); ++index) {
        // `_` keeps nothing.
        if (context.node(targets[index]).kind == parse::NodeKind::ignoredPart) {
            continue;
        }
        UnpackedPart part = whole;
        Type partType = Type::nothing;
        if (whole) {
            partType = context.program.types.shape(type).parts[index];
            part = emit({.op = Op::tuplePart, .type = partType, .first = whole->value, .second = index});
        }
        unpackTarget(targets[index], part, partType, std::format("{}[{}]", written, index));
    }
}

// One target takes its part: a name is defined, `_` keeps nothing, brackets unpack a part that is a tuple. With no
// part, because the unpacking failed, its names are defined broken.
void BodyChecker::unpackTarget(std::uint32_t target, UnpackedPart part, Type type, const std::string& written) {
    const parse::NodeKind kind = context.node(target).kind;
    if (kind == parse::NodeKind::ignoredPart) {
        return;
    }
    if (kind == parse::NodeKind::bindingName) {
        definePart(target, part, type);
        return;
    }
    if (part && !(program::isBuilt(type) && context.program.types.isTuple(type))) {
        const base::Span groupSpan = spanOfTargets({target});
        part = std::unexpected(context.reportError(diagnostics::Kind::mismatchedTypes, groupSpan,
                                                   std::format("only a tuple unpacks into `{}`, but `{}` is {}",
                                                               context.textOf(groupSpan), written, describe(type))));
    }
    unpackInto(subtreeRoots(shape->subtreeBegin(target) + 1, target), part, type, written);
}

// A name taking its part; with no part, because the unpacking failed, the name is defined broken.
void BodyChecker::definePart(std::uint32_t node, UnpackedPart part, Type type) {
    const base::NameId name = context.nameAt(node);
    const base::Span span = context.nodeSpan(node);
    if (!mayDefine(name, span, nullptr)) {
        return;
    }
    if (!part) {
        newBrokenLocal(name, Type::nothing, span.start, part.error());
        return;
    }
    const program::InstructionId stored =
        own(valueOperand(*part, type, span), type, MovedInto::definition, std::string(context.names.text(name)));
    const program::LocalId local = newLocal(name, type, span.start, LocalRole::variable);
    emit({.op = Op::writeLocal, .first = local.value, .second = stored.value});
    if (context.program.types.holdsList(type)) {
        noteListMade({.local = local.value}, span);
    }
}

// The roots of the subtrees lying one after another from `first` up to `end`, in order.
std::vector<std::uint32_t> BodyChecker::subtreeRoots(std::uint32_t first, std::uint32_t end) const {
    std::vector<std::uint32_t> roots;
    for (std::uint32_t next = end; next > first;) {
        roots.push_back(next - 1);
        next = shape->subtreeBegin(next - 1);
    }
    std::ranges::reverse(roots);
    return roots;
}

// From the first target's first token to the last's last: `b, c` or `(b, c)`.
base::Span BodyChecker::spanOfTargets(const std::vector<std::uint32_t>& targets) const {
    return joined(context.nodeSpan(shape->subtreeBegin(targets.front())), context.nodeSpan(targets.back()));
}

} // namespace check
