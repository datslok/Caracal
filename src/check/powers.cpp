// `^` and `fastPower` (docs/design/powers.md, docs/design/maths.md).

#include "check/checker.h"

#include "runtime/runtime.h"

#include <cstdint>
#include <format>
#include <limits>
#include <optional>

namespace check {

namespace {

using program::isDecimal;
using program::isNumber;
using program::Op;
using program::Type;

bool isDecimalSide(const Operand& operand) {
    return operand.kind == OperandKind::decimalNumber || (!isConstant(operand) && isDecimal(operand.type));
}

// A negative power written in the code, `10^-3`: its answer is a decimal (the user's rule, docs/design/powers.md).
bool isWrittenNegative(const Operand& exponent) {
    return exponent.kind == OperandKind::wholeNumber && exponent.whole < base::BigInteger(0);
}

// A written whole exponent's type: the widest that holds it, an i64, or a u64 past the i64's largest.
Type writtenExponentType(const base::BigInteger& exponent) {
    return exponent > base::BigInteger(std::numeric_limits<std::int64_t>::max()) ? Type::u64 : Type::i64;
}

constexpr WholeExponentPowers correctlyRounded = {.whole = runtime::caracalPowerWhole,
                                                  .unsignedWhole = runtime::caracalPowerUnsigned,
                                                  .wholeF32 = runtime::caracalPowerWholeF32,
                                                  .unsignedWholeF32 = runtime::caracalPowerUnsignedF32};
constexpr WholeExponentPowers bySquaring = {.whole = runtime::caracalFastPowerWhole,
                                            .unsignedWhole = runtime::caracalFastPowerUnsigned,
                                            .wholeF32 = runtime::caracalFastPowerWholeF32,
                                            .unsignedWholeF32 = runtime::caracalFastPowerUnsignedF32};

} // namespace

/*
 * `number ^ exponent` (the user's rules, docs/design/powers.md): a whole number to a whole power stays whole, in the
 * number's type, whatever the exponent's whole type; written ones are worked out exactly. A decimal side, or a
 * negative power written in the code, makes a decimal power.
 */
Operand BodyChecker::power(base::Span opSpan, const Operand& number, const Operand& exponent) {
    const base::Span span = joined(number.span, exponent.span);
    for (const Operand* side : {&number, &exponent}) {
        if (!isConstant(*side) && !isNumber(side->type)) {
            return Operand::broken(
                context.reportError(diagnostics::Kind::mismatchedTypes, side->span,
                                    std::format("`^` takes numbers, but this is {}", describe(side->type))),
                span);
        }
    }
    if (isDecimalSide(number) || isDecimalSide(exponent) || isWrittenNegative(exponent)) {
        return decimalPower(opSpan, number, exponent);
    }
    return wholePower(opSpan, number, exponent, span);
}

// A whole number to a whole power, not written negative; `span` is the whole formula, named if it's too large.
Operand BodyChecker::wholePower(base::Span opSpan, const Operand& number, const Operand& exponent, base::Span span) {
    if (number.kind == OperandKind::wholeNumber && exponent.kind == OperandKind::wholeNumber) {
        Operand folded = foldPower(number.whole, exponent.whole, span);
        folded.span = span;
        return folded;
    }
    const Type type = typeOf(number).value_or(Type::i64);
    // A written exponent is 0 or more here, so a u64 holds it.
    const Type exponentType = typeOf(exponent).value_or(Type::u64);
    const program::InstructionId numberValue = materialize(goneRound(number, type), type);
    const program::InstructionId exponentValue = materialize(exponent, exponentType);
    return valueOperand(emit({.op = Op::power,
                              .type = type,
                              .first = numberValue.value,
                              .second = exponentValue.value,
                              .at = opSpan.start}),
                        type, span);
}

/*
 * `fastPower(number, exponent)` is `^` with a whole power, its type too, except that a decimal's may be a few last
 * digits off (the user's rule, docs/design/maths.md).
 */
Operand BodyChecker::callFastPower(const Operand& callee, const std::vector<Operand>& arguments, base::Span callSpan) {
    if (const std::expected<void, ErrorCause> fine = unnamedArguments("fastPower", callee, arguments, 2); !fine) {
        return Operand::broken(fine.error(), callSpan);
    }
    const Operand& number = arguments[0];
    const Operand& exponent = arguments[1];
    for (const Operand* side : {&number, &exponent}) {
        if (!isConstant(*side) && !isNumber(side->type)) {
            return Operand::broken(
                context.reportError(diagnostics::Kind::mismatchedTypes, side->span,
                                    std::format("`fastPower` takes numbers, but this is {}", describe(side->type))),
                callSpan);
        }
    }
    if (isDecimalSide(exponent)) {
        return Operand::broken(context.reportError(diagnostics::Kind::mismatchedTypes, exponent.span,
                                                   std::format("`fastPower` takes a whole power, but this is {}",
                                                               describeOperand(exponent)),
                                                   {{.text = "use `^`, which takes any power"}}),
                               callSpan);
    }
    if (!isDecimalSide(number) && !isWrittenNegative(exponent)) {
        return wholePower(callSpan, number, exponent, callSpan);
    }
    if (isConstant(number) && isConstant(exponent)) {
        return foldWholeExponent(bySquaring, number, exponent, callSpan);
    }
    const Type numberType = typeOf(number).value_or(Type::f64);
    const Type type = isDecimal(numberType) ? numberType : Type::f64;
    const program::InstructionId numberValue = widened(number, type, callSpan);
    const program::InstructionId exponentValue = wholeExponent(exponent);
    return valueOperand(emit({.op = Op::maths,
                              .type = type,
                              .first = numberValue.value,
                              .second = static_cast<std::uint32_t>(program::MathsFunction::fastPower),
                              .third = exponentValue.value}),
                        type, callSpan);
}

/*
 * A decimal power (the user's rules, docs/design/powers.md), in a typed decimal side's type, else an f64: a whole
 * number meeting a decimal becomes it, a decimal exponent must have a decimal base's type, a whole exponent keeps
 * its own. Two written numbers are worked out by the runtime's own functions, so folded or not, the same bits.
 */
Operand BodyChecker::decimalPower(base::Span opSpan, const Operand& number, const Operand& exponent) {
    const base::Span span = joined(number.span, exponent.span);
    const std::optional<Type> numberType = typeOf(number);
    const std::optional<Type> exponentType = typeOf(exponent);
    const bool decimalNumber = numberType && isDecimal(*numberType);
    const bool decimalExponent = exponentType && isDecimal(*exponentType);
    if (decimalNumber && decimalExponent && *numberType != *exponentType) {
        // The f32 side widened, which loses nothing.
        const std::string_view numberText = context.textOf(number.span);
        const std::string_view exponentText = context.textOf(exponent.span);
        const std::string fix = *numberType == Type::f32 ? std::format("({} -> f64)^{}", numberText, exponentText)
                                                         : std::format("{}^({} -> f64)", numberText, exponentText);
        return Operand::broken(
            context.reportError(diagnostics::Kind::mismatchedTypes, opSpan,
                                std::format("`^` can't mix {} and {}", describe(*numberType), describe(*exponentType)),
                                {{.text = std::format("write `{}`", fix)}}),
            span);
    }
    if (isConstant(number) && isConstant(exponent)) {
        Operand folded = foldDecimalPower(number, exponent, span);
        folded.span = span;
        return folded;
    }
    const Type type = decimalNumber ? *numberType : decimalExponent ? *exponentType : Type::f64;
    const program::InstructionId numberValue = widened(number, type, opSpan);
    const program::InstructionId exponentValue =
        isDecimalSide(exponent) ? widened(exponent, type, opSpan) : wholeExponent(exponent);
    return valueOperand(emit({.op = Op::power,
                              .type = type,
                              .first = numberValue.value,
                              .second = exponentValue.value,
                              .at = opSpan.start}),
                        type, span);
}

// A whole exponent as a value of its own type; a written one in the widest type holding it, checked to fit as any
// written number is.
program::InstructionId BodyChecker::wholeExponent(const Operand& exponent) {
    if (isConstant(exponent)) {
        return materialize(exponent, writtenExponentType(exponent.whole));
    }
    return materialize(exponent, exponent.type);
}

// In both decimal types a written number may meet, each by the runtime's function for that type, as the program.
Operand BodyChecker::foldDecimalPower(const Operand& number, const Operand& exponent, base::Span span) {
    if (exponent.kind == OperandKind::decimalNumber) {
        if (const std::optional<diagnostics::Reported> tooLarge = reportTooLargeForF64({&number})) {
            return Operand::broken(*tooLarge, span);
        }
        return {.kind = OperandKind::decimalNumber,
                .decimal = runtime::caracalPower(asDouble(number), exponent.decimal),
                .decimalF32 = runtime::caracalPowerF32(asF32(number), exponent.decimalF32),
                .tooLargeForF32 = tooLargeForF32({&number, &exponent})};
    }
    return foldWholeExponent(correctlyRounded, number, exponent, span);
}

Operand BodyChecker::foldWholeExponent(const WholeExponentPowers& powers, const Operand& number,
                                       const Operand& exponent, base::Span span) {
    const Type exponentType = writtenExponentType(exponent.whole);
    if (const std::optional<diagnostics::Reported> outside = reportIfOutside(exponent, exponentType)) {
        return Operand::broken(*outside, span);
    }
    if (const std::optional<diagnostics::Reported> tooLarge = reportTooLargeForF64({&number})) {
        return Operand::broken(*tooLarge, span);
    }
    const std::uint64_t bits = exponent.whole.lowBits();
    if (exponentType == Type::u64) {
        return {.kind = OperandKind::decimalNumber,
                .span = span,
                .decimal = powers.unsignedWhole(asDouble(number), bits),
                .decimalF32 = powers.unsignedWholeF32(asF32(number), bits),
                .tooLargeForF32 = tooLargeForF32({&number})};
    }
    const auto signedExponent = static_cast<long long>(bits);
    return {.kind = OperandKind::decimalNumber,
            .span = span,
            .decimal = powers.whole(asDouble(number), signedExponent),
            .decimalF32 = powers.wholeF32(asF32(number), signedExponent),
            .tooLargeForF32 = tooLargeForF32({&number})};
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
    return Operand::broken(context.reportError(diagnostics::Kind::numberDoesntFit, span,
                                               lex::tooLargeToWorkOut(context.textOf(span), context.options),
                                               lex::largerLimitHelp(context.options)));
}

} // namespace check
