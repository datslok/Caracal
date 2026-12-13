#include "check/checker.h"

#include <algorithm>
#include <format>

// `a if c else b` (docs/design/syntax.md). The tree holds its three parts as written, but the condition runs first, so
// the walk goes to the condition, back to the first value, then over the condition to the second.

namespace check {

using program::Op;
using program::Type;

void BodyChecker::noteChoice(std::uint32_t node) {
    if (context.node(node).kind != parse::NodeKind::choice) {
        return;
    }
    const std::uint32_t second = shape->subtreeBegin(node - 1);
    const std::uint32_t condition = shape->subtreeBegin(second - 1);
    choices.push_back({.first = shape->subtreeBegin(condition - 1), .condition = condition, .second = second});
}

void BodyChecker::moveTo(std::uint32_t node) {
    cursor = node;
    nextStart = static_cast<std::size_t>(
        std::ranges::lower_bound(shortCircuitStarts, node, {}, &std::pair<std::uint32_t, std::uint32_t>::first) -
        shortCircuitStarts.begin());
    nextChoice =
        static_cast<std::size_t>(std::ranges::lower_bound(choices, node, {}, &ChoiceNodes::first) - choices.begin());
}

// At the end of a choice's condition or first value, or at the start of a choice: on to the part that comes next.
bool BodyChecker::followChoice() {
    if (!openChoices.empty()) {
        OpenChoice& open = openChoices.back();
        if (open.part == ChoicePart::condition && cursor == open.nodes.second) {
            startChoice(open);
            open.part = ChoicePart::first;
            moveTo(open.nodes.first);
            // Its own start again: past it, to what it holds.
            ++nextChoice;
            return true;
        }
        if (open.part == ChoicePart::first && cursor == open.nodes.condition) {
            // Off the stack, so nothing in the second value reads it there, where it may not have run.
            open.first = asValue(pop());
            if (!open.brokenCondition) {
                emit({.op = Op::choiceElse});
            }
            open.part = ChoicePart::second;
            moveTo(open.nodes.second);
            return true;
        }
    }
    while (nextChoice < choices.size() && choices[nextChoice].first < cursor) {
        ++nextChoice;
    }
    if (nextChoice == choices.size() || choices[nextChoice].first != cursor) {
        return false;
    }
    openChoices.push_back({.nodes = choices[nextChoice]});
    moveTo(openChoices.back().nodes.condition);
    return true;
}

// The condition is on the stack. One already told as a mistake starts nothing, though both values are still checked.
void BodyChecker::startChoice(OpenChoice& open) {
    const Operand asked = pop();
    const std::expected<program::InstructionId, ErrorCause> value = condition(asked);
    if (!value) {
        open.brokenCondition = value.error();
        return;
    }
    if (context.anyMut) {
        readWaitingVariables();
    }
    emit({.op = Op::choiceStart, .first = value->value});
}

// Both values are known: each is turned into the type they share, in its own branch.
Operand BodyChecker::endChoice(std::uint32_t node) {
    const Operand second = asValue(pop());
    const OpenChoice open = std::move(openChoices.back());
    openChoices.pop_back();
    const Operand& first = open.first.value();
    const base::Span span = joined(first.span, second.span);
    // Nothing is built after a mistake, so the branches may stay open.
    if (open.brokenCondition) {
        return Operand::broken(*open.brokenCondition, span);
    }
    // Both are checked, so each mistake is told; the first one's cause is the choice's.
    std::optional<ErrorCause> broken;
    for (const Operand& value : {first, second}) {
        if (const std::expected<void, ErrorCause> fine = isValue(value); !fine) {
            broken = broken.value_or(fine.error());
        }
    }
    if (broken) {
        return Operand::broken(*broken, span);
    }
    for (const Operand* value : {&first, &second}) {
        if (holdsList(*value)) {
            const std::string_view what = context.program.types.isList(value->type) ? "lists" : "values holding lists";
            return Operand::broken(context.reportError(diagnostics::Kind::notBuiltYet, span,
                                                       std::format("choosing between {} isn't built yet", what)),
                                   span);
        }
    }
    if (isWrittenNumber(first) && isWrittenNumber(second)) {
        return writtenChoice(first, second, span);
    }
    const std::optional<Type> type = choiceType(first, second);
    if (!type) {
        const diagnostics::Reported told = context.reportError(
            diagnostics::Kind::mismatchedTypes, context.nodeSpan(node),
            std::format("the two values around `if` and `else` have one type, but these are {} and {}",
                        describeOperand(first), describeOperand(second)));
        return Operand::broken(told, span);
    }
    const program::InstructionId secondValue = widened(second, *type, second.span);
    emit({.op = Op::choiceFirst});
    const program::InstructionId firstValue = widened(first, *type, first.span);
    return valueOperand(
        emit({.op = Op::choiceEnd, .type = *type, .first = firstValue.value, .second = secondValue.value}), *type,
        span);
}

// The type both values take: the first one's that the other meets too (the user's rule), or, for two written tuples or
// intervals, the one their numbers take together. Names missing on one side come from the other.
std::optional<Type> BodyChecker::choiceType(const Operand& first, const Operand& second) {
    for (const Type type : {defaultType(first), defaultType(second)}) {
        if (meets(first, type) && meets(second, type)) {
            return context.joinNames(context.joinNames(type, first.type), second.type);
        }
    }
    if (const std::optional<Operand> both = joinedReturns(first, second)) {
        return defaultType(*both);
    }
    return std::nullopt;
}

bool BodyChecker::isWrittenNumber(const Operand& operand) {
    return isConstant(operand) || operand.kind == OperandKind::writtenChoice;
}

/*
 * A choice of written numbers takes the type it meets, as one written number does (docs/design/numbers.md). Its numbers
 * are emitted as zeros, so each lies in its own branch, and made for real once the type is known (makeWrittenChoice).
 */
Operand BodyChecker::writtenChoice(const Operand& first, const Operand& second, base::Span span) {
    Operand made = {.kind = OperandKind::writtenChoice, .span = span, .writtenParts = {first, second}};
    const auto placed = [&](Operand& part) {
        if (part.kind != OperandKind::writtenChoice) {
            part.id = constant({.kind = OperandKind::wholeNumber}, Type::i64).value;
        }
        return part.id;
    };
    const std::uint32_t secondValue = placed(made.writtenParts[1]);
    emit({.op = Op::choiceFirst});
    const std::uint32_t firstValue = placed(made.writtenParts[0]);
    made.type = defaultType(decidingNumber(made));
    made.id = emit({.op = Op::choiceEnd, .type = Type::i64, .first = firstValue, .second = secondValue}).value;
    return made;
}

// The written number that decides which types a choice of them may take: a decimal, if any is one.
const Operand& decidingNumber(const Operand& operand) {
    if (operand.kind != OperandKind::writtenChoice) {
        return operand;
    }
    const Operand& first = decidingNumber(operand.writtenParts[0]);
    return first.kind == OperandKind::decimalNumber ? first : decidingNumber(operand.writtenParts[1]);
}

// Its numbers made in `type`, which they fit, in the places kept for them.
void BodyChecker::makeWrittenChoice(const Operand& choice, Type type) {
    for (const Operand& part : choice.writtenParts) {
        redoPending(part, {.value = part.id}, type);
    }
    body().instructions[{.value = choice.id}].type = type;
}

} // namespace check
