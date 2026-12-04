#include "check/checker.h"

#include <format>

namespace check {

namespace {

using program::isDecimal;
using program::isNumber;
using program::Op;
using program::Type;

bool isWritten(const Operand& operand) {
    return operand.kind == OperandKind::wholeNumber || operand.kind == OperandKind::decimalNumber;
}

bool isDecimalSide(const Operand& operand) {
    return operand.kind == OperandKind::decimalNumber || (!isWritten(operand) && isDecimal(operand.type));
}

// A negative power written in the code, `10^-3`: its answer is a decimal (the user's rule, docs/design/powers.md).
bool isWrittenNegative(const Operand& exponent) {
    return exponent.kind == OperandKind::wholeNumber && exponent.whole < base::BigInteger(0);
}

} // namespace

/*
 * `number ^ exponent` (the user's rules, docs/design/powers.md): a whole number to a whole power stays whole, in the
 * number's type, whatever the exponent's whole type; written ones are worked out exactly. A decimal side, or a
 * negative power written in the code, makes a decimal power, which waits for its step.
 */
Operand BodyChecker::power(base::Span opSpan, const Operand& number, const Operand& exponent) {
    const base::Span span = joined(number.span, exponent.span);
    const Operand broken = {.kind = OperandKind::error, .span = span};
    for (const Operand* side : {&number, &exponent}) {
        if (!isWritten(*side) && !isNumber(side->type)) {
            context.report(diagnostics::Kind::mismatchedTypes, side->span,
                           std::format("`^` takes numbers, but this is {}", describe(side->type)));
            return broken;
        }
    }
    if (isDecimalSide(number) || isDecimalSide(exponent) || isWrittenNegative(exponent)) {
        context.report(diagnostics::Kind::notBuiltYet, opSpan, "decimal powers aren't built yet");
        return broken;
    }
    if (number.kind == OperandKind::wholeNumber && exponent.kind == OperandKind::wholeNumber) {
        Operand folded = foldPower(number.whole, exponent.whole, span);
        folded.span = span;
        return folded;
    }
    const Type type = typeOf(number).value_or(Type::i64);
    // A written exponent is 0 or more here, so a u64 holds it.
    const Type exponentType = typeOf(exponent).value_or(Type::u64);
    const program::InstructionId numberValue = materialize(number, type);
    const program::InstructionId exponentValue = materialize(exponent, exponentType);
    return valueOperand(emit({.op = Op::power,
                              .type = type,
                              .first = numberValue.value,
                              .second = exponentValue.value,
                              .at = opSpan.start}),
                        type, span);
}

/*
 * Two written whole numbers, exactly, within the setting wholeNumberBits (docs/design/numbers.md). 0, 1 and -1 never
 * grow; any other number's power has at least (bits - 1) * exponent bits, so a power too large is refused before it
 * is worked out, however large the exponent.
 */
Operand BodyChecker::foldPower(const base::BigInteger& number, const base::BigInteger& exponent, base::Span span) {
    const base::BigInteger one(1);
    if (exponent.isZero() || number == one) {
        return {.kind = OperandKind::wholeNumber, .whole = one};
    }
    if (number.isZero()) {
        return {.kind = OperandKind::wholeNumber, .whole = number};
    }
    if (number == base::BigInteger(-1)) {
        return {.kind = OperandKind::wholeNumber, .whole = (exponent.lowBits() & 1) != 0 ? number : one};
    }
    const auto limit = static_cast<std::uint64_t>(context.options.wholeNumberBits);
    const std::uint64_t leastBits = (number.bitLength() - 1) * std::min<std::uint64_t>(exponent.lowBits(), limit);
    if (exponent.bitLength() > 32 || leastBits > limit) {
        return tooLargeToWorkOut(span);
    }
    base::BigInteger result = one;
    for (std::uint64_t step = 0; step < exponent.lowBits(); ++step) {
        result = result * number;
        if (result.bitLength() > limit) {
            return tooLargeToWorkOut(span);
        }
    }
    return {.kind = OperandKind::wholeNumber, .whole = std::move(result)};
}

Operand BodyChecker::tooLargeToWorkOut(base::Span span) {
    context.report(diagnostics::Kind::numberDoesntFit, span,
                   lex::tooLargeToWorkOut(context.textOf(span), context.options),
                   lex::largerLimitHelp(context.options));
    return {.kind = OperandKind::error};
}

} // namespace check
