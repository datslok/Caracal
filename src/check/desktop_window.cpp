// The functions window.car and animate.car call (docs/architecture/desktop-window.md).

#include "check/checker.h"

#include "program/window_functions.h"

#include <vector>

namespace check {

using program::Type;

Operand BodyChecker::callWindowFunction(const Operand& callee, const std::vector<Operand>& arguments,
                                        base::Span callSpan) {
    if (static_cast<program::WindowFunction>(callee.id) == program::WindowFunction::isLeftOut) {
        return boolOperand(isJoinedFilesFunction(arguments.front()), callSpan);
    }
    const program::WindowFunctionRow& row = program::windowFunctions[callee.id];
    if (const std::expected<void, ErrorCause> fine =
            unnamedArguments(row.name, callee, arguments, row.parameters.size());
        !fine) {
        return Operand::broken(fine.error());
    }
    std::vector<program::InstructionId> values;
    for (std::size_t index = 0; index < arguments.size(); ++index) {
        values.push_back(widened(arguments[index], row.parameters[index], arguments[index].span));
    }
    const auto first = static_cast<std::uint32_t>(context.program.arguments.size());
    context.program.arguments.insert(context.program.arguments.end(), values.begin(), values.end());
    const program::InstructionId called = emit({.op = program::Op::windowFunction,
                                                .type = row.gives,
                                                .first = first,
                                                .second = callee.id,
                                                .at = callSpan.start});
    if (row.gives == Type::nothing) {
        return {.kind = OperandKind::nothing, .span = callSpan};
    }
    return valueOperand(called, row.gives, callSpan);
}

} // namespace check
