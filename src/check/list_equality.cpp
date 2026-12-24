// `xs == ys` and `xs != ys`: one answer for two whole lists (the user's rule, docs/design/comparisons.md). A hidden
// function per pair of list types compared, so the code grows with those, not with the comparisons written.

#include "check/checker.h"

#include <format>

namespace check {

using program::Op;
using program::Type;

namespace {

bool isNumberOrBool(Type type) {
    return program::isNumber(type) || type == Type::boolean;
}

} // namespace

// Whether `type` holds the written number's true value, so that comparing it as one changes no answer; a decimal as an
// f32's own reading of it (docs/design/comparisons.md).
bool BodyChecker::holdsNumber(Type type, const Operand& number) {
    if (program::isWhole(type)) {
        return number.kind == OperandKind::wholeNumber && !wholeAgainstWritten(Op::equal, type, number).answer;
    }
    return program::isDecimal(type) && !(type == Type::f32 && number.tooLargeForF32) &&
           !decimalAgainstWritten(Op::equal, type, number).answer;
}

// The list type a side is compared as: its own, but a written list's is the other side's where that holds each of its
// numbers, as one written number beside a value takes its type; `[]` always takes it.
Type BodyChecker::comparedListType(const Operand& side, Type other) {
    const program::TypeTable& types = context.program.types;
    if (side.kind != OperandKind::writtenList || !types.isList(other)) {
        return side.type;
    }
    const Type element = types.shape(other).element;
    const bool holdsAll = std::ranges::all_of(
        side.writtenParts, [&](const Operand& part) { return isConstant(part) && holdsNumber(element, part); });
    return holdsAll ? other : side.type;
}

Operand BodyChecker::listComparison(lex::TokenKind op, base::Span opSpan, Operand left, Operand right) {
    const base::Span span = joined(left.span, right.span);
    for (Operand* side : {&left, &right}) {
        // `[]` has no type alone; the other side is a list, whose type it takes.
        const bool isEmpty = isEmptyList(*side) && side->writtenParts.empty();
        if (const std::expected<void, ErrorCause> value = isEmpty ? std::expected<void, ErrorCause>{} : isValue(*side);
            !value) {
            return Operand::broken(value.error(), span);
        }
        if (const std::optional<ErrorCause> told = mayLook(*side, std::nullopt, false)) {
            return Operand::broken(*told, span);
        }
    }
    const program::TypeTable& types = context.program.types;
    const Type leftType = comparedListType(left, right.type);
    const Type rightType = comparedListType(right, leftType);
    const auto cantMix = [&](std::vector<diagnostics::Help> help) {
        return Operand::broken(context.reportError(diagnostics::Kind::mismatchedTypes, opSpan,
                                                   std::format("`{}` can't mix {} and {}", context.textOf(opSpan),
                                                               describeOperand(left), describeOperand(right)),
                                                   std::move(help)),
                               span);
    };
    if (!types.isList(leftType) || !types.isList(rightType)) {
        const bool besideNumber =
            isConstant(left) || isConstant(right) || program::isNumber(leftType) || program::isNumber(rightType);
        return besideNumber ? cantMix({{.text = "a list is not a number; compare one element, as in `xs[0] == 1`"}})
                            : cantMix({});
    }
    const Type leftElement = types.shape(leftType).element;
    const Type rightElement = types.shape(rightType).element;
    if (!isNumberOrBool(leftElement) || !isNumberOrBool(rightElement)) {
        return Operand::broken(context.reportError(diagnostics::Kind::notBuiltYet, span,
                                                   "comparing lists of anything but numbers and bools isn't built yet"),
                               span);
    }
    if (program::isNumber(leftElement) != program::isNumber(rightElement)) {
        return cantMix({});
    }
    const program::InstructionId leftValue = materialize(left, leftType);
    const program::InstructionId rightValue = materialize(right, rightType);
    const program::FunctionId compares = listEquality(leftType, rightType, opSpan);
    const auto firstArgument = static_cast<std::uint32_t>(context.program.arguments.size());
    context.program.arguments.insert(context.program.arguments.end(), {leftValue, rightValue});
    program::InstructionId answer = emit(
        {.op = Op::call, .type = Type::boolean, .first = compares.value, .second = firstArgument, .at = opSpan.start});
    if (op == lex::TokenKind::notEqual) {
        answer = emit({.op = Op::logicalNot, .type = Type::boolean, .first = answer.value});
    }
    Operand compared = valueOperand(answer, Type::boolean, span);
    compared.chains = true;
    // A chain goes on from the side itself: a written list then meets the next one as written, and a call changing a
    // variable's before it is compared again is told.
    compared.chainType = right.type;
    compared.chainKind = right.kind;
    compared.chainSpan = right.span;
    compared.chainParts = {std::move(right)};
    return compared;
}

// The side a chain of lists goes on from; none for a chain of anything else.
Operand* BodyChecker::chainedList(Operand& chain) {
    const bool isList = chain.chainKind == OperandKind::writtenList || context.program.types.isList(chain.chainType);
    return isList && !chain.chainParts.empty() ? &chain.chainParts.front() : nullptr;
}

// The function comparing two such lists, made where they are first compared. A body emitting nothing for the program
// calls none.
program::FunctionId BodyChecker::listEquality(Type left, Type right, base::Span at) {
    if (scratch || uncalledBody) {
        return {};
    }
    const auto [found, isNew] = context.listEqualities.try_emplace({left, right});
    if (!isNew) {
        return found->second;
    }
    const program::FunctionId made = context.program.functions.push(
        {.written = "==", .at = at.start, .returnType = Type::boolean, .parameterCount = 2});
    found->second = made;
    BodyChecker(context, made, std::nullopt).compareElements(left, right, at);
    return made;
}

// The whole body: false for another length or at the first pair that differs, else true.
void BodyChecker::compareElements(Type left, Type right, base::Span at) {
    const auto parameter = [&](Type type) {
        const program::LocalId local = addLocal({}, type, LocalRole::parameter);
        return Operand{.kind = OperandKind::local, .span = at, .type = type, .id = local.value};
    };
    const auto whole = [&](std::int64_t number) {
        return emit({.op = Op::integer, .type = Type::i64, .first = context.program.integers.push(number).value});
    };
    const auto giveBack = [&](bool answer) {
        emit({.op = Op::returnValue, .type = Type::boolean, .first = boolOperand(answer, at).id});
    };
    const auto falseIf = [&](program::InstructionId differs) {
        emit({.op = Op::ifStart, .first = differs.value});
        giveBack(false);
        emit({.op = Op::ifEnd});
    };
    const Operand leftList = parameter(left);
    const Operand rightList = parameter(right);
    const program::InstructionId count = listLength(leftList);
    const program::InstructionId otherCount = listLength(rightList);
    falseIf(emit({.op = Op::notEqual, .type = Type::boolean, .first = count.value, .second = otherCount.value}));

    const program::LocalId position = addLocal({}, Type::i64, LocalRole::variable);
    const auto readPosition = [&] { return emit({.op = Op::readLocal, .type = Type::i64, .first = position.value}); };
    const auto elementOf = [&](const Operand& list) {
        const Type element = context.program.types.shape(list.type).element;
        const program::InstructionId from = materialize(list, list.type);
        return valueOperand(emit({.op = Op::listElement,
                                  .type = element,
                                  .first = from.value,
                                  .second = readPosition().value,
                                  .at = at.start}),
                            element, at);
    };
    emit({.op = Op::writeLocal, .first = position.value, .second = whole(0).value});
    emit({.op = Op::loopStart});
    emit({.op = Op::exitUnless,
          .first = emit({.op = Op::less, .type = Type::boolean, .first = readPosition().value, .second = count.value})
                       .value});
    const Operand leftElement = elementOf(leftList);
    const Operand rightElement = elementOf(rightList);
    const Operand same = comparison(lex::TokenKind::equalEqual, at, leftElement, rightElement);
    falseIf(emit({.op = Op::logicalNot, .type = Type::boolean, .first = same.id}));
    const program::InstructionId from = readPosition();
    // Never past the length, so it needs no check that it fits.
    ++wrapDepth;
    const program::InstructionId next =
        emit({.op = Op::add, .type = Type::i64, .first = from.value, .second = whole(1).value, .at = at.start});
    --wrapDepth;
    emit({.op = Op::writeLocal, .first = position.value, .second = next.value});
    emit({.op = Op::loopEnd});
    giveBack(true);
    finish();
}

} // namespace check
