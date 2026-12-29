// `clamp(x, interval)` (docs/design/maths.md): a number kept inside an interval, worked out while compiling when it
// is all written.

#include "check/checker.h"
#include "check/folding.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>
#include <optional>

namespace check {

using program::MathsFunction;
using program::Op;
using program::Type;

namespace {

// The number kept inside, as the program works it out in the decimal type: a left-out end moved to the next decimal
// inside it (the user's choice); none when nothing is left inside, a nan end included.
template <typename Decimal>
std::optional<Decimal> keptInside(Decimal number, Decimal start, Decimal end, bool openStart, bool openEnd) {
    const Decimal infinity = std::numeric_limits<Decimal>::infinity();
    const Decimal low = openStart ? std::nextafter(start, infinity) : start;
    const Decimal high = openEnd ? std::nextafter(end, -infinity) : end;
    if (!(low <= high)) {
        return std::nullopt;
    }
    return number < low ? low : (number > high ? high : number);
}

bool isNumberOperand(const Operand& operand) {
    return isConstant(operand) || ((operand.kind == OperandKind::value || operand.kind == OperandKind::local) &&
                                   program::isNumber(operand.type));
}

} // namespace

std::optional<double> clampedDecimal(double number, double start, double end, bool openStart, bool openEnd) {
    return keptInside(number, start, end, openStart, openEnd);
}

std::optional<float> clampedDecimal(float number, float start, float end, bool openStart, bool openEnd) {
    return keptInside(number, start, end, openStart, openEnd);
}

/*
 * `clamp` takes a number and an interval (the user's choice). The number and the ends have one type, as a sum's two
 * sides do: a written end takes the number's type, a whole number meeting decimal ends becomes a decimal.
 */
Operand BodyChecker::callClamp(const Operand& callee, const std::vector<Operand>& arguments, base::Span callSpan) {
    if (const std::optional<diagnostics::Reported> told = reportThreeNumbers(callee, arguments)) {
        return Operand::broken(*told, callSpan);
    }
    if (const std::expected<void, ErrorCause> fine = unnamedArguments("clamp", callee, arguments, 2); !fine) {
        return Operand::broken(fine.error(), callSpan);
    }
    const Operand& number = arguments[0];
    const Operand& interval = arguments[1];
    if (!isConstant(number) && !program::isNumber(number.type)) {
        return Operand::broken(
            context.reportError(diagnostics::Kind::mismatchedTypes, number.span,
                                std::format("`clamp` takes a number, but this is {}", describeOperand(number))),
            callSpan);
    }
    const std::optional<Type> intervalType = typeOf(interval);
    if (!intervalType || !program::isBuilt(*intervalType) ||
        context.program.types.shape(*intervalType).kind != program::BuiltKind::interval) {
        return Operand::broken(
            context.reportError(
                diagnostics::Kind::mismatchedTypes, interval.span,
                std::format("`clamp` keeps a number inside an interval, such as `0 .. 255`, but this is {}",
                            describeOperand(interval))),
            callSpan);
    }
    if (isConstant(number) && interval.kind == OperandKind::writtenInterval) {
        return clampWritten(number, interval, callSpan);
    }
    const std::expected<Type, diagnostics::Reported> type = clampType(number, interval);
    if (!type) {
        return Operand::broken(type.error(), callSpan);
    }
    const program::InstructionId value = widened(number, *type, callSpan);
    // Written ends are made in the number's type; typed ones keep theirs, whole ends becoming decimals as they're read.
    const Type endsType = interval.kind == OperandKind::writtenInterval
                              ? context.program.types.intern({.kind = program::BuiltKind::interval, .element = *type})
                              : *intervalType;
    const program::InstructionId ends = materialize(interval, endsType);
    return valueOperand(emit({.op = Op::maths,
                              .type = *type,
                              .first = value.value,
                              .second = static_cast<std::uint32_t>(MathsFunction::clamp),
                              .third = ends.value,
                              .at = callSpan.start}),
                        *type, callSpan);
}

// `clamp(x, 0, 255)`, three numbers as C++ and Rust take them: the sure fix writes the limits as an interval.
std::optional<diagnostics::Reported> BodyChecker::reportThreeNumbers(const Operand& callee,
                                                                     const std::vector<Operand>& arguments) {
    if (arguments.size() != 3 || !std::ranges::all_of(arguments, isNumberOperand) ||
        std::ranges::any_of(arguments, [](const Operand& argument) { return argument.argumentName.has_value(); })) {
        return std::nullopt;
    }
    const Operand& start = arguments[1];
    const Operand& end = arguments[2];
    const std::string limits = std::format("{} .. {}", context.textOf(start.span), context.textOf(end.span));
    return context.reportError(
        diagnostics::Kind::wrongArgumentCount, callee.span,
        "`clamp` takes a number and an interval, but was given 3 numbers",
        {{.text = std::format("write the limits as an interval, `{}`", limits),
          .fix = diagnostics::Fix{.sureness = diagnostics::Sureness::sure,
                                  .edits = {{.span = joined(start.span, end.span), .text = limits}}}}});
}

// The type the number and the interval's ends take together, as a sum's sides would; or the mismatch's receipt.
std::expected<Type, diagnostics::Reported> BodyChecker::clampType(const Operand& number, const Operand& interval) {
    const Operand typedEnd = {
        .kind = OperandKind::value, .span = interval.span, .type = context.program.types.shape(interval.type).element};
    const std::vector<Operand> ends =
        interval.kind == OperandKind::writtenInterval ? interval.writtenParts : std::vector<Operand>{typedEnd};
    Operand together = number;
    for (const Operand& end : ends) {
        together = {.kind = OperandKind::value, .type = arithmeticType(together, end)};
    }
    const Type type = together.type;
    if (meets(number, type) && std::ranges::all_of(ends, [&](const Operand& end) { return meets(end, type); })) {
        return type;
    }
    return std::unexpected(context.reportError(
        diagnostics::Kind::mismatchedTypes, interval.span,
        std::format("`clamp`'s number and the interval's ends have one type, but these are {} and {}",
                    describeOperand(number), describeOperand(interval)),
        {{.text = "convert one with `->`, so they have one type"}}));
}

/*
 * All written, the answer is a written number, worked out as the program would: whole numbers exactly, a left-out end
 * the next whole number inside; with a decimal among them, in both decimal types, a left-out end the next decimal.
 * Nothing inside would surely stop the program, so it is an error here.
 */
Operand BodyChecker::clampWritten(const Operand& number, const Operand& interval, base::Span callSpan) {
    const Operand& start = interval.writtenParts[0];
    const Operand& end = interval.writtenParts[1];
    const lex::TokenKind op = context.tokenKind(interval.id);
    const auto empty = [&] {
        return Operand::broken(
            context.reportError(diagnostics::Kind::emptyClamp, interval.span,
                                std::format("can't clamp to an empty interval, {}", context.textOf(interval.span))),
            callSpan);
    };
    if (number.kind == OperandKind::wholeNumber && start.kind == OperandKind::wholeNumber &&
        end.kind == OperandKind::wholeNumber) {
        const base::BigInteger one(1);
        const base::BigInteger low = opensStart(op) ? start.whole + one : start.whole;
        const base::BigInteger high = opensEnd(op) ? end.whole - one : end.whole;
        if (low > high) {
            return empty();
        }
        const base::BigInteger kept = number.whole < low ? low : (number.whole > high ? high : number.whole);
        return {.kind = OperandKind::wholeNumber, .span = callSpan, .whole = kept, .fromConst = number.fromConst};
    }
    if (const std::optional<diagnostics::Reported> told = reportTooLargeForF64({&number, &start, &end})) {
        return Operand::broken(*told, callSpan);
    }
    const std::optional<double> wide =
        clampedDecimal(asDouble(number), asDouble(start), asDouble(end), opensStart(op), opensEnd(op));
    const std::optional<float> single =
        clampedDecimal(asF32(number), asF32(start), asF32(end), opensStart(op), opensEnd(op));
    if (!wide || !single) {
        return empty();
    }
    return {.kind = OperandKind::decimalNumber,
            .span = callSpan,
            .decimal = *wide,
            .decimalF32 = *single,
            .tooLargeForF32 = tooLargeForF32({&number, &start, &end}),
            .fromConst = number.fromConst};
}

} // namespace check
