#include "check/checker.h"

#include <algorithm>
#include <format>

namespace check {

using program::Op;
using program::Type;

/*
 * `a, (b, _) := t`: each name becomes a new variable holding its part, found by position, nested brackets taking a
 * part that is a tuple itself; `_` keeps nothing (docs/design/functions.md, names.md). When the value can't unpack,
 * the names are still defined, broken, so their later uses stay silent.
 */
void BodyChecker::unpack(std::uint32_t node) {
    statementReturns(false);
    const Operand value = pop();
    while (pop().kind != OperandKind::unpackStart) {
    }
    const std::uint32_t valueBegin = shape->subtreeBegin(node - 1);
    const std::vector<std::uint32_t> targets = subtreeRoots(shape->subtreeBegin(node) + 1, valueBegin);
    std::optional<program::InstructionId> whole;
    Type type = Type::nothing;
    if (value.kind != OperandKind::error && isValue(value)) {
        type = typeOf(value).value_or(Type::nothing);
        if (program::isBuilt(type) && context.program.types.isTuple(type)) {
            whole = materialize(value, type);
        } else {
            context.report(
                diagnostics::Kind::mismatchedTypes, value.span,
                std::format("only a tuple unpacks into several names, but this is {}", describeOperand(value)));
        }
    }
    unpackInto(targets, whole, type, std::string(context.textOf(value.span)));
}

// The targets take the tuple's parts in order; `written` is how the tuple is written, for messages: `pair[1]`.
void BodyChecker::unpackInto(const std::vector<std::uint32_t>& targets, std::optional<program::InstructionId> whole,
                             Type type, const std::string& written) {
    if (whole) {
        const std::size_t count = context.program.types.shape(type).parts.size();
        if (count != targets.size()) {
            context.report(diagnostics::Kind::wrongPartCount, spanOfTargets(targets),
                           std::format("`{}` has {} parts, so it unpacks into {} names, not {}", written, count, count,
                                       targets.size()));
            whole = std::nullopt;
        }
    }
    for (std::uint32_t index = 0; index < targets.size(); ++index) {
        const std::uint32_t target = targets[index];
        const parse::NodeKind kind = context.node(target).kind;
        if (kind == parse::NodeKind::ignoredPart) {
            continue;
        }
        std::optional<program::InstructionId> part;
        Type partType = Type::nothing;
        if (whole) {
            partType = context.program.types.shape(type).parts[index];
            part = emit({.op = Op::tuplePart, .type = partType, .first = whole->value, .second = index});
        }
        if (kind == parse::NodeKind::bindingName) {
            definePart(target, part, partType);
            continue;
        }
        const std::string partWritten = std::format("{}[{}]", written, index);
        if (part && !(program::isBuilt(partType) && context.program.types.isTuple(partType))) {
            const base::Span groupSpan = spanOfTargets({target});
            context.report(diagnostics::Kind::mismatchedTypes, groupSpan,
                           std::format("only a tuple unpacks into `{}`, but `{}` is {}", context.textOf(groupSpan),
                                       partWritten, describe(partType)));
            part = std::nullopt;
        }
        unpackInto(subtreeRoots(shape->subtreeBegin(target) + 1, target), part, partType, partWritten);
    }
}

// A name taking its part; with no part, because the unpacking failed, the name is defined broken.
void BodyChecker::definePart(std::uint32_t node, std::optional<program::InstructionId> part, Type type) {
    const base::NameId name = context.nameAt(node);
    const base::Span span = context.nodeSpan(node);
    if (!mayDefine(name, span, nullptr)) {
        return;
    }
    if (!part) {
        newLocal(name, Type::nothing, span.start, LocalRole::broken);
        return;
    }
    const program::LocalId local = newLocal(name, type, span.start, LocalRole::variable);
    emit({.op = Op::writeLocal, .first = local.value, .second = part->value});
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
