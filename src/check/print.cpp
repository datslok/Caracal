// `print` (docs/design/numbers.md): its values, then its options `decimals` and `width`.

#include "check/checker.h"
#include "check/suggest.h"

#include <algorithm>
#include <array>
#include <format>
#include <optional>

namespace check {

using program::Op;
using program::PrintOption;
using program::Type;

namespace {

struct OptionName {
    std::string_view text;
    PrintOption option;
};

constexpr std::array optionNames = {
    OptionName{.text = "decimals", .option = PrintOption::decimals},
    OptionName{.text = "width", .option = PrintOption::width},
};

} // namespace

/*
 * One print instruction a value, a space after each but the last, every value and option worked out before the first,
 * so an option out of range stops the program with nothing of the line printed. One value with no options has no
 * style, the plain print.
 */
Operand BodyChecker::callPrint(const Operand& callee, const std::vector<Operand>& arguments) {
    const Operand broken = {.kind = OperandKind::error};
    const std::optional<PrintArguments> sorted = printArguments(callee, arguments);
    if (!sorted) {
        return broken;
    }
    bool fine = true;
    for (const Operand& value : sorted->values) {
        fine = printable(value, sorted->width.has_value()) && fine;
    }
    for (const std::optional<Operand>& option : {sorted->decimals, sorted->width}) {
        fine = (!option || optionFits(*option)) && fine;
    }
    if (!fine) {
        return broken;
    }
    std::vector<program::InstructionId> values;
    for (const Operand& value : sorted->values) {
        values.push_back(materialize(value, defaultType(value)));
    }
    program::PrintStyle style;
    if (sorted->decimals) {
        style.decimals = printOption(*sorted->decimals, PrintOption::decimals);
    }
    if (sorted->width) {
        style.width = printOption(*sorted->width, PrintOption::width);
    }
    const bool plain = !style.decimals && !style.width;
    for (std::size_t index = 0; index < values.size(); ++index) {
        style.ending = index + 1 < values.size() ? ' ' : '\n';
        std::uint32_t styleNumber = 0;
        if (!plain || style.ending == ' ') {
            context.program.printStyles.push_back(style);
            styleNumber = static_cast<std::uint32_t>(context.program.printStyles.size());
        }
        emit({.op = Op::print, .first = values[index].value, .second = styleNumber});
    }
    return {.kind = OperandKind::nothing};
}

// The values and the options apart, every mistake in how they're given told; none after one.
std::optional<BodyChecker::PrintArguments> BodyChecker::printArguments(const Operand& callee,
                                                                       const std::vector<Operand>& arguments) {
    PrintArguments sorted;
    bool fine = true;
    bool optionSeen = false;
    for (const Operand& argument : arguments) {
        if (!argument.argumentName) {
            if (optionSeen) {
                context.report(diagnostics::Kind::unnamedAfterNamed, argument.span,
                               "a value to print can't follow an option", {{.text = "put the values first"}});
                fine = false;
            }
            sorted.values.push_back(argument);
            continue;
        }
        optionSeen = true;
        const auto row = std::ranges::find(optionNames, context.names.text(*argument.argumentName), &OptionName::text);
        if (row == optionNames.end()) {
            reportUnknownOption(argument);
            return std::nullopt;
        }
        std::optional<Operand>& option = row->option == PrintOption::decimals ? sorted.decimals : sorted.width;
        if (option) {
            context.report(diagnostics::Kind::givenTwice, argument.argumentNameSpan,
                           std::format("`{}` is given twice", row->text));
            fine = false;
        }
        option = argument;
    }
    if (sorted.values.empty()) {
        context.report(diagnostics::Kind::wrongArgumentCount, callee.span, "`print` needs a value to print");
        return std::nullopt;
    }
    fine = std::ranges::all_of(
               arguments,
               [&](const Operand& argument) { return argument.kind != OperandKind::error && isValue(argument); }) &&
           fine;
    return fine ? std::optional(sorted) : std::nullopt;
}

void BodyChecker::reportUnknownOption(const Operand& argument) {
    std::vector<std::string_view> candidates;
    for (const OptionName& option : optionNames) {
        candidates.push_back(option.text);
    }
    const std::optional<std::size_t> closest = closestName(context.names.text(*argument.argumentName), candidates);
    if (!closest) {
        reportNoParameter("print", argument);
        return;
    }
    context.report(diagnostics::Kind::unknownParameter, argument.argumentNameSpan,
                   std::format("`print` has no parameter `{}`", context.names.text(*argument.argumentName)),
                   {{.text = std::format("did you mean `{}`?", candidates[*closest]),
                     .fix = diagnostics::Fix{
                         .edits = {{.span = argument.argumentNameSpan, .text = std::string(candidates[*closest])}}}}});
}

// Whether the value can be printed, told if not; a tuple or struct is no column, so it takes no width.
bool BodyChecker::printable(const Operand& value, bool hasWidth) {
    const Type type = defaultType(value);
    if (const std::optional<std::string> why = unprintable(type)) {
        context.report(diagnostics::Kind::notBuiltYet, value.span, *why);
        return false;
    }
    if (hasWidth && context.program.types.hasParts(type) && !context.isPlaceholder(type)) {
        const bool isTuple = context.program.types.isTuple(type);
        context.report(
            diagnostics::Kind::mismatchedTypes, value.span,
            std::format("`width` lines up single values, but this is {}", isTuple ? "a tuple" : describe(type)),
            {{.text = std::format("give its {} apart, as in `print(a, b, width = 8)`", isTuple ? "parts" : "fields")}});
        return false;
    }
    return true;
}

// Intervals and ranges wait for their decision (ROADMAP.md, the intervals' step); a tuple or struct prints if each of
// its parts does.
std::optional<std::string> BodyChecker::unprintable(Type type) const {
    // `print` takes anything, whatever an interface asks for (the user's rule, docs/design/interfaces.md).
    if (!program::isBuilt(type) || context.isPlaceholder(type)) {
        return std::nullopt;
    }
    const program::BuiltType& shape = context.program.types.shape(type);
    switch (shape.kind) {
    case program::BuiltKind::interval:
        return "printing an interval isn't built yet";
    case program::BuiltKind::range:
        return "printing a range isn't built yet";
    case program::BuiltKind::function:
        return "printing a function isn't built yet";
    case program::BuiltKind::signature:
    case program::BuiltKind::tuple:
    case program::BuiltKind::structure:
        break;
    }
    for (const Type part : shape.parts) {
        if (std::optional<std::string> why = unprintable(part)) {
            return why;
        }
    }
    return std::nullopt;
}

// An option takes a whole number; a written one out of its range would surely stop the program, so an error here.
bool BodyChecker::optionFits(const Operand& option) {
    const std::string_view name = context.names.text(*option.argumentName);
    const bool whole =
        option.kind == OperandKind::wholeNumber || (!isConstant(option) && program::isWhole(option.type));
    if (!whole) {
        context.report(diagnostics::Kind::mismatchedTypes, option.span,
                       std::format("`{}` takes a whole number, but this is {}", name, describeOperand(option)));
        return false;
    }
    const auto row = std::ranges::find(optionNames, name, &OptionName::text);
    const int most = program::mostOf(row->option);
    if (isConstant(option) && (option.whole < base::BigInteger(0) || option.whole > base::BigInteger(most))) {
        context.report(diagnostics::Kind::numberDoesntFit, option.span,
                       std::format("`{}` goes from 0 to {}, but this is {}", name, most, context.textOf(option.span)));
        return false;
    }
    return true;
}

program::InstructionId BodyChecker::printOption(const Operand& option, PrintOption which) {
    const program::InstructionId value = materialize(option, defaultType(option));
    return emit({.op = Op::printOption,
                 .type = Type::i64,
                 .first = value.value,
                 .second = static_cast<std::uint32_t>(which),
                 .at = option.span.start});
}

} // namespace check
