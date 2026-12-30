// `xs == ys`, `xs < ys` and the like: one answer for two whole lists (the user's rules, docs/design/comparisons.md). A
// hidden function per pair of list types and sign, so the code grows with those, not with the comparisons written. What
// only the four of order need: list_order.cpp and list_lengths.cpp.

#include "check/checker.h"

#include <algorithm>
#include <format>
#include <utility>

namespace check {

using program::Op;
using program::Type;

// Whether `type` holds the written number's true value, so that comparing it as one changes no answer; a decimal as an
// f32's own reading of it (docs/design/comparisons.md).
bool BodyChecker::holdsNumber(Type type, const Operand& number) {
    if (program::isWhole(type)) {
        return number.kind == OperandKind::wholeNumber && !wholeAgainstWritten(Op::equal, type, number).answer;
    }
    return program::isDecimal(type) && !(type == Type::f32 && number.tooLargeForF32) &&
           !decimalAgainstWritten(Op::equal, type, number).answer;
}

/*
 * The type the written values in one place are compared as, beside `other` there: of `[(0.1, 1), (0.2, 300)]`, the 0.1
 * and the 0.2, then the 1 and the 300. Theirs is `other` where that holds each number's value, as one written number
 * beside a value takes its type, else `own`, what they share alone; a value keeps its own. `[]` always takes `other`.
 */
Type BodyChecker::meetingType(const std::vector<const Operand*>& written, Type own, Type other) {
    program::TypeTable& types = context.program.types;
    const auto all = [&](auto&& is) {
        return std::ranges::all_of(written, [&](const Operand* value) { return is(*value); });
    };
    if (all([&](const Operand& value) { return isConstant(value) && holdsNumber(other, value); })) {
        return other;
    }
    if (all([](const Operand& value) { return value.kind == OperandKind::writtenList; })) {
        if (!types.isList(other)) {
            return own;
        }
        std::vector<const Operand*> elements;
        for (const Operand* list : written) {
            for (const Operand& element : list->writtenParts) {
                elements.push_back(&element);
            }
        }
        const Type ownElement = types.isList(own) ? types.shape(own).element : Type::nothing;
        const Type element = meetingType(elements, ownElement, types.shape(other).element);
        // Only empty lists, one deeper than the other side goes.
        return element == Type::nothing ? own : types.intern({.kind = program::BuiltKind::list, .element = element});
    }
    if (!all([](const Operand& value) { return value.kind == OperandKind::writtenTuple; })) {
        return own;
    }
    if (types.isStruct(own)) {
        return all([&](const Operand& value) { return meets(value, other, StructAs::itself); }) ? other : own;
    }
    if (!types.isTuple(own) || !types.isTuple(other) ||
        types.shape(own).parts.size() != types.shape(other).parts.size()) {
        return own;
    }
    // Copies: interning may move the shapes. The names stay its own, to be checked against the other side's.
    program::BuiltType shape = types.shape(own);
    const std::vector<Type> otherParts = types.shape(other).parts;
    for (std::size_t part = 0; part < otherParts.size(); ++part) {
        std::vector<const Operand*> inPlace;
        for (const Operand* tuple : written) {
            inPlace.push_back(&tuple->writtenParts[part]);
        }
        shape.parts[part] = meetingType(inPlace, shape.parts[part], otherParts[part]);
    }
    return types.intern(std::move(shape));
}

// The list type a side is compared as: its own, or a written list's beside the other side's.
Type BodyChecker::comparedListType(const Operand& side, Type other) {
    return side.kind == OperandKind::writtenList ? meetingType({&side}, side.type, other) : side.type;
}

// The innermost two types that keep `op` from comparing these; none when it can. A struct's fields count for `==`
// alone.
std::optional<std::pair<Type, Type>> BodyChecker::uncomparable(lex::TokenKind op, Type left, Type right) {
    if (isEquality(op) ? comparesEqual(left, right)
                       : !context.namesClash(left, right) && !unorderedPart(op, left, right)) {
        return std::nullopt;
    }
    const program::TypeTable& types = context.program.types;
    if (types.isList(left) && types.isList(right)) {
        return uncomparable(op, types.shape(left).element, types.shape(right).element);
    }
    const bool sameStruct = isEquality(op) && types.isStruct(left) && left == right && !context.isPlaceholder(left);
    const bool tuples = types.isTuple(left) && types.isTuple(right) && !context.namesClash(left, right) &&
                        types.shape(left).parts.size() == types.shape(right).parts.size();
    if (tuples || (sameStruct && !structInfo(left).brokenSignature)) {
        const std::vector<Type> leftParts = types.shape(left).parts;
        const std::vector<Type> rightParts = types.shape(right).parts;
        for (std::size_t part = 0; part < leftParts.size(); ++part) {
            if (const auto inside = uncomparable(op, leftParts[part], rightParts[part])) {
                return inside;
            }
        }
    }
    return std::pair(left, right);
}

// Elements `op` can't compare: told as alone where they would be, as for two intervals or a `T` not asked for its
// `==`; else none, and the lists can't be mixed.
std::optional<ErrorCause> BodyChecker::elementsTold(lex::TokenKind op, std::pair<Type, Type> elements,
                                                    base::Span opSpan, const Operand& left, const Operand& right) {
    const auto [leftElement, rightElement] = elements;
    if (const std::optional<NamesClash> clash = context.namesClash(leftElement, rightElement)) {
        return context.reportError(diagnostics::Kind::partNamesDiffer, opSpan,
                                   context.clashMessage(*clash, left.span, right.span));
    }
    const program::TypeTable& types = context.program.types;
    const auto waits = [&](Type type) {
        return program::isBuilt(type) && !types.isList(type) && !types.isTuple(type) && !types.isStruct(type);
    };
    const bool sameStruct = types.isStruct(leftElement) && leftElement == rightElement;
    if (!sameStruct && !waits(leftElement) && !waits(rightElement)) {
        return std::nullopt;
    }
    const Operand compared = comparison(isEquality(op) ? lex::TokenKind::equalEqual : op, opSpan,
                                        {.kind = OperandKind::value, .span = left.span, .type = leftElement},
                                        {.kind = OperandKind::value, .span = right.span, .type = rightElement});
    return compared.kind == OperandKind::error ? std::optional(causeOf(compared)) : std::nullopt;
}

// `chainSoFar` is the answer of the chain this goes on from, false deciding it without comparing an element: asked only
// after the lengths, which the chain looks at whatever it says.
Operand BodyChecker::listComparison(lex::TokenKind op, base::Span opSpan, Operand left, Operand right,
                                    std::optional<program::InstructionId> chainSoFar) {
    const base::Span span = joined(left.span, right.span);
    const bool isOrder = !isEquality(op);
    for (Operand* side : {&left, &right}) {
        // `[]`, or `[[]]`, has no type alone; the other side is a list, whose type it takes.
        if (const std::expected<void, ErrorCause> value =
                isEmptyList(*side) && !side->clashes ? std::expected<void, ErrorCause>{} : isValue(*side);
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
    for (const auto& [side, type] : {std::pair(&left, leftType), std::pair(&right, rightType)}) {
        if (isEmptyList(*side) && type == Type::nothing && !side->writtenParts.empty()) {
            return Operand::broken(isValue(*side).error(), span);
        }
    }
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
        std::vector<diagnostics::Help> help;
        if (besideNumber) {
            help.push_back({.text = std::format("a list is not a number; compare one element, as in `xs[0] {} 1`",
                                                isOrder ? context.textOf(opSpan) : "==")});
        }
        return cantMix(std::move(help));
    }
    if (isOrder) {
        if (const std::optional<ErrorCause> told = refuseUnorderedLists(opSpan, left, leftType, right, rightType)) {
            return Operand::broken(*told, span);
        }
    }
    if (const auto elements = uncomparable(op, leftType, rightType)) {
        const std::optional<ErrorCause> told = elementsTold(op, *elements, opSpan, left, right);
        return told ? Operand::broken(*told, span) : cantMix({});
    }
    const bool looksAtLengths = isOrder && lengthsLookedAt == 0;
    if (looksAtLengths) {
        if (const std::optional<ErrorCause> told =
                refuseUnmatched(opSpan, &left, sideName(left, "left"), &right, sideName(right, "right"))) {
            return Operand::broken(*told, span);
        }
    }
    const program::InstructionId leftValue = materialize(left, leftType);
    const program::InstructionId rightValue = materialize(right, rightType);
    if (looksAtLengths) {
        Operand leftMade = valueOperand(leftValue, leftType, left.span);
        Operand rightMade = valueOperand(rightValue, rightType, right.span);
        checkLengths(opSpan, leftMade, sideName(left, "left"), rightMade, sideName(right, "right"));
    }
    const bool isOpposite = op == lex::TokenKind::notEqual;
    const std::expected<program::FunctionId, ErrorCause> compares =
        listComparer(isOpposite ? lex::TokenKind::equalEqual : op, leftType, rightType, opSpan);
    if (!compares) {
        return Operand::broken(compares.error(), span);
    }
    if (chainSoFar) {
        emit({.op = Op::andStart, .first = chainSoFar->value});
    }
    const auto firstArgument = static_cast<std::uint32_t>(context.program.arguments.size());
    context.program.arguments.insert(context.program.arguments.end(), {leftValue, rightValue});
    program::InstructionId answer = emit(
        {.op = Op::call, .type = Type::boolean, .first = compares->value, .second = firstArgument, .at = opSpan.start});
    if (isOpposite) {
        answer = emit({.op = Op::logicalNot, .type = Type::boolean, .first = answer.value});
    }
    if (chainSoFar) {
        answer = emit({.op = Op::shortCircuitEnd, .type = Type::boolean, .first = answer.value});
    }
    Operand compared = valueOperand(answer, Type::boolean, span);
    compared.chains = true;
    // A chain goes on from the side itself: a written list then meets the next one as written, and a call changing a
    // variable's before it is compared again is told. One made of other lists has taken them, so it is made once.
    if (isWritten(right) && holdsMadeList(right)) {
        right = valueOperand(rightValue, rightType, right.span);
    }
    compared.chainType = right.type;
    compared.chainKind = right.kind;
    compared.chainSpan = right.span;
    compared.chainParts = {std::move(right)};
    return compared;
}

// Whether a list already made, or a value holding one, is written in it.
bool BodyChecker::holdsMadeList(const Operand& written) const {
    return isWritten(written)
               ? std::ranges::any_of(written.writtenParts, [&](const Operand& part) { return holdsMadeList(part); })
               : holdsList(written);
}

// The side itself a chain goes on from, where that is or holds a list; none for any other chain, which goes on from its
// value.
Operand* BodyChecker::chainedSide(Operand& chain) {
    const bool isSide =
        chain.chainKind == OperandKind::writtenList ||
        (chain.chainKind != OperandKind::writtenTuple && context.program.types.holdsList(chain.chainType));
    return isSide && !chain.chainParts.empty() ? &chain.chainParts.front() : nullptr;
}

// The function comparing two such lists by `op`, made where they are first compared so, or why it can't be made. A body
// emitting nothing for the program calls none.
std::expected<program::FunctionId, ErrorCause> BodyChecker::listComparer(lex::TokenKind op, Type left, Type right,
                                                                         base::Span at) {
    if (scratch || uncalledBody) {
        return program::FunctionId{};
    }
    const auto [found, isNew] = context.listComparers.try_emplace({op, left, right});
    if (!isNew) {
        return found->second;
    }
    const program::FunctionId made = context.program.functions.push({.name = {},
                                                                     .written = std::string(lex::spelling(op)),
                                                                     .at = at.start,
                                                                     .returnType = Type::boolean,
                                                                     .parameterCount = 2});
    found->second = made;
    BodyChecker comparer(context, made, std::nullopt);
    comparer.comparesFor = copy ? copy : comparesFor;
    // By `<` every length, the rows' too, was looked at where the comparison is written (checkLengths).
    comparer.lengthsLookedAt = 1;
    if (const std::optional<ErrorCause> broken = comparer.compareElements(op, left, right, at)) {
        found->second = std::unexpected(*broken);
    }
    return found->second;
}

// The whole body: false for another length or at the first pair `op` is false for, else true. Gives why a pair can't be
// compared, told already.
std::optional<ErrorCause> BodyChecker::compareElements(lex::TokenKind op, Type left, Type right, base::Span at) {
    const auto giveBack = [&](bool answer) {
        emit({.op = Op::returnValue, .type = Type::boolean, .first = boolOperand(answer, at).id});
    };
    const auto falseIf = [&](program::InstructionId fails) {
        emit({.op = Op::ifStart, .first = fails.value});
        giveBack(false);
        emit({.op = Op::ifEnd});
    };
    const Operand leftList = hiddenParameter(left, at);
    const Operand rightList = hiddenParameter(right, at);
    const program::InstructionId count = listLength(leftList);
    const program::InstructionId otherCount = listLength(rightList);
    // By `<` they are equally long here (checkLengths); asking still tells LLVM that every position is in both.
    falseIf(emit({.op = Op::notEqual, .type = Type::boolean, .first = count.value, .second = otherCount.value}));

    // Many at a time, where nothing but the sign itself on two numbers of one type is asked.
    const Type element = context.program.types.shape(left).element;
    if (left == right && (program::isNumber(element) || element == Type::boolean)) {
        // `a > b` is `b < a`, for nan too.
        const bool isTurned = op == lex::TokenKind::greater || op == lex::TokenKind::greaterEqual;
        const program::InstructionId first = materialize(isTurned ? rightList : leftList, left);
        const program::InstructionId second = materialize(isTurned ? leftList : rightList, left);
        const Op asked = op == lex::TokenKind::equalEqual                              ? Op::sameNumbers
                         : op == lex::TokenKind::less || op == lex::TokenKind::greater ? Op::lessNumbers
                                                                                       : Op::lessEqualNumbers;
        const program::InstructionId holds =
            emit({.op = asked, .type = Type::boolean, .first = first.value, .second = second.value});
        emit({.op = Op::returnValue, .type = Type::boolean, .first = holds.value});
        finish();
        return std::nullopt;
    }

    std::optional<ErrorCause> broken;
    eachPosition(count, at, [&](program::LocalId position) {
        const Operand holds = comparison(op, at, elementAt(leftList, position, at), elementAt(rightList, position, at));
        if (holds.kind != OperandKind::value) {
            broken = causeOf(holds);
            return;
        }
        falseIf(emit({.op = Op::logicalNot, .type = Type::boolean, .first = holds.id}));
    });
    giveBack(true);
    finish();
    return broken;
}

program::InstructionId BodyChecker::wholeNumber(std::int64_t number) {
    return emit({.op = Op::integer, .type = Type::i64, .first = context.program.integers.push(number).value});
}

// A parameter of a function no one wrote.
Operand BodyChecker::hiddenParameter(Type type, base::Span at) {
    const program::LocalId local = addLocal({}, type, LocalRole::parameter);
    return {.kind = OperandKind::local, .span = at, .type = type, .id = local.value};
}

Operand BodyChecker::elementAt(const Operand& list, program::LocalId position, base::Span at) {
    const Type element = context.program.types.shape(list.type).element;
    const program::InstructionId from = materialize(list, list.type);
    const program::InstructionId place = emit({.op = Op::readLocal, .type = Type::i64, .first = position.value});
    return valueOperand(
        emit({.op = Op::listElement, .type = element, .first = from.value, .second = place.value, .at = at.start}),
        element, at);
}

// A loop over the positions 0 ..< count, `body` its inside, given the variable each is in.
void BodyChecker::eachPosition(program::InstructionId count, base::Span at,
                               const std::function<void(program::LocalId)>& body) {
    const program::LocalId position = addLocal({}, Type::i64, LocalRole::variable);
    const auto readPosition = [&] { return emit({.op = Op::readLocal, .type = Type::i64, .first = position.value}); };
    emit({.op = Op::writeLocal, .first = position.value, .second = wholeNumber(0).value});
    emit({.op = Op::loopStart});
    const program::InstructionId from = readPosition();
    emit({.op = Op::exitUnless,
          .first = emit({.op = Op::less, .type = Type::boolean, .first = from.value, .second = count.value}).value});
    body(position);
    const program::InstructionId last = readPosition();
    // Never past the length, so it needs no check that it fits.
    ++wrapDepth;
    const program::InstructionId next =
        emit({.op = Op::add, .type = Type::i64, .first = last.value, .second = wholeNumber(1).value, .at = at.start});
    --wrapDepth;
    emit({.op = Op::writeLocal, .first = position.value, .second = next.value});
    emit({.op = Op::loopEnd});
}

} // namespace check
