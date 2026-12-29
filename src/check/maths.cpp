// The built-in maths functions (docs/design/maths.md): their names, and each call checked, worked out while compiling
// when its argument is written.

#include "check/checker.h"

#include "check/folding.h"
#include "runtime/runtime.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <stdexcept>
#include <type_traits>

namespace check {

using program::MathsFunction;
using program::Op;
using program::Type;

namespace {

// The one list of their names: each is built in, no import (the user's choice).
constexpr std::array maths = {
    MathsName{.text = "sqrt", .function = MathsFunction::squareRoot},
    MathsName{.text = "sin", .function = MathsFunction::sine},
    MathsName{.text = "cos", .function = MathsFunction::cosine},
    MathsName{.text = "floor", .function = MathsFunction::floor},
    MathsName{.text = "round", .function = MathsFunction::round},
    MathsName{.text = "trunc", .function = MathsFunction::truncate},
    MathsName{.text = "clamp", .function = MathsFunction::clamp},
    MathsName{.text = "fastPower", .function = MathsFunction::fastPower},
};

// A number's answer as the program works it out, in its decimal type.
template <typename Decimal>
Decimal answerOf(MathsFunction function, Decimal number) {
    const bool sine = function == MathsFunction::sine;
    switch (function) {
    case MathsFunction::squareRoot:
        return std::sqrt(number);
    case MathsFunction::sine:
    case MathsFunction::cosine:
        if constexpr (std::is_same_v<Decimal, float>) {
            return sine ? runtime::caracalSineF32Unfused(number) : runtime::caracalCosineF32Unfused(number);
        } else {
            return sine ? runtime::caracalSineUnfused(number) : runtime::caracalCosineUnfused(number);
        }
    default:
        throw std::logic_error("not a maths function giving a decimal");
    }
}

} // namespace

double decimalAnswerOf(MathsFunction function, double number) {
    return answerOf(function, number);
}

float decimalAnswerOf(MathsFunction function, float number) {
    return answerOf(function, number);
}

// Down, to the nearest (a tie to even, the rounding mode the compiler never changes), or toward 0.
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

std::span<const MathsName> mathsNames() {
    return maths;
}

Operand BodyChecker::callMaths(const Operand& callee, const std::vector<Operand>& arguments, base::Span callSpan) {
    const auto function = static_cast<MathsFunction>(callee.id);
    const auto row = std::ranges::find(maths, function, &MathsName::function);
    if (function == MathsFunction::clamp) {
        return callClamp(callee, arguments, callSpan);
    }
    if (function == MathsFunction::fastPower) {
        return callFastPower(callee, arguments, callSpan);
    }
    if (const std::expected<void, ErrorCause> fine = unnamedArguments(row->text, callee, arguments, 1); !fine) {
        return Operand::broken(fine.error());
    }
    const Operand& argument = arguments.front();
    if (!isConstant(argument) && !program::isNumber(argument.type)) {
        return ownMaths(callee, row->text, argument, callSpan);
    }
    switch (function) {
    case MathsFunction::squareRoot:
    case MathsFunction::sine:
    case MathsFunction::cosine:
        return decimalAnswer(function, argument, callSpan);
    case MathsFunction::floor:
    case MathsFunction::round:
    case MathsFunction::truncate:
        return madeWhole(function, argument, callSpan);
    case MathsFunction::clamp:
    case MathsFunction::fastPower:
        break;
    }
    throw std::logic_error("an unknown maths function");
}

/*
 * A one-input built-in given what isn't a number: a struct's method of its name, `sqrt(d)` as `d.sqrt()`, or the one a
 * `T`'s interface asks for (the user's rule, docs/design/maths.md). Without one, told what would take it.
 */
Operand BodyChecker::ownMaths(const Operand& callee, std::string_view name, const Operand& argument,
                              base::Span callSpan) {
    const bool isPlaceholder = context.isPlaceholder(argument.type);
    const bool isStruct =
        !isPlaceholder && program::isBuilt(argument.type) && context.program.types.isStruct(argument.type);
    if (isStruct || isPlaceholder) {
        const std::optional<base::NameId> methodName = context.names.find(name);
        const std::optional<std::uint32_t> method = methodName ? methodNamed(argument.type, *methodName) : std::nullopt;
        if (method) {
            const Operand called = methodOn(argument, *method, callee.span);
            return callFunction(called, withReceiver(called, {}), callSpan);
        }
    }
    if (isPlaceholder) {
        return Operand::broken(context.reportError(
            diagnostics::Kind::notAskedFor, callee.span, context.doesntAsk(argument.type, std::format("`{}`", name)),
            {context.askHelp(argument.type, std::format("{}(self) -> ThisType", name))}));
    }
    std::vector<diagnostics::Help> help;
    if (isStruct) {
        const std::string_view structName = context.names.text(context.program.types.shape(argument.type).structName);
        help.push_back(
            {.text = std::format("a struct goes in by a method of its own, `{}(self)` inside `{}`", name, structName)});
    }
    return Operand::broken(context.reportError(
        diagnostics::Kind::mismatchedTypes, argument.span,
        std::format("`{}` takes a number, but this is {}", name, describe(argument.type)), std::move(help)));
}

/*
 * A decimal in, a decimal of its type out; a whole number becomes an f64, as meeting a decimal
 * (docs/design/numbers.md). A written one is worked out while compiling, in both decimal types, by the same exact
 * operation or runtime function the program uses, so the same bits.
 */
Operand BodyChecker::decimalAnswer(MathsFunction function, const Operand& argument, base::Span callSpan) {
    if (isConstant(argument)) {
        if (const std::optional<diagnostics::Reported> told = reportTooLargeForF64({&argument})) {
            return Operand::broken(*told, callSpan);
        }
        if (function == MathsFunction::squareRoot) {
            warnNegativeSquareRoot(argument, callSpan);
        }
        return {.kind = OperandKind::decimalNumber,
                .decimal = decimalAnswerOf(function, asDouble(argument)),
                .decimalF32 = decimalAnswerOf(function, asF32(argument)),
                .tooLargeForF32 = tooLargeForF32({&argument}),
                .fromConst = argument.fromConst};
    }
    const Type type = program::isDecimal(argument.type) ? argument.type : Type::f64;
    const program::InstructionId value = widened(argument, type, argument.span);
    return valueOperand(
        emit({.op = Op::maths, .type = type, .first = value.value, .second = static_cast<std::uint32_t>(function)}),
        type, callSpan);
}

// A negative's square root is nan, as at run time, warned when typed in place (the user's choice).
void BodyChecker::warnNegativeSquareRoot(const Operand& argument, base::Span callSpan) {
    const double value = asDouble(argument);
    if (value >= 0 || std::isnan(value) || argument.fromConst) {
        return;
    }
    context.report(diagnostics::Kind::negativeSquareRoot, argument.span,
                   std::format("the square root of a written {} is nan", context.textOf(argument.span)),
                   {{.text = "write `nan` if you mean it",
                     .fix = diagnostics::Fix{.sureness = diagnostics::Sureness::sure,
                                             .edits = {{.span = callSpan, .text = "nan"}}}}});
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
    if (!std::isfinite(rounded)) {
        return Operand::broken(
            context.reportError(diagnostics::Kind::numberDoesntFit, argument.span,
                                std::format("{} doesn't fit in any whole number", context.textOf(argument.span))),
            callSpan);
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
        return Operand::broken(
            context.reportError(diagnostics::Kind::numberDoesntFit, argument.span,
                                std::format("{} is too large for any whole number", context.textOf(argument.span))),
            callSpan);
    }
    return {.kind = OperandKind::wholeNumber, .span = callSpan, .whole = *whole, .fromConst = argument.fromConst};
}

} // namespace check
