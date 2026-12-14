#include "check/checker.h"

#include <algorithm>
#include <format>

namespace check {

using program::Op;
using program::Type;

void BodyChecker::returnValue(const Operand& returned) {
    statementReturns(true);
    const Operand value = asValue(returned);
    const std::optional<Type> declared = info->returnWritten ? writtenReturn() : std::nullopt;
    if (const std::expected<void, ErrorCause> isOne =
            declared && mayBecome(value, *declared) ? std::expected<void, ErrorCause>{} : isValue(value);
        !isOne) {
        brokenReturn = brokenReturn.value_or(isOne.error());
        // A call of itself below meets this mistake, not a missing type: no second message.
        if (copy && !context.copies[*copy].returnGuess) {
            context.copies[*copy].returnGuess = context.brokenTypes.make(isOne.error());
        }
        return;
    }
    // `Stack()` is asked as the struct it becomes.
    const Operand made =
        hasNoType(value) ? Operand{.kind = OperandKind::value, .span = value.span, .type = *declared} : value;
    if (const std::optional<ErrorCause> told = listNotBuiltYet(made, "returning ")) {
        brokenReturn = brokenReturn.value_or(*told);
        return;
    }
    noteBaseCase(value.span);
    const std::string_view name = context.nameOf(*info);
    if (info->returnWritten) {
        const std::optional<Type> written = writtenReturn();
        if (!written) {
            return;
        }
        if (!meets(value, *written)) {
            context.report(
                diagnostics::Kind::mismatchedTypes, value.span,
                std::format("`{}` returns {}, but this is {}", name, describe(*written), describeOperand(value)));
            return;
        }
        const program::InstructionId result = widened(value, *written, value.span);
        emit({.op = Op::returnValue, .type = *written, .first = result.value});
        return;
    }
    takeSettledReturnType();
    const std::uint32_t line = context.lineOf(value.span.start);
    if (!returnType && isWritten(value)) {
        // Its type waits for a return that decides one: a written number takes the type it meets, as do a written
        // tuple's numbers.
        const Type guess = defaultType(value);
        const program::InstructionId placeholder = materialize(value, guess);
        const program::InstructionId returned =
            emit({.op = Op::returnValue, .type = guess, .first = placeholder.value});
        pendingReturns.push_back({.constant = value, .value = placeholder, .returnInstruction = returned});
        if (copy) {
            context.copies[*copy].returnGuess = pendingGuess();
        }
        return;
    }
    if (!returnType) {
        returnTypeLine = line;
        settleReturnType(value.type);
    }
    if (!fits(value, *returnType)) {
        context.report(diagnostics::Kind::returnTypesDiffer, value.span,
                       std::format("`{}` returns {} on line {} but {} on line {}", name, describe(*returnType),
                                   returnTypeLine, describeOperand(value), line));
        return;
    }
    // A tuple's names join those of the returns before (the user's choice, docs/design/tuples.md).
    returnType = context.joinNames(*returnType, value.type);
    if (copy) {
        context.copies[*copy].returnType = returnType;
    }
    const program::InstructionId result = materialize(value, *returnType);
    emit({.op = Op::returnValue, .type = *returnType, .first = result.value});
}

void BodyChecker::returnNothing(base::Span span) {
    statementReturns(true);
    if (info == nullptr) {
        context.report(diagnostics::Kind::returnOutsideFunction, span, "`return` is only for inside a function");
        return;
    }
    noteBaseCase(span);
    takeSettledReturnType();
    const std::string_view name = context.nameOf(*info);
    const std::uint32_t line = context.lineOf(span.start);
    if (info->returnWritten) {
        if (const std::optional<Type> written = writtenReturn()) {
            context.report(diagnostics::Kind::mismatchedTypes, span,
                           std::format("`{}` returns {}, so this `return` needs a value", name, describe(*written)));
        }
        return;
    }
    if (!returnType && !pendingReturns.empty()) {
        const Operand& first = pendingReturns.front().constant;
        context.report(diagnostics::Kind::returnTypesDiffer, span,
                       std::format("`{}` returns {} on line {} but nothing on line {}", name, describeOperand(first),
                                   context.lineOf(first.span.start), line));
        return;
    }
    if (!returnType) {
        returnType = Type::nothing;
        returnTypeLine = line;
        if (copy) {
            context.copies[*copy].returnType = Type::nothing;
        }
    }
    if (*returnType != Type::nothing) {
        context.report(diagnostics::Kind::returnTypesDiffer, span,
                       std::format("`{}` returns {} on line {} but nothing on line {}", name, describe(*returnType),
                                   returnTypeLine, line));
        return;
    }
    emit({.op = Op::returnValue, .at = span.start});
}

// The value's return, if it had no mistake, was just made.
void BodyChecker::noteReturnWord(base::Span span) {
    auto& instructions = body().instructions;
    if (instructions.size() == 0) {
        return;
    }
    program::Instruction& made = instructions[program::InstructionId{.value = nextInstruction() - 1}];
    if (made.op == Op::returnValue) {
        made.at = span.start;
    }
}

void BodyChecker::noteBaseCase(base::Span returnSpan) {
    const bool nested = std::ranges::any_of(blocks, [](const Block& block) { return block.owner != BlockOwner::body; });
    if (nested && !baseCaseLine) {
        baseCaseLine = context.lineOf(returnSpan.start);
    }
}

// The return type is decided: the written numbers and tuples returned before now take it, their names joining it,
// and calls of itself below it.
void BodyChecker::settleReturnType(Type type) {
    for (const PendingReturn& pending : pendingReturns) {
        if (fits(pending.constant, type)) {
            type = context.joinNames(type, pending.constant.type);
        }
    }
    returnType = type;
    if (copy) {
        context.copies[*copy].returnType = type;
    }
    for (const PendingReturn& pending : pendingReturns) {
        if (!fits(pending.constant, type)) {
            context.report(diagnostics::Kind::returnTypesDiffer, pending.constant.span,
                           std::format("`{}` returns {} on line {} but {} on line {}", context.nameOf(*info),
                                       describe(type), returnTypeLine, describeOperand(pending.constant),
                                       context.lineOf(pending.constant.span.start)));
            continue;
        }
        redoPending(pending.constant, pending.value, type);
        body().instructions[pending.returnInstruction].type = type;
    }
    pendingReturns.clear();
}

// A written number made again in the type it met, in the place of the one made before; a written tuple's numbers each
// so, and its tuples given their types; a written interval's ends alike. Its parts already typed stay as they are.
void BodyChecker::redoPending(const Operand& written, program::InstructionId at, Type type) {
    if (isConstant(written)) {
        const std::size_t end = body().instructions.size();
        const program::InstructionId redone = materialize(written, type);
        body().instructions[at] = body().instructions[redone];
        body().instructions.truncate(end);
        return;
    }
    if (written.kind == OperandKind::writtenChoice) {
        makeWrittenChoice(written, type);
        return;
    }
    if (written.kind == OperandKind::writtenInterval) {
        body().instructions[at].type = type;
        const Type element = context.program.types.shape(type).element;
        const program::Instruction made = body().instructions[at];
        redoPending(written.writtenParts[0], program::InstructionId{.value = made.first}, element);
        redoPending(written.writtenParts[1], program::InstructionId{.value = made.second}, element);
        return;
    }
    if (written.kind != OperandKind::writtenTuple) {
        return;
    }
    const std::vector<Type> partTypes = partTypesAs(written, type).value();
    body().instructions[at].type = type;
    std::uint32_t firstPart = body().instructions[at].first;
    if (!written.given.empty()) {
        // A struct leaving a default out was made by a call of its kind's filler.
        const std::optional<std::uint32_t> filler =
            context.copyFor(context.structDefinition(type), partTypes, written.span, copy, written.given);
        firstPart = body().instructions[at].second;
        body().instructions[at].first = context.copies[filler.value()].function.value;
    }
    for (std::size_t part = 0; part < partTypes.size(); ++part) {
        redoPending(written.writtenParts[part], context.program.arguments[firstPart + part], partTypes[part]);
    }
}

// The type the written returns so far take together: a decimal among them makes them all f64s, part by part in
// tuples, and their names join. One that doesn't join leaves it as it was, for the settling to report.
Type BodyChecker::pendingGuess() {
    Operand joined = pendingReturns.front().constant;
    for (const PendingReturn& pending : pendingReturns) {
        if (std::optional<Operand> both = joinedReturns(joined, pending.constant)) {
            joined = std::move(*both);
        }
    }
    return defaultType(joined);
}

// Two returns as one: written numbers to a decimal if either is one, a typed side if the other fits it, tuples part by
// part, intervals end by end; none when they clash.
std::optional<Operand> BodyChecker::joinedReturns(const Operand& leftReturn, const Operand& rightReturn) {
    const Operand& left = decidingNumber(leftReturn);
    const Operand& right = decidingNumber(rightReturn);
    if (isConstant(left) && isConstant(right)) {
        return left.kind == OperandKind::decimalNumber ? left : right;
    }
    if (left.kind == OperandKind::writtenTuple && right.kind == OperandKind::writtenTuple) {
        if (context.program.types.isStruct(left.type)) {
            return joinedStructs(left, right);
        }
        if (context.program.types.isStruct(right.type)) {
            return std::nullopt;
        }
        if (!context.namesClash(left.type, right.type).has_value() &&
            left.writtenParts.size() == right.writtenParts.size()) {
            return joinedTuples(left, right);
        }
        return std::nullopt;
    }
    if (left.kind == OperandKind::writtenInterval && right.kind == OperandKind::writtenInterval) {
        return joinedIntervals(left, right);
    }
    for (const auto& [typed, other] : {std::pair(&left, &right), std::pair(&right, &left)}) {
        if (!isWritten(*typed) && typeOf(*typed) && fits(*other, typed->type)) {
            Operand joined = *typed;
            joined.type = context.joinNames(typed->type, other->type);
            return joined;
        }
    }
    return std::nullopt;
}

std::optional<Operand> BodyChecker::joinedTuples(const Operand& left, const Operand& right) {
    Operand joined = left;
    program::BuiltType shape = context.program.types.shape(left.type);
    if (shape.names.empty()) {
        shape.names = context.program.types.shape(right.type).names;
    }
    for (std::size_t part = 0; part < left.writtenParts.size(); ++part) {
        std::optional<Operand> both = joinedReturns(left.writtenParts[part], right.writtenParts[part]);
        if (!both) {
            return std::nullopt;
        }
        joined.writtenParts[part] = std::move(*both);
        shape.parts[part] = defaultType(joined.writtenParts[part]);
    }
    joined.type = context.program.types.intern(std::move(shape));
    return joined;
}

// Two written intervals' ends as one element type: an f64 if any end is a decimal.
Operand BodyChecker::joinedIntervals(const Operand& left, const Operand& right) {
    Operand joined = left;
    for (std::size_t end = 0; end < joined.writtenParts.size(); ++end) {
        if (right.writtenParts[end].kind == OperandKind::decimalNumber) {
            joined.writtenParts[end] = right.writtenParts[end];
        }
    }
    const bool decimal = std::ranges::any_of(joined.writtenParts,
                                             [](const Operand& end) { return end.kind == OperandKind::decimalNumber; });
    joined.type = context.program.types.intern(
        {.kind = program::BuiltKind::interval, .element = decimal ? program::Type::f64 : program::Type::i64});
    return joined;
}

void BodyChecker::takeSettledReturnType() {
    // A written return type is the copy's from the start, with nothing pending.
    const std::optional<Type> settled = copy ? context.copies[*copy].returnType : std::nullopt;
    if (!copy || returnType || pendingReturns.empty() || !settled || isBroken(*settled)) {
        return;
    }
    returnTypeLine = context.lineOf(pendingReturns.front().constant.span.start);
    settleReturnType(*context.copies[*copy].returnType);
}

} // namespace check
