// `b.values()`, a tuple without its names (the user's rule, docs/design/tuples.md). Names are only in the type, so
// nothing runs for it: one holding a list is looked at where it lies, as what a function gives back is.

#include "check/checker.h"

namespace check {

using program::Op;
using program::Type;

// The type with no tuple's names, all the way in, through tuples and lists. A struct is a type of its own, its fields'
// names with it. Costs one step a level of the type.
Type Context::withoutNames(Type type) {
    const bool isList = program.types.isList(type);
    if (!isList && !program.types.isTuple(type)) {
        return type;
    }
    // A copy: interning may move the shapes.
    program::BuiltType shape = program.types.shape(type);
    if (isList) {
        shape.element = withoutNames(shape.element);
    } else {
        shape.names.clear();
        for (Type& part : shape.parts) {
            part = withoutNames(part);
        }
    }
    return program.types.intern(std::move(shape));
}

// `b.values`, on a tuple alone, and only where none of its parts has that name.
std::optional<Operand> BodyChecker::valuesNamed(std::uint32_t node, const Operand& tuple) {
    if (context.names.text(context.nameAt(node)) != "values") {
        return std::nullopt;
    }
    return Operand{.kind = OperandKind::listMethod,
                   .span = context.nodeSpan(node),
                   .id = static_cast<std::uint32_t>(ListMethod::values),
                   .writtenParts = {tuple}};
}

// The same for a tuple still written, whose numbers stay written, so each still takes the type beside it.
void BodyChecker::dropNames(Operand& written) {
    if (!context.program.types.isTuple(written.type) && !context.program.types.isList(written.type)) {
        return;
    }
    written.type = context.withoutNames(written.type);
    for (Operand& part : written.writtenParts) {
        dropNames(part);
    }
}

Operand BodyChecker::callValues(const Operand& callee, const std::vector<Operand>& arguments, base::Span span) {
    if (const std::expected<void, ErrorCause> fine = unnamedArguments("values", callee, arguments, 0); !fine) {
        return Operand::broken(fine.error());
    }
    Operand tuple = callee.writtenParts.front();
    if (const std::optional<ErrorCause> told = settleWhole(tuple)) {
        return Operand::broken(*told, span);
    }
    if (tuple.kind == OperandKind::writtenTuple) {
        dropNames(tuple);
        tuple.span = span;
        return tuple;
    }
    const Type type = context.withoutNames(tuple.type);
    if (!holdsList(tuple)) {
        // A copy as `.copy()`'s, so that it is no longer the place it was read from.
        const program::InstructionId read = materialize(tuple, tuple.type);
        return valueOperand(emit({.op = Op::copyList, .type = type, .first = read.value, .at = span.start}), type,
                            span);
    }
    if (!placeOfList(tuple) && !elementPlace(tuple)) {
        // New, and nothing else's: handed on as it is, what made it now saying the type a print goes by.
        const program::InstructionId made = materialize(tuple, tuple.type);
        body().instructions[made].type = type;
        return valueOperand(made, type, span);
    }
    return lookAtValues(tuple, type, span);
}

// The tuple where it lies, a local of the type without names.
Operand BodyChecker::lookAtValues(const Operand& tuple, Type type, base::Span span) {
    std::vector<Operand> passed = {tuple};
    const std::vector<ListPlace> given = {{.variable = 0}};
    keepForResult(given, false, {tuple.type}, passed);
    const Operand place = whereItLies(passed.front());
    const std::uint32_t local = addLocal({}, type, LocalRole::look).value;
    body().locals[program::LocalId{.value = local}].isLook = true;
    emit({.op = Op::lookAtPart,
          .first = local,
          .second = place.placeLocal.value_or(place.id),
          .third = addPath(place.placePath)});
    const Operand look = givenAt(local, given, false, passed, span);
    givenLooks.at(local).isValues = true;
    return look;
}

} // namespace check
