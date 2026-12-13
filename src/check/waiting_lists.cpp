// `results := []`, an empty list waiting for its type (the user's rule, docs/design/lists.md), and one given only
// written whole numbers, alone or in rows and tuples, `v := [0, 0]` or `grid.append([0, 0])` (the user's choices): each
// number takes the type its place meets first. What was emitted meanwhile takes its type in place, so the cost grows
// with what the list is given, never with the body. A read, or nothing more, makes those numbers i64s.

#include "check/checker.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <utility>

namespace check {

using program::BuiltKind;
using program::Op;
using program::Type;
using Known = WaitingKind::Known;

namespace {

/*
 * What written values in one place say it holds, several when they are a list's elements; `alone` is the type they
 * take together with nothing else to go on, which tells where a typed value or a decimal sits among them.
 */
WaitingKind kindOf(const program::TypeTable& types, const std::vector<const Operand*>& values, Type alone) {
    const auto all = [&](OperandKind kind) {
        return std::ranges::all_of(values, [&](const Operand* value) { return value->kind == kind; });
    };
    const auto partsAt = [&](std::size_t part) {
        std::vector<const Operand*> parts;
        for (const Operand* value : values) {
            parts.push_back(&value->writtenParts[part]);
        }
        return parts;
    };
    if (values.empty()) {
        return {.known = Known::nothing};
    }
    if (all(OperandKind::wholeNumber)) {
        return {.known = Known::whole};
    }
    if (std::ranges::all_of(values, [](const Operand* value) { return isConstant(*value); })) {
        return {.known = Known::decimal};
    }
    if (all(OperandKind::writtenList)) {
        std::vector<const Operand*> elements;
        for (const Operand* list : values) {
            for (const Operand& element : list->writtenParts) {
                elements.push_back(&element);
            }
        }
        const Type element = types.isList(alone) ? types.shape(alone).element : Type::nothing;
        return {.known = Known::list, .parts = {kindOf(types, elements, element)}};
    }
    if (all(OperandKind::writtenTuple) && types.isTuple(alone)) {
        WaitingKind tuple = {.known = Known::tuple, .names = types.shape(alone).names};
        for (std::size_t part = 0; part < types.shape(alone).parts.size(); ++part) {
            tuple.parts.push_back(kindOf(types, partsAt(part), types.shape(alone).parts[part]));
        }
        return tuple;
    }
    return {.known = Known::type, .type = alone};
}

// A tuple's or a list's type as its parts' types, to compare with one still waiting; any other as it is.
WaitingKind opened(const program::TypeTable& types, const WaitingKind& kind) {
    if (kind.known != Known::type || !(types.isTuple(kind.type) || types.isList(kind.type))) {
        return kind;
    }
    const program::BuiltType& shape = types.shape(kind.type);
    if (types.isList(kind.type)) {
        return {.known = Known::list, .parts = {{.known = Known::type, .type = shape.element}}};
    }
    WaitingKind tuple = {.known = Known::tuple, .names = shape.names};
    for (const Type part : shape.parts) {
        tuple.parts.push_back({.known = Known::type, .type = part});
    }
    return tuple;
}

// What was known of a place and what it is given now, together; none if they disagree. What settled first stays, a
// typed whole number widening to its decimal.
std::optional<WaitingKind> together(const Context& context, const WaitingKind& had, const WaitingKind& given) {
    if (had.known == Known::nothing) {
        return given;
    }
    if (given.known == Known::nothing) {
        return had;
    }
    // Told at the number if it can't take the type.
    if (had.known == Known::whole && (given.known == Known::type || given.known == Known::decimal)) {
        return given;
    }
    if (given.known == Known::whole || given.known == Known::decimal) {
        const OperandKind number = given.known == Known::whole ? OperandKind::wholeNumber : OperandKind::decimalNumber;
        const bool takes =
            had.known == given.known || (had.known == Known::type && context.takesWritten(had.type, number));
        return takes ? std::optional(had) : std::nullopt;
    }
    if (had.known == Known::type && given.known == Known::type) {
        return context.widens(given.type, had.type) ? std::optional(had) : std::nullopt;
    }
    WaitingKind both = opened(context.program.types, had);
    const WaitingKind other = opened(context.program.types, given);
    const bool namesClash = !both.names.empty() && !other.names.empty() && both.names != other.names;
    if (both.known != other.known || both.parts.empty() || both.parts.size() != other.parts.size() || namesClash) {
        return std::nullopt;
    }
    for (std::size_t part = 0; part < both.parts.size(); ++part) {
        const std::optional<WaitingKind> met = together(context, both.parts[part], other.parts[part]);
        if (!met) {
            return std::nullopt;
        }
        both.parts[part] = *met;
    }
    return both;
}

// The type it has if nothing more is given: its written whole numbers i64s, and so, for now, what isn't known at all.
Type typeAlone(program::TypeTable& types, const WaitingKind& kind) {
    switch (kind.known) {
    case Known::type:
        return kind.type;
    case Known::decimal:
        return Type::f64;
    case Known::list:
        return types.intern({.kind = BuiltKind::list, .element = typeAlone(types, kind.parts.front())});
    case Known::tuple: {
        program::BuiltType shape = {.kind = BuiltKind::tuple, .names = kind.names};
        for (const WaitingKind& part : kind.parts) {
            shape.parts.push_back(typeAlone(types, part));
        }
        return types.intern(std::move(shape));
    }
    case Known::nothing:
    case Known::whole:
        break;
    }
    return Type::i64;
}

// Each written decimal an f64 (the user's rule), and a tuple or list with nothing left open a type.
WaitingKind settled(program::TypeTable& types, WaitingKind kind) {
    for (WaitingKind& part : kind.parts) {
        part = settled(types, std::move(part));
    }
    const bool open =
        kind.known == Known::nothing || kind.known == Known::whole ||
        std::ranges::any_of(kind.parts, [](const WaitingKind& part) { return part.known != Known::type; });
    return open ? kind : WaitingKind{.known = Known::type, .type = typeAlone(types, kind)};
}

// Only lists can hold what nothing is known of, so it lies in lists alone: how many, `rows.append([])` one.
std::optional<std::size_t> listsAroundNothing(const WaitingKind& kind) {
    std::size_t lists = 0;
    const WaitingKind* inside = &kind;
    while (inside->known == Known::list) {
        ++lists;
        inside = &inside->parts.front();
    }
    return inside->known == Known::nothing ? std::optional(lists) : std::nullopt;
}

diagnostics::Help writeItsType(std::string_view name, std::size_t listsInside) {
    std::string element = "f64";
    for (std::size_t list = 0; list < listsInside; ++list) {
        element = std::format("List[{}]", element);
    }
    return {.text = std::format("write its type, as in `{}: List[{}] = []`", name, element)};
}

// The type at a place inside a list's element, by the parts leading to it; a list's one part is its element.
Type typeAt(const program::TypeTable& types, Type element, const std::vector<std::uint32_t>& path) {
    for (const std::uint32_t part : path) {
        element = types.isList(element) ? types.shape(element).element : types.shape(element).parts[part];
    }
    return element;
}

} // namespace

// Whether a written list says too little to have a type, so a variable it is given to waits.
bool BodyChecker::leavesWaiting(const Operand& value) {
    return value.kind == OperandKind::writtenList && elementOf(value).known != Known::type;
}

WaitingKind BodyChecker::elementOf(const Operand& list) {
    program::TypeTable& types = context.program.types;
    return settled(types, kindOf(types, {&list}, defaultType(list)).parts.front());
}

void BodyChecker::makeWaitingList(base::NameId name, base::Span nameSpan, const Operand& list) {
    WaitingList waiting{.name = nameSpan, .element = elementOf(list), .shapedAt = list.span};
    const program::InstructionId made = makeWaitingValue(waiting, list);
    const program::LocalId local = newLocal(name, body().instructions[made].type, nameSpan.start, LocalRole::variable);
    emit({.op = Op::writeLocal, .first = local.value, .second = made.value});
    waitingLists.emplace(local.value, std::move(waiting));
    noteListMade(local.value, nameSpan);
}

// `[]` or `[0, 0]` given to a waiting list, whose element's kind already counts it.
program::InstructionId BodyChecker::makeWaitingValue(WaitingList& waiting, const Operand& list) {
    std::vector<program::InstructionId> values;
    std::vector<std::uint32_t> path;
    for (const Operand& part : list.writtenParts) {
        values.push_back(emitWaiting(waiting, part, waiting.element, path));
    }
    const Type type = context.program.types.intern(
        {.kind = BuiltKind::list, .element = typeAlone(context.program.types, waiting.element)});
    const program::InstructionId made = makeListOf(values, type, list.span);
    waiting.lists.push_back(made);
    return made;
}

// A written value given to a waiting list, with the types it has for now: each tuple, list and number not settled yet
// is noted with its place in the element, `path`, and retyped once it is.
program::InstructionId BodyChecker::emitWaiting(WaitingList& waiting, const Operand& value, const WaitingKind& kind,
                                                std::vector<std::uint32_t>& path) {
    if (kind.known == Known::type) {
        return widened(value, kind.type, value.span);
    }
    if (value.kind == OperandKind::wholeNumber) {
        const program::InstructionId number = emitWritten(value);
        waiting.written.push_back({.made = number, .number = value, .path = path});
        return number;
    }
    std::vector<program::InstructionId> values;
    for (std::uint32_t part = 0; part < value.writtenParts.size(); ++part) {
        const std::uint32_t inKind = kind.known == Known::list ? 0 : part;
        path.push_back(inKind);
        values.push_back(emitWaiting(waiting, value.writtenParts[part], kind.parts[inKind], path));
        path.pop_back();
    }
    const Type type = typeAlone(context.program.types, kind);
    const program::InstructionId made =
        kind.known == Known::list ? makeListOf(values, type, value.span) : makeTupleOf(values, type);
    waiting.holders.push_back({.made = made, .path = path});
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

// A list whose type can't be known, told: its later uses are silent.
ErrorCause BodyChecker::breakWaiting(std::uint32_t local, ErrorCause told) {
    waitingLists.erase(local);
    brokenLocals.emplace(local, told);
    roles[local] = LocalRole::broken;
    return told;
}

// Reading an element settles the list as what its written numbers take alone, a List[i64] (the user's choice), and
// `list` with it; with nothing given yet, or only empty lists, there is no type to read, told.
std::optional<ErrorCause> BodyChecker::readWaiting(Operand& list, bool changed, base::Span span) {
    if (changed || !isWaiting(list)) {
        return std::nullopt;
    }
    const WaitingKind& element = waitingLists.at(list.id).element;
    if (const std::optional<std::size_t> lists = listsAroundNothing(element)) {
        const std::string_view name = context.textOf(list.span);
        return breakWaiting(list.id,
                            context.reportError(diagnostics::Kind::listTypeUnknown, span,
                                                std::format("`{}` is given {} before this, so its type is unknown here",
                                                            name, *lists == 0 ? "nothing" : "only empty lists"),
                                                {writeItsType(name, *lists)}));
    }
    settleList(list.id, typeAlone(context.program.types, element), span);
    list.type = typeOfLocal(list.id);
    return std::nullopt;
}

// A list read whole, by a move, a copy or a loop, its type then the one it settled as.
std::optional<ErrorCause> BodyChecker::settleWhole(Operand& list) {
    if (const std::optional<ErrorCause> told = readWaiting(list, false, list.span)) {
        return told;
    }
    if (list.kind == OperandKind::local) {
        list.type = typeOfLocal(list.id);
    }
    return std::nullopt;
}

// Whether the list still waits once its elements are given this too. One that disagrees settles it as what it was
// before, left to the caller to tell; where that has no type, it is told here.
std::expected<bool, ErrorCause> BodyChecker::waitsAfter(std::uint32_t local, const WaitingKind& given,
                                                        const Operand& value) {
    WaitingList& waiting = waitingLists.at(local);
    program::TypeTable& types = context.program.types;
    const std::optional<WaitingKind> both = together(context, waiting.element, given);
    if (!both) {
        if (const std::optional<std::size_t> lists = listsAroundNothing(waiting.element)) {
            std::string held = "a list";
            for (std::size_t list = 0; list < *lists; ++list) {
                held += " of lists";
            }
            const std::string message =
                std::format("`{}` became {} on line {}, but this is {}",
                            context.names.text(body().locals[program::LocalId{.value = local}].name), held,
                            context.lineOf(waiting.shapedAt.start), describeOperand(value));
            return std::unexpected(
                breakWaiting(local, context.reportError(diagnostics::Kind::mismatchedTypes, value.span, message)));
        }
        settleList(local, typeAlone(types, waiting.element), waiting.shapedAt);
        return false;
    }
    WaitingKind now = settled(types, *both);
    if (now.known == Known::type) {
        settleList(local, now.type, value.span);
        return false;
    }
    if (now != waiting.element) {
        waiting.element = std::move(now);
        waiting.shapedAt = value.span;
        // Read whole while it waits, as `print` does, it has the type it would have alone.
        body().locals[program::LocalId{.value = local}].type =
            types.intern({.kind = BuiltKind::list, .element = typeAlone(types, waiting.element)});
    }
    return true;
}

// A value given to a waiting list, by `append` or `xs[i] = v`: one saying too little leaves it waiting and gives its
// instruction, with the type it has for now; anything else settles it, giving none.
std::expected<std::optional<program::InstructionId>, ErrorCause> BodyChecker::giveWaiting(std::uint32_t local,
                                                                                          const Operand& value) {
    if (!isEmptyList(value)) {
        if (const std::expected<void, ErrorCause> isOne = isValue(value); !isOne) {
            return std::unexpected(isOne.error());
        }
        if (const std::optional<std::string> why = notListedYet(context.program.types, defaultType(value))) {
            return std::unexpected(context.reportError(diagnostics::Kind::notBuiltYet, value.span, *why));
        }
    }
    const std::expected<bool, ErrorCause> waits =
        waitsAfter(local, kindOf(context.program.types, {&value}, defaultType(value)), value);
    if (!waits) {
        return std::unexpected(waits.error());
    }
    if (!*waits) {
        return std::nullopt;
    }
    WaitingList& waiting = waitingLists.at(local);
    std::vector<std::uint32_t> path;
    return emitWaiting(waiting, value, waiting.element, path);
}

// A waiting list moved to a place of a written type takes that one, if what it was given can.
void BodyChecker::settleAs(std::uint32_t local, Type declared, base::Span at) {
    const Type element = context.program.types.shape(declared).element;
    if (together(context, waitingLists.at(local).element, {.known = Known::type, .type = element})) {
        settleList(local, element, at);
    }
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
    for (const WaitingList::Holder& holder : waiting.holders) {
        body().instructions[holder.made].type = typeAt(context.program.types, element, holder.path);
    }
    for (const WaitingList::Written& written : waiting.written) {
        retypeWritten(written.made, written.number, typeAt(context.program.types, element, written.path), local);
    }
}

// A written whole number given while the list waited, now of its place's type, checked as one written there would be.
void BodyChecker::retypeWritten(program::InstructionId id, const Operand& number, Type type, std::uint32_t local) {
    if (!context.takesWritten(type, OperandKind::wholeNumber)) {
        context.reportError(diagnostics::Kind::mismatchedTypes, number.span, becameText(local, number));
        return;
    }
    program::Instruction& instruction = body().instructions[id];
    if (isWhole(type)) {
        const std::string help = std::format("line {} makes `{}` {}", context.lineOf(settledLists.at(local).start),
                                             context.names.text(body().locals[program::LocalId{.value = local}].name),
                                             describe(typeOfLocal(local)));
        reportIfOutside(number, type, {{.text = help}});
        instruction.type = type;
        return;
    }
    if (type == Type::f32 && tooLargeForF32({&number})) {
        reportTooLarge(number.span, type);
    } else if (type == Type::f64 && std::isinf(asDouble(number))) {
        reportTooLarge(number.span, type);
    }
    const double value = type == Type::f32 ? asF32(number) : asDouble(number);
    instruction.op = Op::decimal;
    instruction.type = type;
    instruction.first = context.program.decimals.push(value).value;
}

// At the body's end, written whole numbers nothing settled are i64s; a list given nothing, or only empty ones, has no
// type.
void BodyChecker::settleWaitingLists() {
    while (!waitingLists.empty()) {
        const auto first = waitingLists.begin();
        const WaitingList& waiting = first->second;
        const std::optional<std::size_t> lists = listsAroundNothing(waiting.element);
        if (!lists) {
            settleList(first->first, typeAlone(context.program.types, waiting.element), waiting.name);
            continue;
        }
        const std::string_view name = context.textOf(waiting.name);
        context.reportError(diagnostics::Kind::listTypeUnknown, waiting.name,
                            std::format("`{}` is {}, so its type is unknown", name,
                                        *lists == 0 ? "never given anything" : "given only empty lists"),
                            {writeItsType(name, *lists)});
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
