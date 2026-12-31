#include "check/checker.h"

#include <algorithm>
#include <format>

namespace check {

using program::Op;
using program::Type;

void BodyChecker::returnValue(const Operand& returned) {
    statementReturns(true);
    Operand value = asValue(returned);
    const std::optional<Type> declared = info->returnWritten ? writtenReturn() : std::nullopt;
    if (declared == Type::nothing) {
        reportGivesNothing(value);
        return;
    }
    if (info->returnWritten && typeFromBroken(value, info->writtenReturnType)) {
        return;
    }
    if (info->returnsSeveral && isOneThing(value)) {
        value = listOf({value}, value.span);
        value.isAlone = value.kind == OperandKind::writtenList;
    }
    // `Stack()` waits for a return that says what it holds, as one given to a name waits for a later line.
    if (!info->returnWritten && value.kind == OperandKind::writtenTuple && hasNoType(value)) {
        value = returnedWaitingStruct(value);
    }
    const bool takesType =
        leavesWaiting(value) ? declared || !info->returnWritten : declared && mayBecome(value, *declared);
    if (const std::expected<void, ErrorCause> isOne = takesType ? std::expected<void, ErrorCause>{} : isValue(value);
        !isOne) {
        breakReturn(isOne.error());
        return;
    }
    takeSettledReturnType();
    takeSettledStructs();
    if (const std::optional<ErrorCause> told = mayGiveBack(value, info->returnWritten ? declared : returnType)) {
        breakReturn(*told);
        return;
    }
    takeSettledStructs();
    noteBaseCase(value.span);
    const std::string_view name = context.nameOf(*info);
    if (info->returnWritten) {
        const std::optional<Type> written = writtenReturn();
        if (!written) {
            return;
        }
        if (!meets(value, *written) && value.clashes && !value.isAlone) {
            reportElementMisfit(value, *written);
            return;
        }
        if (!meets(value, *written)) {
            context.report(diagnostics::Kind::mismatchedTypes, value.span,
                           std::format("`{}` returns {}, but this is {}", name,
                                       info->returnsSeveral ? describeSeveral(*written) : describe(*written),
                                       describeOperand(value)));
            return;
        }
        if (info->returnsMut && refuseUnsaid(value)) {
            return;
        }
        const program::InstructionId result = giveBack(value, *written);
        emit({.op = Op::returnValue, .type = *written, .first = result.value});
        return;
    }
    const std::uint32_t line = context.lineOf(value.span.start);
    if (!returnType && (isWaiting(value) || leavesWaiting(value))) {
        returnWaiting(value);
        return;
    }
    if (!returnType && isWritten(value) && value.kind != OperandKind::writtenList) {
        // Its type waits for a return that decides one: a written number takes the type it meets, as do a written
        // tuple's numbers.
        for (const PendingReturn& pending : pendingReturns) {
            settleMeeting(defaultType(pending.constant), value, value.span);
        }
        noteGivesNew();
        const Type guess = defaultType(value);
        const program::InstructionId placeholder = materialize(value, guess);
        const program::InstructionId returned =
            emit({.op = Op::returnValue, .type = guess, .first = placeholder.value});
        pendingReturns.push_back({.constant = value, .value = placeholder, .returnInstruction = returned});
        noteReturnGuess();
        return;
    }
    if (!returnType) {
        settleReturnType(value.type, value.span);
        // A `Stack()` after a `return Stack([1])`.
        takeSettledTypes(value);
    }
    if (!fits(value, *returnType)) {
        const diagnostics::Reported told =
            context.reportError(diagnostics::Kind::returnTypesDiffer, value.span,
                                std::format("`{}` returns {} on line {} but {} on line {}", name, describe(*returnType),
                                            returnTypeLine, describeOperand(value), line),
                                sayGivesSeveral(*returnType, value));
        silenceWaitingStruct(*returnType, told);
        silenceWaitingStruct(defaultType(value), told);
        return;
    }
    // A tuple's names join those of the returns before (the user's choice, docs/design/tuples.md).
    returnType = context.joinNames(*returnType, value.type);
    noteReturnType();
    const program::InstructionId result = giveBack(value, *returnType);
    emit({.op = Op::returnValue, .type = *returnType, .first = result.value});
}

// A value given back by a function whose first line says `-> nothing` (docs/design/functions.md).
void BodyChecker::reportGivesNothing(const Operand& value) {
    // A list with no type is still one too many.
    if ((!isEmptyList(value) || value.clashes) && !isValue(value)) {
        return;
    }
    context.report(diagnostics::Kind::mismatchedTypes, value.span,
                   std::format("`{}` returns nothing, but this is {}", context.nameOf(*info), describeOperand(value)));
}

// A return whose value is a mistake, told: calls of the function, one of itself below too, meet that, not a missing
// type, and tell nothing more.
void BodyChecker::breakReturn(const ErrorCause& told) {
    brokenReturn = brokenReturn.value_or(told);
    if (copy && !context.copies[*copy].returnGuess) {
        context.copies[*copy].returnGuess = context.brokenTypes.make(told);
    }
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
        const std::optional<Type> written = writtenReturn();
        if (written == Type::nothing) {
            emit({.op = Op::returnValue, .at = span.start});
        } else if (written) {
            std::vector<diagnostics::Help> help;
            if (info->returnsSeveral) {
                help.push_back({.text = "for none, write `return []`"});
            }
            context.report(diagnostics::Kind::mismatchedTypes, span,
                           std::format("`{}` returns {}, so this `return` needs a value", name,
                                       info->returnsSeveral ? describeSeveral(*written) : describe(*written)),
                           std::move(help));
        }
        return;
    }
    if (!returnType && !pendingReturns.empty()) {
        const PendingReturn& first = pendingReturns.front();
        const diagnostics::Reported told =
            context.reportError(diagnostics::Kind::returnTypesDiffer, span,
                                std::format("`{}` returns {} on line {} but nothing on line {}", name,
                                            describePending(first), context.lineOf(first.constant.span.start), line));
        // Whether the list would get a type isn't asked any more.
        if (first.waitingList) {
            breakReturn(told);
        }
        return;
    }
    if (!returnType) {
        returnType = Type::nothing;
        returnTypeLine = line;
        noteReturnType();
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

// The return type is decided `at` a return: the written numbers, tuples and lists returned before now take it, their
// names joining it, and calls of itself below it.
void BodyChecker::settleReturnType(Type type, base::Span at) {
    returnTypeLine = context.lineOf(at.start);
    for (PendingReturn& pending : pendingReturns) {
        // A `(Stack(), 1)` returned before.
        settleMeeting(type, pending.constant, at);
        type = asSettled(type);
    }
    for (const PendingReturn& pending : pendingReturns) {
        if (!pending.waitingList && fits(pending.constant, type)) {
            type = context.joinNames(type, pending.constant.type);
        }
    }
    returnType = type;
    noteReturnType();
    for (const PendingReturn& pending : pendingReturns) {
        if (pending.waitingList) {
            settlePendingList(pending, type, at);
            continue;
        }
        if (!fits(pending.constant, type)) {
            const diagnostics::Reported told = reportPendingDiffers(pending, type);
            silenceWaitingStruct(type, told);
            silenceWaitingStruct(defaultType(pending.constant), told);
            continue;
        }
        redoPending(pending.constant, pending.value, type);
        body().instructions[pending.returnInstruction].type = type;
    }
    pendingReturns.clear();
}

diagnostics::Reported BodyChecker::reportPendingDiffers(const PendingReturn& pending, Type type) {
    return context.reportError(diagnostics::Kind::returnTypesDiffer, pending.constant.span,
                               std::format("`{}` returns {} on line {} but {} on line {}", context.nameOf(*info),
                                           describe(type), returnTypeLine, describePending(pending),
                                           context.lineOf(pending.constant.span.start)),
                               sayGivesSeveral(type, pending.constant));
}

// What a list returned before its type was known is by now; a written number as written.
std::string BodyChecker::describePending(const PendingReturn& pending) {
    if (!pending.waitingList) {
        return describeOperand(pending.constant);
    }
    const std::uint32_t local = *pending.waitingList;
    return waitingLists.contains(local) ? describeOperand(writtenSoFar(local, pending.constant.span))
                                        : describe(typeOfLocal(local));
}

// A written number made again in the type it met, in the place of the one made before; a written tuple's or list's
// numbers each so, and its tuples and lists given their types; a written interval's ends alike. Its parts already typed
// stay as they are.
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
    if (written.kind == OperandKind::writtenList) {
        body().instructions[at].type = type;
        const Type element = context.program.types.shape(type).element;
        const std::uint32_t firstElement = body().instructions[at].first;
        for (std::size_t index = 0; index < written.writtenParts.size(); ++index) {
            redoPending(written.writtenParts[index], context.program.arguments[firstElement + index], element);
        }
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
// tuples, and their names join. One that doesn't join leaves it as it was, for the settling to report. None for lists
// while nothing says what they hold.
std::optional<Type> BodyChecker::pendingGuess() {
    if (pendingReturns.front().waitingList) {
        return pendingListGuess();
    }
    for (PendingReturn& pending : pendingReturns) {
        takeSettledTypes(pending.constant);
    }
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
    if (left.kind == OperandKind::writtenList && right.kind == OperandKind::writtenList) {
        return joinedLists(left, right);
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

// Two written lists, each a part of a returned tuple, as one holding the elements of both.
std::optional<Operand> BodyChecker::joinedLists(const Operand& left, const Operand& right) {
    const std::optional<Type> type = sharedElement({&left, &right});
    if (!type) {
        return std::nullopt;
    }
    Operand joined = left;
    joined.type = *type;
    joined.writtenParts.append_range(right.writtenParts);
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

// A list returned from a struct still waiting, `return s.items`, has the type the struct was settled as since.
void BodyChecker::takeSettledStructs() {
    if (!returnType || standIns.empty()) {
        return;
    }
    returnType = asSettled(*returnType);
    noteReturnType();
}

// What the returns so far give, for calls of the function.
void BodyChecker::noteReturnType() {
    if (copy) {
        CopyInfo& made = context.copies[*copy];
        made.returnType = returnType;
        made.returnWaits = standInOf(*returnType).has_value();
    }
}

// The same while none has settled its type.
void BodyChecker::noteReturnGuess() {
    if (copy) {
        CopyInfo& made = context.copies[*copy];
        made.returnGuess = pendingGuess();
        made.returnWaits = made.returnGuess && standInOf(*made.returnGuess);
    }
}

void BodyChecker::takeSettledReturnType() {
    // A written return type is the copy's from the start, with nothing pending.
    const std::optional<Type> settled = copy ? context.copies[*copy].returnType : std::nullopt;
    if (!copy || returnType || pendingReturns.empty() || !settled || isBroken(*settled)) {
        return;
    }
    settleReturnType(*context.copies[*copy].returnType, pendingReturns.front().constant.span);
}

} // namespace check
