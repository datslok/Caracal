#include "check/checker.h"

#include <format>

// `if c then a else b` (docs/design/choices.md): its three parts are read in the order they run, and the instructions
// between them are emitted as the walk reaches the next part.

namespace check {

using program::Op;
using program::Type;

void BodyChecker::noteChoice(std::uint32_t node) {
    if (context.node(node).kind != parse::NodeKind::choice) {
        return;
    }
    const std::uint32_t second = shape->subtreeBegin(node - 1);
    const std::uint32_t first = shape->subtreeBegin(second - 1);
    choices.push_back({.condition = shape->subtreeBegin(first - 1),
                       .first = first,
                       .second = second,
                       .node = node,
                       .firstMut = sideMut(first),
                       .secondMut = sideMut(second)});
}

// Where a choice's next part begins: ends the part before. Then starts the choice that begins here, if any.
void BodyChecker::followChoices() {
    if (!openChoices.empty()) {
        OpenChoice& open = openChoices.back();
        if (open.part == ChoicePart::condition && cursor == open.nodes.first) {
            startChoice(open);
            open.part = ChoicePart::first;
        } else if (open.part == ChoicePart::first && cursor == open.nodes.second) {
            endFirstValue();
        }
    }
    while (nextChoice < choices.size() && choices[nextChoice].condition < cursor) {
        ++nextChoice;
    }
    if (nextChoice < choices.size() && choices[nextChoice].condition == cursor) {
        openChoices.push_back({.nodes = choices[nextChoice]});
        ++nextChoice;
    }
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
    open.start = emit({.op = Op::choiceStart, .first = value->value});
}

// The first value is known, and with it whether the choice is an `if`'s branches (choice_branches.cpp), and so are
// those it is the first value of.
void BodyChecker::endFirstValue() {
    // Off the stack, so nothing in the second value reads it there, where it may not have run.
    const Operand first = asValue(pop());
    const ChoiceForm form = first.kind == OperandKind::nothing && !openChoices.back().nodes.isNamed
                                ? ChoiceForm::nothing
                                : formOfChoice(first);
    if (form == ChoiceForm::nothing) {
        startBranches(openChoices.back(), form);
    } else if (form == ChoiceForm::named) {
        for (OpenChoice& around : openChoices) {
            if (around.nodes.isNamed && around.form == ChoiceForm::value) {
                startBranches(around, form);
            }
        }
    } else if (form == ChoiceForm::looked) {
        startBranches(openChoices.back(), form);
    }
    OpenChoice& open = openChoices.back();
    open.first = first;
    open.part = ChoicePart::second;
    switch (form) {
    case ChoiceForm::value:
        if (!open.brokenCondition) {
            emit({.op = Op::choiceElse});
        }
        return;
    case ChoiceForm::named:
        nameSide(first, open.nodes.firstMut);
        emit({.op = Op::elseStart});
        openSide();
        return;
    case ChoiceForm::looked:
        lookAtChosen(open, *open.first);
        emit({.op = Op::elseStart});
        return;
    case ChoiceForm::nothing:
        emit({.op = Op::elseStart});
        return;
    }
}

// Two calls giving nothing give nothing (the user's choice, docs/design/choices.md); a value beside one is a mistake.
Operand BodyChecker::endNothingChoice(const OpenChoice& open, const Operand& second, std::uint32_t node,
                                      base::Span span) {
    emit({.op = Op::ifEnd});
    if (open.brokenCondition) {
        return Operand::broken(*open.brokenCondition, span);
    }
    if (second.kind == OperandKind::nothing) {
        return {.kind = OperandKind::nothing, .span = span};
    }
    if (const std::expected<void, ErrorCause> fine = isValue(second); !fine) {
        return Operand::broken(fine.error(), span);
    }
    return Operand::broken(reportSidesDiffer(*open.first, second, node), span);
}

// Both values are known: each is turned into the type they share, in its own branch.
Operand BodyChecker::endChoice(std::uint32_t node) {
    const Operand second = asValue(pop());
    OpenChoice open = std::move(openChoices.back());
    openChoices.pop_back();
    const base::Span span = joined(context.nodeSpan(node), second.span);
    if (open.form == ChoiceForm::named) {
        return endNamedChoice(open, second, span);
    }
    if (open.form == ChoiceForm::nothing) {
        return endNothingChoice(open, second, node, span);
    }
    const std::optional<base::Position> mutAt = open.nodes.firstMut ? open.nodes.firstMut : open.nodes.secondMut;
    if (mutAt && !open.nodes.isNamed) {
        open.broken = context.reportError(
            diagnostics::Kind::misplacedMut, {.start = *mutAt, .length = 3},
            "`mut` in a choice is for a name's whole value, as in `p := if c then mut ps[0] else mut ps[1]`");
        if (open.form == ChoiceForm::value) {
            return Operand::broken(*open.broken, span);
        }
    }
    if (open.form == ChoiceForm::looked) {
        return endLookedChoice(open, second, span);
    }
    const Operand& first = open.first.value();
    // Nothing is built after a mistake, so the branches may stay open.
    if (open.brokenCondition) {
        return Operand::broken(*open.brokenCondition, span);
    }
    if (second.kind == OperandKind::nothing) {
        const std::expected<void, ErrorCause> fine = isValue(first);
        return Operand::broken(fine ? reportSidesDiffer(first, second, node) : fine.error(), span);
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
    if (isWrittenNumber(first) && isWrittenNumber(second)) {
        return writtenChoice(first, second, span);
    }
    const std::optional<Type> type = sharedType(first, second);
    if (!type) {
        return Operand::broken(reportSidesDiffer(first, second, node), span);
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
std::optional<Type> BodyChecker::sharedType(const Operand& first, const Operand& second) {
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

// Whether each number a choice may pick keeps its true value as a `type`: a decimal as an f32's own reading of it, as
// one written number does (docs/design/comparisons.md). A choice of whole numbers beside a decimal stays whole.
bool BodyChecker::holdsChoice(Type type, const Operand& choice) const {
    const bool picksWhole = decidingNumber(choice).kind == OperandKind::wholeNumber;
    if (!isNumber(type) || isWhole(type) != picksWhole) {
        return false;
    }
    const auto holds = [&](this const auto& self, const Operand& number) -> bool {
        if (number.kind == OperandKind::writtenChoice) {
            return std::ranges::all_of(number.writtenParts, self);
        }
        if (isWhole(type)) {
            return number.whole >= base::BigInteger(program::smallestOf(type)) &&
                   number.whole <= base::BigInteger::fromUnsigned(program::largestOf(type));
        }
        if (type == Type::f64) {
            return true;
        }
        return number.kind == OperandKind::decimalNumber ? !number.tooLargeForF32
                                                         : static_cast<double>(asF32(number)) == asDouble(number);
    };
    return holds(choice);
}

// Its numbers made in `type`, which they fit, in the places kept for them.
void BodyChecker::makeWrittenChoice(const Operand& choice, Type type) {
    for (const Operand& part : choice.writtenParts) {
        redoPending(part, {.value = part.id}, type);
    }
    body().instructions[{.value = choice.id}].type = type;
}

} // namespace check
