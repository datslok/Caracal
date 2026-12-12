// Lists so far (docs/design/lists.md): written with their elements, read by position, `last` and `len`. Their other
// uses wait for later steps of ROADMAP.md and say so.

#include "check/checker.h"

#include <format>
#include <optional>

namespace check {

using program::BuiltKind;
using program::Op;
using program::Type;

namespace {

// Why a list can't hold values of this type yet; none for numbers and bools.
std::optional<std::string> notListedYet(const program::TypeTable& types, Type type) {
    if (program::isNumber(type) || type == Type::boolean || !program::isBuilt(type)) {
        return std::nullopt;
    }
    switch (types.shape(type).kind) {
    case BuiltKind::list:
        return "a list of lists isn't built yet";
    case BuiltKind::tuple:
        return "a list of tuples isn't built yet";
    case BuiltKind::structure:
        return "a list of structs isn't built yet";
    case BuiltKind::interval:
        return "a list of intervals isn't built yet";
    case BuiltKind::range:
        return "a list of ranges isn't built yet";
    case BuiltKind::function:
    case BuiltKind::signature:
        return "a list of functions isn't built yet";
    case BuiltKind::nothing:
        break;
    }
    return "a list of these isn't built yet";
}

} // namespace

// `[1, 2.5]`: the elements share one type, as the sides of a sum do, a written number taking the others'.
Operand BodyChecker::list(base::Span closeSpan) {
    std::vector<Operand> elements;
    while (operands.back().kind != OperandKind::listStart) {
        elements.insert(elements.begin(), asValue(pop()));
    }
    const base::Span span = joined(pop().span, closeSpan);
    if (elements.empty()) {
        return Operand::broken(
            context.reportError(diagnostics::Kind::notBuiltYet, span,
                                "an empty list isn't built yet; give it its elements, as in `[0.0]`"),
            span);
    }
    // Each element is checked, so each mistake is told; the first one's cause is the list's.
    std::optional<ErrorCause> broken;
    for (const Operand& element : elements) {
        if (element.kind == OperandKind::error) {
            broken = broken.value_or(causeOf(element));
        } else if (const std::expected<void, ErrorCause> value = isValue(element); !value) {
            broken = broken.value_or(value.error());
        } else if (const std::optional<std::string> why = notListedYet(context.program.types, defaultType(element))) {
            const ErrorCause told = context.reportError(diagnostics::Kind::notBuiltYet, element.span, *why);
            broken = broken.value_or(told);
        }
    }
    if (broken) {
        return Operand::broken(*broken, span);
    }
    std::vector<BlankArgument> shared;
    for (const Operand& element : elements) {
        shared.push_back({.parameter = 0,
                          .value = &element,
                          .type = defaultType(element),
                          .span = element.span,
                          .rule = BlankRule::meets});
    }
    const std::optional<Type> element = sharedType(shared);
    if (!element) {
        return Operand::broken(reportElementClash(elements), span);
    }
    std::vector<program::InstructionId> values;
    for (const Operand& part : elements) {
        values.push_back(widened(part, *element, part.span));
    }
    const auto first = static_cast<std::uint32_t>(context.program.arguments.size());
    context.program.arguments.insert(context.program.arguments.end(), values.begin(), values.end());
    const Type type = context.program.types.intern({.kind = BuiltKind::list, .element = *element});
    return valueOperand(emit({.op = Op::makeList,
                              .type = type,
                              .first = first,
                              .second = static_cast<std::uint32_t>(values.size()),
                              .at = span.start}),
                        type, span);
}

// Told at the first element that can't share the first one's type, nor give it its own.
diagnostics::Reported BodyChecker::reportElementClash(const std::vector<Operand>& elements) {
    const Operand& first = elements.front();
    const Operand* clashing = &elements.back();
    for (const Operand& element : elements) {
        const std::vector<BlankArgument> pair = {
            {.parameter = 0, .value = &first, .type = defaultType(first), .span = first.span, .rule = BlankRule::meets},
            {.parameter = 0,
             .value = &element,
             .type = defaultType(element),
             .span = element.span,
             .rule = BlankRule::meets}};
        if (!sharedType(pair)) {
            clashing = &element;
            break;
        }
    }
    return context.reportError(diagnostics::Kind::mismatchedTypes, clashing->span,
                               std::format("a list's elements share one type, but this is {} and the first {}",
                                           describeOperand(*clashing), describeOperand(first)));
}

// `xs[i]`: one position, a whole number of any type, checked against the length when the program runs.
Operand BodyChecker::listElement(const Operand& list, const std::vector<Operand>& inside, base::Position at,
                                 base::Span span) {
    if (inside.size() > 1) {
        return Operand::broken(context.reportError(diagnostics::Kind::notBuiltYet, inside[1].span,
                                                   "positions in two directions, as in `grid[i, j]`, aren't built yet"),
                               span);
    }
    const Operand& position = inside.front();
    if (position.kind == OperandKind::error) {
        return Operand::broken(causeOf(position), span);
    }
    if (const std::expected<void, ErrorCause> value = isValue(position); !value) {
        return Operand::broken(value.error(), span);
    }
    const bool whole = position.kind == OperandKind::wholeNumber || (!isConstant(position) && isWhole(position.type));
    if (!whole) {
        const bool decimal =
            position.kind == OperandKind::decimalNumber || (!isConstant(position) && isDecimal(position.type));
        std::vector<diagnostics::Help> help;
        if (decimal) {
            help.push_back({.text = "make it whole with `floor`, `round` or `trunc`"});
        }
        return Operand::broken(
            context.reportError(diagnostics::Kind::mismatchedTypes, position.span,
                                std::format("a position is a whole number, but this is {}", describeOperand(position)),
                                std::move(help)),
            span);
    }
    const program::InstructionId listValue = materialize(list, list.type);
    const program::InstructionId index = materialize(position, defaultType(position));
    const Type element = context.program.types.shape(list.type).element;
    return valueOperand(
        emit({.op = Op::listElement, .type = element, .first = listValue.value, .second = index.value, .at = at}),
        element, span);
}

// `xs[i] = v` or `xs[i] += v`: the element's read stands for it in `+=`; the list is a variable that may change.
void BodyChecker::assignElement(std::uint32_t node, const Operand& target, const Operand& value) {
    const program::Instruction read = body().instructions[program::InstructionId{.value = target.id}];
    const program::Instruction& list = body().instructions[program::InstructionId{.value = read.first}];
    Operand holder = {.kind = OperandKind::value, .span = target.span};
    if (list.op == Op::readLocal) {
        holder = {.kind = OperandKind::local, .span = target.span, .type = list.type, .id = list.first};
    }
    if (!changeableLocal(holder, false)) {
        return;
    }
    const std::optional<program::InstructionId> stored = assignedValue(node, target, value);
    if (!stored) {
        return;
    }
    emit({.op = Op::setListElement, .first = read.first, .second = read.second, .third = stored->value, .at = read.at});
}

// `last` inside `[ ]`: the length less one of what the innermost `[ ]` indexes, read where it is written.
Operand BodyChecker::lastPosition(base::Span span) {
    std::size_t start = operands.size();
    while (start > 0 && operands[start - 1].kind != OperandKind::indexStart) {
        --start;
    }
    if (start < 2) {
        throw std::logic_error("`last` outside an index's `[ ]` reached the checker");
    }
    const Operand& indexed = operands[start - 2];
    if (indexed.kind == OperandKind::error) {
        return Operand::broken(causeOf(indexed), span);
    }
    if (!typeOf(indexed) || !context.program.types.isList(indexed.type)) {
        return Operand::broken(context.reportError(diagnostics::Kind::mismatchedTypes, span,
                                                   std::format("`last` is a list's last position, but this indexes {}",
                                                               describeOperand(indexed))),
                               span);
    }
    const program::InstructionId length = listLength(indexed);
    const program::InstructionId one =
        emit({.op = Op::integer, .type = Type::i64, .first = context.program.integers.push(1).value});
    return valueOperand(
        emit({.op = Op::subtract, .type = Type::i64, .first = length.value, .second = one.value, .at = span.start}),
        Type::i64, span);
}

program::InstructionId BodyChecker::listLength(const Operand& list) {
    const program::InstructionId listValue = materialize(list, list.type);
    return emit({.op = Op::listLength, .type = Type::i64, .first = listValue.value});
}

// `len(xs)`, an i64.
Operand BodyChecker::callLength(const Operand& callee, const std::vector<Operand>& arguments, base::Span callSpan) {
    if (const std::expected<void, ErrorCause> fine = unnamedArguments("len", callee, arguments, 1); !fine) {
        return Operand::broken(fine.error());
    }
    const Operand& list = arguments.front();
    if (!typeOf(list) || !context.program.types.isList(list.type)) {
        return Operand::broken(
            context.reportError(diagnostics::Kind::mismatchedTypes, list.span,
                                std::format("`len` takes a list, but this is {}", describeOperand(list))));
    }
    return valueOperand(listLength(list), Type::i64, callSpan);
}

// A list met where only a fresh one or a look at a variable's is built so far: told, with what waits.
std::optional<ErrorCause> BodyChecker::listNotBuiltYet(const Operand& value, std::string_view what) {
    if (!typeOf(value) || !context.program.types.isList(value.type)) {
        return std::nullopt;
    }
    return context.reportError(diagnostics::Kind::notBuiltYet, value.span, std::format("{} isn't built yet", what));
}

} // namespace check
