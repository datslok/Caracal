// `xs.removeWhere(x => x < 0)`: every element its condition holds for is taken out, in one pass over the list, and
// given back (the user's choices, docs/design/taking-out.md). How it is built: docs/architecture/taking-out.md.

#include "check/checker.h"

#include <format>
#include <utility>

namespace check {

using program::Op;
using program::Type;

// `i64 -> bool`, what a list of whole numbers asks of a condition.
Type BodyChecker::conditionOn(Type listType) {
    program::BuiltType asked = {.kind = program::BuiltKind::signature};
    asked.parts = {context.program.types.shape(listType).element};
    asked.element = Type::boolean;
    return context.program.types.intern(std::move(asked));
}

// The body to check before `removeWhere` can be, to know what its condition gives (bodyNeededAt).
std::optional<std::uint32_t> BodyChecker::conditionNeeds(const Operand& callee, const std::vector<Operand>& arguments) {
    const Operand& list = callee.writtenParts.front();
    if (arguments.size() != 1 || arguments.front().argumentName || arguments.front().kind == OperandKind::error ||
        !typeOf(list)) {
        return std::nullopt;
    }
    return signatureFit(arguments.front(), conditionOn(list.type)).needs;
}

// Whether it is a function that only looks at an element and answers true or false; told if not.
std::expected<void, ErrorCause> BodyChecker::isConditionOn(const Operand& condition, Type asked) {
    const Fit fit = signatureFit(condition, asked);
    if (!fit.misfits.empty()) {
        std::vector<diagnostics::Help> help;
        if (!typeOf(condition) || !context.program.types.isFunction(condition.type)) {
            help.push_back({.text = "say what to ask of each element, as in `x => x == y`"});
        }
        return std::unexpected(context.reportError(
            diagnostics::Kind::wrongArgumentType, condition.span,
            std::format("`removeWhere` takes {}, but {}", describe(asked), fit.misfits.front().why), std::move(help)));
    }
    if (fit.unknown) {
        return std::unexpected(*fit.unknown);
    }
    if (fit.needs) {
        // An uncalled body, which checks no other.
        return std::unexpected(unknown());
    }
    return {};
}

// The condition called with one element.
Operand BodyChecker::asked(const Operand& condition, const Operand& element, base::Span span) {
    operands.push_back(element);
    const Operand callee = calledThrough(condition, operands.size() - 1);
    std::vector<Operand> arguments = {pop()};
    if (callee.kind == OperandKind::error) {
        return callee;
    }
    return callFunction(callee, withReceiver(callee, std::move(arguments)), span);
}

/*
 * One pass: an element the condition holds for is moved to the end of a new list, any other down to the end of those
 * kept so far, and the list is cut to these at last. The condition can't see the list, so it never meets the elements
 * already moved. A line of its own drops the answer, so no new list is made there.
 */
Operand BodyChecker::callRemoveWhere(const Operand& callee, const std::vector<Operand>& arguments, base::Span span) {
    if (const std::expected<void, ErrorCause> fine = unnamedArguments("removeWhere", callee, arguments, 1); !fine) {
        return Operand::broken(fine.error(), span);
    }
    const Operand& list = callee.writtenParts.front();
    const Type wanted = conditionOn(list.type);
    if (const std::expected<void, ErrorCause> fine = isConditionOn(arguments.front(), wanted); !fine) {
        return Operand::broken(fine.error(), span);
    }
    const std::expected<std::uint32_t, ErrorCause> local = listToShorten(list, span);
    if (!local) {
        return Operand::broken(local.error(), span);
    }
    const std::uint32_t from = *local;
    const Operand changed = {.kind = OperandKind::local, .span = list.span, .type = list.type, .id = from};
    const Type element = context.program.types.shape(list.type).element;
    Operand condition = arguments.front();
    condition.type = context.withSignature(condition.type, wanted);

    const auto read = [&](program::LocalId number) {
        return emit({.op = Op::readLocal, .type = Type::i64, .first = number.value});
    };
    const program::LocalId kept = addLocal({}, Type::i64, LocalRole::variable);
    emit({.op = Op::writeLocal, .first = kept.value, .second = wholeNumber(0).value});
    const bool isDropped =
        cursor + 1 < context.tree.size() && context.node(cursor + 1).kind == parse::NodeKind::expressionStatement;
    std::optional<program::LocalId> gone;
    if (!isDropped) {
        gone = addLocal({}, list.type, LocalRole::variable);
        const auto none = static_cast<std::uint32_t>(context.program.arguments.size());
        const program::InstructionId empty =
            emit({.op = Op::makeList, .type = list.type, .first = none, .second = 0, .at = callee.span.start});
        emit({.op = Op::writeLocal, .first = gone->value, .second = empty.value});
    }

    std::optional<ErrorCause> broken;
    eachPosition(listLength(changed), callee.span, [&](program::LocalId position) {
        Operand holds = asked(condition, elementAt(changed, position, callee.span), arguments.front().span);
        if (holds.kind == OperandKind::error) {
            broken = causeOf(holds);
            holds = boolOperand(false, span);
        }
        emit({.op = Op::ifStart, .first = materialize(holds, Type::boolean).value});
        if (gone || context.program.types.holdsList(element)) {
            const program::InstructionId lifted =
                emit({.op = Op::liftFromList, .type = element, .first = from, .second = read(position).value});
            if (gone) {
                emit({.op = Op::appendToList, .first = gone->value, .second = lifted.value, .at = callee.span.start});
            }
        }
        emit({.op = Op::elseStart});
        const program::InstructionId here = read(position);
        const program::InstructionId count = read(kept);
        emit({.op = Op::moveElementDown, .first = from, .second = here.value, .third = count.value});
        // Never past the length, so it needs no check that it fits.
        ++wrapDepth;
        const program::InstructionId more = emit({.op = Op::add,
                                                  .type = Type::i64,
                                                  .first = count.value,
                                                  .second = wholeNumber(1).value,
                                                  .at = callee.span.start});
        --wrapDepth;
        emit({.op = Op::writeLocal, .first = kept.value, .second = more.value});
        emit({.op = Op::ifEnd});
    });
    const program::InstructionId left = read(kept);
    const program::InstructionId answer = emit({.op = Op::cutList,
                                                .type = gone ? list.type : Type::nothing,
                                                .first = from,
                                                .second = left.value,
                                                .third = gone ? gone->value : 0});
    noteResized(from, span);
    checkChanged(from, {}, false, span);
    if (broken) {
        return Operand::broken(*broken, span);
    }
    return gone ? valueOperand(answer, list.type, span) : Operand{.kind = OperandKind::nothing, .span = span};
}

} // namespace check
