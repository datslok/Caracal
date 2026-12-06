// The built-in maths functions (docs/design/maths.md): their names, and each call checked, worked out while compiling
// when its argument is written.

#include "check/checker.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <stdexcept>

namespace check {

using program::MathsFunction;
using program::Op;
using program::Type;

namespace {

// The one list of their names: each is built in, no import (the user's choice).
constexpr std::array maths = {
    MathsName{.text = "sqrt", .function = MathsFunction::squareRoot},
    MathsName{.text = "floor", .function = MathsFunction::floor},
    MathsName{.text = "round", .function = MathsFunction::round},
    MathsName{.text = "trunc", .function = MathsFunction::truncate},
};

// A written decimal made whole as the program would, down, to the nearest (a tie to even, the rounding mode the
// compiler never changes), or toward 0.
double roundedAs(MathsFunction function, double value) {
    switch (function) {
    case MathsFunction::floor:
        return std::floor(value);
    case MathsFunction::round:
        return std::nearbyint(value);
    default:
        return std::trunc(value);
    }
}

} // namespace

std::span<const MathsName> mathsNames() {
    return maths;
}

Operand BodyChecker::callMaths(const Operand& callee, const std::vector<Operand>& arguments, base::Span callSpan) {
    const auto function = static_cast<MathsFunction>(callee.id);
    const auto row = std::ranges::find(maths, function, &MathsName::function);
    if (!oneUnnamedArgument(row->text, callee, arguments)) {
        return {.kind = OperandKind::error};
    }
    const Operand& argument = arguments.front();
    if (!isConstant(argument) && !program::isNumber(argument.type)) {
        context.report(diagnostics::Kind::mismatchedTypes, argument.span,
                       std::format("`{}` takes a number, but this is {}", row->text, describe(argument.type)));
        return {.kind = OperandKind::error};
    }
    switch (function) {
    case MathsFunction::squareRoot:
        return squareRoot(argument, callSpan);
    case MathsFunction::floor:
    case MathsFunction::round:
    case MathsFunction::truncate:
        return madeWhole(function, argument, callSpan);
    }
    throw std::logic_error("an unknown maths function");
}

/*
 * Exact by IEEE, so worked out while compiling it gives the program's bits. A whole number becomes an f64, as meeting
 * a decimal (docs/design/numbers.md); a negative gives nan, warned when typed in place (the user's choice).
 */
Operand BodyChecker::squareRoot(const Operand& argument, base::Span callSpan) {
    if (isConstant(argument)) {
        const double root = std::sqrt(asDouble(argument));
        if (std::isnan(root) && !std::isnan(asDouble(argument)) && !argument.fromConst) {
            context.report(diagnostics::Kind::negativeSquareRoot, argument.span,
                           std::format("the square root of a written {} is nan", context.textOf(argument.span)),
                           {{.text = "write `nan` if you mean it",
                             .fix = diagnostics::Fix{.sureness = diagnostics::Sureness::sure,
                                                     .edits = {{.span = callSpan, .text = "nan"}}}}});
        }
        return {.kind = OperandKind::decimalNumber,
                .decimal = root,
                .decimalF32 = std::sqrt(asF32(argument)),
                .fromConst = argument.fromConst};
    }
    const Type type = program::isDecimal(argument.type) ? argument.type : Type::f64;
    const program::InstructionId value = widened(argument, type, argument.span);
    return valueOperand(emit({.op = Op::maths,
                              .type = type,
                              .first = value.value,
                              .second = static_cast<std::uint32_t>(MathsFunction::squareRoot)}),
                        type, callSpan);
}

/*
 * `floor`, `round` and `trunc` (docs/design/numbers.md, docs/design/maths.md): a whole number is whole already and
 * comes back as it is; a decimal variable gives an i64, the program stopping if it doesn't fit. A written decimal
 * gives a written whole number, exact, taking the type it meets as any written number does.
 */
Operand BodyChecker::madeWhole(MathsFunction function, const Operand& argument, base::Span callSpan) {
    if (argument.kind == OperandKind::wholeNumber || (!isConstant(argument) && program::isWhole(argument.type))) {
        Operand same = argument;
        same.span = callSpan;
        return same;
    }
    if (argument.kind == OperandKind::decimalNumber) {
        return wholeFromWritten(roundedAs(function, argument.decimal), argument, callSpan);
    }
    const program::InstructionId value = materialize(argument, argument.type);
    return valueOperand(emit({.op = Op::maths,
                              .type = Type::i64,
                              .first = value.value,
                              .second = static_cast<std::uint32_t>(function),
                              .at = callSpan.start}),
                        Type::i64, callSpan);
}

// A rounded written decimal as the exact whole number it is, within the setting wholeNumberBits; nan and the
// infinities are no whole number.
Operand BodyChecker::wholeFromWritten(double rounded, const Operand& argument, base::Span callSpan) {
    const Operand broken = {.kind = OperandKind::error, .span = callSpan};
    if (!std::isfinite(rounded)) {
        context.report(diagnostics::Kind::numberDoesntFit, argument.span,
                       std::format("{} doesn't fit in any whole number", context.textOf(argument.span)));
        return broken;
    }
    std::optional<base::BigInteger> whole;
    if (std::fabs(rounded) < 0x1p63) {
        whole = base::BigInteger(static_cast<std::int64_t>(rounded));
    } else {
        // Exact: an integral decimal's digits are its value.
        whole = base::BigInteger::fromDigits(std::format("{:.0f}", std::fabs(rounded)), 10,
                                             static_cast<std::uint32_t>(context.options.wholeNumberBits));
        if (whole && rounded < 0) {
            whole = -*whole;
        }
    }
    if (!whole) {
        context.report(diagnostics::Kind::numberDoesntFit, argument.span,
                       std::format("{} is too large for any whole number", context.textOf(argument.span)));
        return broken;
    }
    return {.kind = OperandKind::wholeNumber, .span = callSpan, .whole = *whole, .fromConst = argument.fromConst};
}

} // namespace check
