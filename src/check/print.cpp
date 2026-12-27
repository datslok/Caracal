// `print` (docs/design/numbers.md): its values, then its options `decimals` and `width`, and for lists `all` and
// `aligned` (docs/design/list-printing.md).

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
    OptionName{.text = "all", .option = PrintOption::all},
    OptionName{.text = "aligned", .option = PrintOption::aligned},
};

} // namespace

/*
 * One print instruction a value, a space after each but the last, every value and option worked out before the first,
 * so an option out of range stops the program with nothing of the line printed. One value with no options has no
 * style, the plain print.
 */
Operand BodyChecker::callPrint(const Operand& callee, const std::vector<Operand>& arguments) {
    std::expected<PrintArguments, ErrorCause> sorted = printArguments(callee, arguments);
    if (!sorted) {
        return Operand::broken(sorted.error());
    }
    // Each value and option is checked, so each mistake is told; the first one's cause is the call's.
    std::optional<ErrorCause> broken;
    for (Operand& value : sorted->values) {
        // A row printed leaves its list waiting; a number or a tuple of one is read (docs/design/lists.md).
        if (typeOf(value) && !context.program.types.isList(value.type)) {
            if (const std::optional<ErrorCause> told = readWaiting(value, value.span)) {
                broken = broken.value_or(*told);
                continue;
            }
        }
        if (const std::expected<void, diagnostics::Reported> fine = printable(value, sorted->width.has_value());
            !fine) {
            broken = broken.value_or(fine.error());
        } else if (const std::optional<ErrorCause> told = refuseChangedUnread(value)) {
            broken = broken.value_or(*told);
        }
    }
    for (const std::optional<Operand>& option : {sorted->decimals, sorted->width}) {
        if (!option) {
            continue;
        }
        if (const std::expected<void, diagnostics::Reported> fine = optionFits(*option); !fine) {
            broken = broken.value_or(fine.error());
        }
    }
    const std::array switches = {
        SwitchOption{.given = sorted->all,
                     .isFor = &program::TypeTable::holdsList,
                     .noneHere = "`all` is for lists, but nothing here is a list"},
        SwitchOption{.given = sorted->aligned,
                     .isFor = &program::TypeTable::isGrid,
                     .noneHere = "`aligned` lines up a list of lists of numbers, but nothing here is one"},
    };
    for (const SwitchOption& option : switches) {
        if (!option.given) {
            continue;
        }
        if (const std::expected<void, diagnostics::Reported> fine = switchFits(option, sorted->values); !fine) {
            broken = broken.value_or(fine.error());
        }
    }
    if (broken) {
        return Operand::broken(*broken);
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
    if (sorted->all) {
        style.all = materialize(*sorted->all, Type::boolean);
    }
    if (sorted->aligned) {
        style.aligned = materialize(*sorted->aligned, Type::boolean);
    }
    const bool plain = !style.decimals && !style.width && !style.all && !style.aligned;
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

std::optional<Operand>& BodyChecker::PrintArguments::of(PrintOption option) {
    switch (option) {
    case PrintOption::decimals:
        return decimals;
    case PrintOption::width:
        return width;
    case PrintOption::all:
        return all;
    case PrintOption::aligned:
        break;
    }
    return aligned;
}

// The values and the options apart, every mistake in how they're given told; the first one's cause after one.
std::expected<BodyChecker::PrintArguments, ErrorCause>
BodyChecker::printArguments(const Operand& callee, const std::vector<Operand>& arguments) {
    PrintArguments sorted;
    std::optional<ErrorCause> broken;
    bool optionSeen = false;
    for (const Operand& argument : arguments) {
        if (!argument.argumentName) {
            if (optionSeen) {
                broken = broken.value_or(context.reportError(diagnostics::Kind::unnamedAfterNamed, argument.span,
                                                             "a value to print can't follow an option",
                                                             {{.text = "put the values first"}}));
            }
            sorted.values.push_back(argument);
            continue;
        }
        optionSeen = true;
        const auto row = std::ranges::find(optionNames, context.names.text(*argument.argumentName), &OptionName::text);
        if (row == optionNames.end()) {
            return std::unexpected(reportUnknownOption(argument));
        }
        std::optional<Operand>& option = sorted.of(row->option);
        if (option) {
            broken = broken.value_or(context.reportError(diagnostics::Kind::givenTwice, argument.argumentNameSpan,
                                                         std::format("`{}` is given twice", row->text)));
        }
        option = argument;
    }
    if (sorted.values.empty()) {
        return std::unexpected(
            context.reportError(diagnostics::Kind::wrongArgumentCount, callee.span, "`print` needs a value to print"));
    }
    for (const Operand& argument : arguments) {
        if (const std::expected<void, ErrorCause> value = isValue(argument); !value) {
            return std::unexpected(broken.value_or(value.error()));
        }
    }
    if (broken) {
        return std::unexpected(*broken);
    }
    return sorted;
}

diagnostics::Reported BodyChecker::reportUnknownOption(const Operand& argument) {
    std::vector<std::string_view> candidates;
    for (const OptionName& option : optionNames) {
        candidates.push_back(option.text);
    }
    const std::optional<std::size_t> closest = closestName(context.names.text(*argument.argumentName), candidates);
    if (!closest) {
        return reportNoParameter("print", argument);
    }
    return context.reportError(diagnostics::Kind::unknownParameter, argument.argumentNameSpan,
                               std::format("`print` has no parameter `{}`", context.names.text(*argument.argumentName)),
                               {{.text = std::format("did you mean `{}`?", candidates[*closest]),
                                 .fix = diagnostics::Fix{.edits = {{.span = argument.argumentNameSpan,
                                                                    .text = std::string(candidates[*closest])}}}}});
}

// Whether the value can be printed, told if not; a tuple, struct or list is no column, so it takes no width.
std::expected<void, diagnostics::Reported> BodyChecker::printable(const Operand& value, bool hasWidth) {
    const Type type = defaultType(value);
    if (context.program.types.isNothing(type)) {
        return std::unexpected(context.reportError(
            diagnostics::Kind::noValue, value.span,
            std::format("`{}` is nothing, so there is nothing to print", context.textOf(value.span))));
    }
    if (const std::optional<Unprintable> why = unprintable(type)) {
        return std::unexpected(context.reportError(why->kind, value.span, why->why));
    }
    const bool isList = context.program.types.isList(type);
    if (hasWidth && (context.program.types.hasParts(type) || isList) && !context.isPlaceholder(type)) {
        const bool isTuple = context.program.types.isTuple(type);
        const std::string help = context.program.types.isGrid(type)
                                     ? "to line up its columns, write `aligned = true`"
                                     : std::format("give its {} apart, as in `print(a, b, width = 8)`",
                                                   isTuple ? "parts" : (isList ? "elements" : "fields"));
        return std::unexpected(context.reportError(
            diagnostics::Kind::mismatchedTypes, value.span,
            std::format("`width` lines up single values, but this is {}", isTuple ? "a tuple" : describe(type)),
            {{.text = help}}));
    }
    return {};
}

// Intervals and ranges wait for their decision (ROADMAP.md, the intervals' step); a tuple or struct prints if each of
// its parts does, a list if its elements do. Nothing, as a `T` may be, has nothing to print.
std::optional<BodyChecker::Unprintable> BodyChecker::unprintable(Type type) const {
    // `print` takes anything, whatever an interface asks for (the user's rule, docs/design/interfaces.md).
    if (!program::isBuilt(type) || context.isPlaceholder(type)) {
        return std::nullopt;
    }
    const program::BuiltType& shape = context.program.types.shape(type);
    switch (shape.kind) {
    case program::BuiltKind::interval:
        return Unprintable{.kind = diagnostics::Kind::notBuiltYet, .why = "printing an interval isn't built yet"};
    case program::BuiltKind::range:
        return Unprintable{.kind = diagnostics::Kind::notBuiltYet, .why = "printing a range isn't built yet"};
    case program::BuiltKind::function:
        return Unprintable{.kind = diagnostics::Kind::notBuiltYet, .why = "printing a function isn't built yet"};
    case program::BuiltKind::list:
        return unprintable(shape.element);
    case program::BuiltKind::nothing:
        return Unprintable{.kind = diagnostics::Kind::noValue,
                           .why = "a part of this is nothing, which can't be printed"};
    case program::BuiltKind::signature:
    case program::BuiltKind::tuple:
    case program::BuiltKind::structure:
        break;
    }
    for (const Type part : shape.parts) {
        if (std::optional<Unprintable> why = unprintable(part)) {
            return why;
        }
    }
    return std::nullopt;
}

// An option takes a whole number; a written one out of its range would surely stop the program, so an error here.
std::expected<void, diagnostics::Reported> BodyChecker::optionFits(const Operand& option) {
    const std::string_view name = context.names.text(*option.argumentName);
    const bool whole =
        option.kind == OperandKind::wholeNumber || (!isConstant(option) && program::isWhole(option.type));
    if (!whole) {
        return std::unexpected(context.reportError(
            diagnostics::Kind::mismatchedTypes, option.span,
            std::format("`{}` takes a whole number, but this is {}", name, describeOperand(option))));
    }
    const auto row = std::ranges::find(optionNames, name, &OptionName::text);
    const int most = program::mostOf(row->option);
    if (isConstant(option) && (option.whole < base::BigInteger(0) || option.whole > base::BigInteger(most))) {
        return std::unexpected(context.reportError(
            diagnostics::Kind::numberDoesntFit, option.span,
            std::format("`{}` goes from 0 to {}, but this is {}", name, most, context.textOf(option.span))));
    }
    return {};
}

// `all` and `aligned` take true or false, and go only where a value may be what they are for, as a list whose type
// nothing has said yet may be (docs/design/list-printing.md).
std::expected<void, diagnostics::Reported> BodyChecker::switchFits(const SwitchOption& option,
                                                                   const std::vector<Operand>& values) {
    const Operand& given = *option.given;
    const std::string_view name = context.names.text(*given.argumentName);
    if (!fits(given, Type::boolean)) {
        return std::unexpected(
            context.reportError(diagnostics::Kind::mismatchedTypes, given.span,
                                std::format("`{}` takes true or false, but this is {}", name, describeOperand(given))));
    }
    const bool anyFor = std::ranges::any_of(values, [&](const Operand& value) {
        const Type type = defaultType(value);
        return (context.program.types.*option.isFor)(type) || context.isPlaceholder(type) || holdsUnknown(value);
    });
    if (anyFor) {
        return {};
    }
    return std::unexpected(
        context.reportError(diagnostics::Kind::mismatchedTypes, given.argumentNameSpan, std::string(option.noneHere),
                            {{.text = std::format("take out `{} = {}`", name, context.textOf(given.span))}}));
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
