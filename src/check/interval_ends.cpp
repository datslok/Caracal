#include "check/checker.h"
#include "check/suggest.h"

#include <algorithm>
#include <array>
#include <format>

// `x.start` and `x.end`, an interval's ends as written (docs/design/intervals.md).

namespace check {

using program::Op;
using program::Type;

namespace {

// In the order an interval holds them.
constexpr std::array<std::string_view, 2> endNames = {"start", "end"};

} // namespace

// None for a value that is neither an interval nor a range. An end is a number of its own, not a place in the interval,
// so nothing changes it alone (reportEndChanged).
std::optional<Operand> BodyChecker::endNamed(std::uint32_t node, const Operand& whole, base::Span span) {
    const std::optional<Type> type = typeOf(whole);
    if (!type || !program::isBuilt(*type) || context.isPlaceholder(*type)) {
        return std::nullopt;
    }
    const program::BuiltKind kind = context.program.types.shape(*type).kind;
    if (kind != program::BuiltKind::interval && kind != program::BuiltKind::range) {
        return std::nullopt;
    }
    const std::string_view wanted = context.names.text(context.nameAt(node));
    const auto found = std::ranges::find(endNames, wanted);
    if (kind == program::BuiltKind::range) {
        if (found == endNames.end()) {
            return std::nullopt;
        }
        return Operand::broken(
            context.reportError(diagnostics::Kind::notBuiltYet, span,
                                "reading a range's ends isn't built yet; only an interval's are read"),
            span);
    }
    if (found != endNames.end()) {
        const Type element = context.program.types.shape(*type).element;
        const program::InstructionId interval = materialize(whole, *type);
        return valueOperand(emit({.op = Op::intervalEnd,
                                  .type = element,
                                  .first = interval.value,
                                  .second = static_cast<std::uint32_t>(found - endNames.begin())}),
                            element, span);
    }
    const base::Span nameSpan = context.nodeSpan(node);
    std::vector<diagnostics::Help> help;
    if (const std::optional<std::size_t> closest = closestName(wanted, endNames)) {
        help.push_back(
            {.text = std::format("did you mean `{}`?", endNames[*closest]),
             .fix = diagnostics::Fix{.edits = {{.span = nameSpan, .text = std::string(endNames[*closest])}}}});
    }
    return Operand::broken(context.reportError(diagnostics::Kind::noSuchPart, nameSpan,
                                               std::format("an interval has no `{}`; it has `start` and `end`", wanted),
                                               std::move(help)),
                           span);
}

// `x.end = 3.0` looks like a change of a part, so it says why it is none; nothing for any other target.
std::optional<diagnostics::Reported> BodyChecker::reportEndChanged(const Operand& target) {
    if (target.kind != OperandKind::value || target.placeLocal) {
        return std::nullopt;
    }
    const program::Instruction& end = body().instructions[program::InstructionId{.value = target.id}];
    if (end.op != Op::intervalEnd) {
        return std::nullopt;
    }
    std::vector<diagnostics::Help> help;
    const Op read = body().instructions[program::InstructionId{.value = end.first}].op;
    if (read == Op::readLocal || read == Op::readPlace) {
        const std::string_view written = context.textOf(target.span);
        const std::string_view interval = written.substr(0, written.rfind('.'));
        help.push_back({.text = end.second == 0
                                    ? std::format("write a new interval, such as `{0} = 0 .. {0}.end`", interval)
                                    : std::format("write a new interval, such as `{0} = {0}.start .. 10`", interval)});
    }
    return context.reportError(diagnostics::Kind::notAssignable, target.span,
                               "an interval's ends are only read, so one can't be changed alone", std::move(help));
}

} // namespace check
