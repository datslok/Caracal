#include "check/checker.h"

#include <array>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <utility>

// What `<`, `<=`, `>` and `>=` need of two lists before any element is compared: numbers in them, as many in each, and
// at least one (the user's rules, docs/design/comparisons.md, "Every part").

namespace check {

using program::Op;
using program::Type;

// Elements that have no order whatever they meet, true or an interval, or whose comparing isn't built yet. None for a
// list of numbers beside one of something else, which can't be mixed.
std::optional<ErrorCause> BodyChecker::refuseUnorderedLists(base::Span opSpan, const Operand& left, Type leftType,
                                                            const Operand& right, Type rightType) {
    const program::TypeTable& types = context.program.types;
    const auto holdsNumbers = [&](Type list) { return program::isNumber(types.shape(list).element); };
    for (const auto& [side, type] : {std::pair(&left, leftType), std::pair(&right, rightType)}) {
        const Type element = types.shape(type).element;
        const bool mayHaveOrder = types.isList(element) || types.isTuple(element) || types.isStruct(element);
        if (!holdsNumbers(type) && !mayHaveOrder) {
            return context.reportError(
                diagnostics::Kind::mismatchedTypes, side->span,
                std::format("`{}` takes lists of numbers, but this is {}", context.textOf(opSpan), describe(type)));
        }
    }
    if (holdsNumbers(leftType) || holdsNumbers(rightType)) {
        return std::nullopt;
    }
    return context.reportError(
        diagnostics::Kind::notBuiltYet, opSpan,
        std::format("comparing {} by `{}` isn't built yet", describe(leftType), context.textOf(opSpan)));
}

// "2 elements", "1 element".
static std::string elementCount(std::int64_t count) {
    return std::format("{} element{}", count, count == 1 ? "" : "s");
}

static std::string nothingToCompare(std::string_view emptySides, std::string_view op) {
    return std::format("{} empty, so `{}` has nothing to compare", emptySides, op);
}

// A side as written, or by where it stands if that is long or runs over lines.
static std::string shownSide(const Context& context, const Operand& side, std::string_view place) {
    const std::string_view written = context.textOf(side.span);
    const bool isShort = !written.contains('\n') && written.size() <= longestWritten;
    return isShort ? std::format("`{}`", written) : std::format("the list on the {}", place);
}

// Lengths the line writes that would stop the program each time it ran: told while compiling (the user's rule).
std::optional<ErrorCause> BodyChecker::refuseUnmatched(base::Span opSpan, const Operand& left, const Operand& right) {
    const std::array lengths = {writtenLength(left), writtenLength(right)};
    const std::array sides = {shownSide(context, left, "left"), shownSide(context, right, "right")};
    for (std::size_t side = 0; side < sides.size(); ++side) {
        if (lengths[side] == 0) {
            return context.reportError(diagnostics::Kind::nothingToCompare, opSpan,
                                       nothingToCompare(sides[side] + " is", context.textOf(opSpan)),
                                       {{.text = "to ask whether a list is empty, write `len(xs) == 0`"}});
        }
    }
    if (!lengths[0] || !lengths[1] || lengths[0] == lengths[1]) {
        return std::nullopt;
    }
    return context.reportError(
        diagnostics::Kind::lengthsDiffer, opSpan,
        std::format("{} has {}, but {} has {}", sides[0], elementCount(*lengths[0]), sides[1], *lengths[1]));
}

// The program stops unless both lists are as long and hold something, saying which don't.
void BodyChecker::checkLengthsMatch(base::Span opSpan, const Operand& left, program::InstructionId leftValue,
                                    const Operand& right, program::InstructionId rightValue) {
    const std::string leftShown = shownSide(context, left, "left");
    const std::string rightShown = shownSide(context, right, "right");
    const std::string empty =
        leftShown == rightShown ? leftShown + " is" : std::format("{} and {} are both", leftShown, rightShown);
    const auto told = static_cast<std::uint32_t>(context.program.lengthChecks.size());
    context.program.lengthChecks.push_back({.before = leftShown + " has ",
                                            .between = std::format(", but {} has ", rightShown),
                                            .empty = nothingToCompare(empty, context.textOf(opSpan))});
    emit({.op = Op::checkLengthsMatch,
          .first = leftValue.value,
          .second = rightValue.value,
          .third = told,
          .at = opSpan.start});
}

} // namespace check
