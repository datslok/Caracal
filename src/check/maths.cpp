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
};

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

} // namespace check
