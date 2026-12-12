// `results := []`, an empty list waiting for its type (the user's rule, docs/design/lists.md), and `v := [0, 0]`, one
// of written whole numbers only (the user's choice): its first typed element, decimal or read settles it, and what was
// emitted meanwhile as a List[i64] takes that type in place, so the cost grows with the list's uses, never with the
// body. Only written whole numbers given make it a List[i64].

#include "check/checker.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <utility>

namespace check {

using program::BuiltKind;
using program::Op;
using program::Type;

bool isWaitingWritten(const Operand& value) {
    return value.kind == OperandKind::writtenList && std::ranges::all_of(value.writtenParts, [](const Operand& part) {
               return part.kind == OperandKind::wholeNumber;
           });
}

void BodyChecker::makeWaitingList(base::NameId name, base::Span nameSpan, const Operand& list) {
    WaitingList waiting{.name = nameSpan};
    const program::InstructionId made = makeWaitingValue(waiting, list);
    const program::LocalId local = newLocal(name, body().instructions[made].type, nameSpan.start, LocalRole::variable);
    emit({.op = Op::writeLocal, .first = local.value, .second = made.value});
    waitingLists.emplace(local.value, std::move(waiting));
    noteListMade(local.value, nameSpan);
}

// `[]` or `[0, 0]` given to a waiting list. Its written numbers are emitted as i64s for now, as `append` gives them,
// and retyped once it settles.
program::InstructionId BodyChecker::makeWaitingValue(WaitingList& waiting, const Operand& list) {
    std::vector<program::InstructionId> values;
    for (const Operand& number : list.writtenParts) {
        values.push_back(emitWritten(number));
        waiting.written.emplace_back(values.back(), number);
    }
    const Type type = context.program.types.intern({.kind = BuiltKind::list, .element = Type::i64});
    const program::InstructionId made = makeListOf(values, type, list.span);
    waiting.lists.push_back(made);
    return made;
}

// A written whole number given to a waiting list, as an i64 for now: whether it fits is told once its type is known.
program::InstructionId BodyChecker::emitWritten(const Operand& number) {
    const program::IntegerId id = context.program.integers.push(static_cast<std::int64_t>(number.whole.lowBits()));
    return emit({.op = Op::integer, .type = Type::i64, .first = id.value});
}

bool BodyChecker::isWaiting(const Operand& list) const {
    return list.kind == OperandKind::local && waitingLists.contains(list.id);
}

void BodyChecker::noteWaitingRead(std::uint32_t local, program::InstructionId read) {
    if (const auto found = waitingLists.find(local); found != waitingLists.end()) {
        found->second.lists.push_back(read);
    }
}

// An element of a list still waiting after `index` is one about to be changed: a read would have settled it.
void BodyChecker::noteChangedElement(const Operand& list, const Operand& element) {
    if (isWaiting(list) && element.kind == OperandKind::value) {
        waitingLists.at(list.id).elements.push_back({.value = element.id});
    }
}

// Reading an element settles the list as what its written numbers take alone, a List[i64] (the user's choice); with
// nothing given yet there is no type to read, told, and the list's later uses are silent.
std::optional<ErrorCause> BodyChecker::readWaiting(const Operand& list, bool changed, base::Span span) {
    if (changed || !isWaiting(list)) {
        return std::nullopt;
    }
    if (!waitingLists.at(list.id).written.empty()) {
        settleList(list.id, Type::i64, span);
        return std::nullopt;
    }
    const std::string_view name = context.textOf(list.span);
    const ErrorCause told =
        context.reportError(diagnostics::Kind::listTypeUnknown, span,
                            std::format("`{}` is given nothing before this, so its type is unknown here", name),
                            {{.text = std::format("write its type, as in `{}: List[f64] = []`", name)}});
    waitingLists.erase(list.id);
    brokenLocals.emplace(list.id, told);
    roles[list.id] = LocalRole::broken;
    return told;
}

// A list read whole, by a move, a copy or a loop, its type then the one it settled as.
std::optional<ErrorCause> BodyChecker::settleWhole(Operand& list) {
    if (const std::optional<ErrorCause> told = readWaiting(list, false, list.span)) {
        return told;
    }
    if (list.kind == OperandKind::local) {
        list.type = body().locals[program::LocalId{.value = list.id}].type;
    }
    return std::nullopt;
}

// A value given to a waiting list, by `append` or `xs[i] = v`: a written whole number leaves it waiting and gives its
// instruction, as a List[i64]'s for now; anything else settles it, giving none.
std::expected<std::optional<program::InstructionId>, ErrorCause> BodyChecker::giveWaiting(std::uint32_t local,
                                                                                          const Operand& value) {
    if (const std::expected<void, ErrorCause> isOne = isValue(value); !isOne) {
        return std::unexpected(isOne.error());
    }
    if (value.kind == OperandKind::wholeNumber) {
        const program::InstructionId number = emitWritten(value);
        waitingLists.at(local).written.emplace_back(number, value);
        return number;
    }
    const Type element = defaultType(value);
    if (const std::optional<std::string> why = notListedYet(context.program.types, element)) {
        return std::unexpected(context.reportError(diagnostics::Kind::notBuiltYet, value.span, *why));
    }
    settleList(local, element, value.span);
    return std::nullopt;
}

void BodyChecker::settleList(std::uint32_t local, Type element, base::Span at) {
    const auto found = waitingLists.find(local);
    const WaitingList waiting = std::move(found->second);
    waitingLists.erase(found);
    settledLists.emplace(local, at);
    const Type list = context.program.types.intern({.kind = BuiltKind::list, .element = element});
    body().locals[program::LocalId{.value = local}].type = list;
    for (const program::InstructionId id : waiting.lists) {
        body().instructions[id].type = list;
    }
    for (const program::InstructionId id : waiting.elements) {
        body().instructions[id].type = element;
    }
    for (const auto& [id, number] : waiting.written) {
        retypeWritten(id, number, element, local);
    }
}

// A written whole number given while the list waited, now of its element type, checked as one written there would be.
void BodyChecker::retypeWritten(program::InstructionId id, const Operand& number, Type element, std::uint32_t local) {
    if (!context.takesWritten(element, OperandKind::wholeNumber)) {
        context.reportError(diagnostics::Kind::mismatchedTypes, number.span, becameText(local, number));
        return;
    }
    program::Instruction& instruction = body().instructions[id];
    if (isWhole(element)) {
        const Type list = body().locals[program::LocalId{.value = local}].type;
        const std::string help =
            std::format("line {} makes `{}` {}", context.lineOf(settledLists.at(local).start),
                        context.names.text(body().locals[program::LocalId{.value = local}].name), describe(list));
        reportIfOutside(number, element, {{.text = help}});
        instruction.type = element;
        return;
    }
    if (element == Type::f32 && tooLargeForF32({&number})) {
        reportTooLarge(number.span, element);
    } else if (element == Type::f64 && std::isinf(asDouble(number))) {
        reportTooLarge(number.span, element);
    }
    const double value = element == Type::f32 ? asF32(number) : asDouble(number);
    instruction.op = Op::decimal;
    instruction.type = element;
    instruction.first = context.program.decimals.push(value).value;
}

// At the body's end, a list given only written whole numbers is a List[i64]; one given nothing has no type.
void BodyChecker::settleWaitingLists() {
    while (!waitingLists.empty()) {
        const auto first = waitingLists.begin();
        const std::uint32_t local = first->first;
        if (!first->second.written.empty()) {
            settleList(local, Type::i64, first->second.name);
            continue;
        }
        const std::string_view name = context.textOf(first->second.name);
        context.reportError(diagnostics::Kind::listTypeUnknown, first->second.name,
                            std::format("`{}` is never given anything, so its type is unknown", name),
                            {{.text = std::format("write its type, as in `{}: List[f64] = []`", name)}});
        waitingLists.erase(first);
    }
}

// A later use disagreeing with what settled the list, naming both lines.
std::string BodyChecker::becameText(std::uint32_t local, const Operand& value) {
    const program::Local& list = body().locals[program::LocalId{.value = local}];
    return std::format("`{}` became {} on line {}, but this is {}", context.names.text(list.name), describe(list.type),
                       context.lineOf(settledLists.at(local).start), describeOperand(value));
}

} // namespace check
