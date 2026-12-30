// `results := []`, an empty list waiting for its type (the user's rule, docs/design/lists.md), and one given only
// written whole numbers, alone or in rows and tuples, `v := [0, 0]` or `grid.append([0, 0])` (the user's choices): each
// number takes the type its place meets first, also one changed inside a row, `grid[0][1] = 2.5`. What was emitted
// meanwhile takes its type in place, so the cost grows
// with what the list is given, never with the body. A read, or nothing more, makes those numbers i64s.

#include "check/checker.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <ranges>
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

// What two branches' lists are, taken as one; none if their types differ. Unlike a value given later, what has a type
// already was made as that type, so nothing widens.
std::optional<WaitingKind> sharedByBranches(const Context& context, const WaitingKind& one, const WaitingKind& other) {
    if (one == other || other.known == Known::nothing) {
        return one;
    }
    if (one.known == Known::nothing) {
        return other;
    }
    if (one.known == Known::whole || other.known == Known::whole) {
        const WaitingKind& typed = one.known == Known::whole ? other : one;
        const bool takes = typed.known == Known::type && context.takesWritten(typed.type, OperandKind::wholeNumber);
        return takes ? std::optional(typed) : std::nullopt;
    }
    WaitingKind both = opened(context.program.types, one);
    const WaitingKind parts = opened(context.program.types, other);
    if (both.known != parts.known || both.names != parts.names || both.parts.empty() ||
        both.parts.size() != parts.parts.size()) {
        return std::nullopt;
    }
    for (std::size_t part = 0; part < both.parts.size(); ++part) {
        const std::optional<WaitingKind> met = sharedByBranches(context, both.parts[part], parts.parts[part]);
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

// Only lists can hold what nothing is known of, so it lies in lists alone: how many, two after `rows.append([])`.
std::optional<std::size_t> listsAroundNothing(const WaitingKind& kind) {
    std::size_t lists = 0;
    const WaitingKind* inside = &kind;
    while (inside->known == Known::list) {
        ++lists;
        inside = &inside->parts.front();
    }
    return inside->known == Known::nothing ? std::optional(lists) : std::nullopt;
}

diagnostics::Help writeItsType(std::string_view name, std::size_t lists) {
    std::string type = "f64";
    for (std::size_t list = 0; list < lists; ++list) {
        type = std::format("List[{}]", type);
    }
    return {.text = std::format("write its type, as in `{}: {} = []`", name, type)};
}

// The type at a place inside a list, by the parts leading to it; a list's one part is its element.
Type typeAt(const program::TypeTable& types, Type list, const std::vector<std::uint32_t>& path) {
    Type type = list;
    for (const std::uint32_t part : path) {
        type = types.isList(type) ? types.shape(type).element : types.shape(type).parts[part];
    }
    return type;
}

// What is known of that place, each tuple or list with a type on the way opened into its parts.
WaitingKind& kindAt(const program::TypeTable& types, WaitingKind& list, const std::vector<std::uint32_t>& path) {
    WaitingKind* kind = &list;
    for (const std::uint32_t part : path) {
        *kind = opened(types, *kind);
        kind = &kind->parts.at(part);
    }
    return *kind;
}

// What is known of a list still waiting, as a list written in place that says as much.
Operand asWritten(program::TypeTable& types, const WaitingKind& kind, base::Span span) {
    if (kind.known == Known::whole) {
        return {.kind = OperandKind::wholeNumber, .span = span};
    }
    const bool isList = kind.known == Known::list;
    if (!isList && kind.known != Known::tuple) {
        return {.kind = OperandKind::value, .span = span, .type = typeAlone(types, kind)};
    }
    Operand written = {.kind = isList ? OperandKind::writtenList : OperandKind::writtenTuple,
                       .span = span,
                       .type = listsAroundNothing(kind) ? Type::nothing : typeAlone(types, kind)};
    for (const WaitingKind& part : kind.parts) {
        if (part.known != Known::nothing) {
            written.writtenParts.push_back(asWritten(types, part, span));
        }
    }
    return written;
}

} // namespace

// Whether a written list says too little to have a type, so a variable it is given to waits.
bool BodyChecker::leavesWaiting(const Operand& value) {
    // An empty struct in it, `[Stack()]`, waits for no later line yet.
    return value.kind == OperandKind::writtenList && !value.clashes && !holdsEmptyStruct(value) &&
           writtenKind(value).known != Known::type;
}

WaitingKind BodyChecker::writtenKind(const Operand& value) {
    program::TypeTable& types = context.program.types;
    return settled(types, kindOf(types, {&value}, defaultType(value)));
}

// A list still waiting as one written at `span` that says as much.
Operand BodyChecker::writtenSoFar(std::uint32_t local, base::Span span) {
    return asWritten(context.program.types, waitingLists.at(local).kind, span);
}

// The type a list has if nothing more is given; none while nothing says what it holds.
std::optional<Type> BodyChecker::knownAlone(const WaitingKind& kind) {
    return listsAroundNothing(kind) ? std::nullopt : std::optional(typeAlone(context.program.types, kind));
}

void BodyChecker::makeWaitingList(base::NameId name, base::Span nameSpan, const Operand& list) {
    const program::LocalId local = addWaitingList(name, nameSpan, list);
    context.scopes.define(name, {.kind = BindingKind::local, .id = local.value, .definedAt = nameSpan.start});
}

// Its variable, not yet in scope.
program::LocalId BodyChecker::addWaitingList(base::NameId name, base::Span nameSpan, const Operand& list) {
    WaitingList waiting{.name = nameSpan, .kind = writtenKind(list), .shapedAt = list.span};
    std::vector<std::uint32_t> path;
    const program::InstructionId made = emitWaiting(waiting, list, waiting.kind, path);
    const program::LocalId local = addLocal(name, body().instructions[made].type, LocalRole::variable);
    emit({.op = Op::writeLocal, .first = local.value, .second = made.value});
    waitingLists.emplace(local.value, std::move(waiting));
    noteListMade({.local = local.value}, nameSpan);
    return local;
}

// A written value given to a waiting list, with the types it has for now: each tuple, list and number not settled yet
// is noted with its place in the list, `path`, and retyped once it is.
program::InstructionId BodyChecker::emitWaiting(WaitingList& waiting, const Operand& value, const WaitingKind& kind,
                                                std::vector<std::uint32_t>& path) {
    if (kind.known == Known::type) {
        return own(value, kind.type, MovedInto::writtenList);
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
    waiting.typed.push_back({.made = made, .path = path});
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

// The arguments, each list still waiting that is given as a `List[T]` made one written in place: both take the type `T`
// becomes.
OrderedArguments BodyChecker::waitingAsWritten(const FunctionInfo& called, OrderedArguments arguments) {
    std::size_t next = 0;
    for (std::size_t index = 0; index < arguments.given.size(); ++index) {
        if (!arguments.given[index]) {
            continue;
        }
        Operand& value = arguments.values[next++];
        const std::optional<Type> pattern = called.parameterPatterns[index];
        if (pattern && context.program.types.isList(*pattern) && isWaiting(value)) {
            Operand written = asWritten(context.program.types, waitingLists.at(value.id).kind, value.span);
            written.argumentName = value.argumentName;
            written.argumentNameSpan = value.argumentNameSpan;
            value = std::move(written);
        }
    }
    return arguments;
}

// Each list still waiting that is given as a `List[T]` takes the type the whole call says. Where it says none, the list
// is left to be read as any is.
void BodyChecker::settleBlankLists(const FunctionInfo& called, OrderedArguments& arguments) {
    if (called.blanks.empty() ||
        std::ranges::none_of(arguments.values, [&](const Operand& value) { return isWaiting(value); })) {
        return;
    }
    const std::optional<std::vector<Type>> blanks = solvedBlanks(called, waitingAsWritten(called, arguments));
    if (!blanks) {
        return;
    }
    std::size_t next = 0;
    for (std::size_t index = 0; index < arguments.given.size(); ++index) {
        if (!arguments.given[index]) {
            continue;
        }
        Operand& value = arguments.values[next++];
        const std::optional<Type> pattern = called.parameterPatterns[index];
        if (!pattern || !context.program.types.isList(*pattern) || !isWaiting(value)) {
            continue;
        }
        // A struct's field may leave its `T` unsaid, `Stack(xs)`.
        if (called.builds && listsAroundNothing(waitingLists.at(value.id).kind) &&
            context.holdsBlank(called, context.replaced(*pattern, Context::placeholdersOf(called), *blanks))) {
            waitWithStruct(called, value, *pattern);
            continue;
        }
        const Type settled = context.replaced(*pattern, Context::placeholdersOf(called), *blanks);
        if (!context.holdsBlank(called, settled)) {
            settleAs(value.id, settled, value.span);
            value.type = typeOfLocal(value.id);
        }
    }
}

void BodyChecker::noteWaitingRead(std::uint32_t local, program::InstructionId read) {
    if (const auto found = waitingLists.find(local); found != waitingLists.end()) {
        found->second.typed.push_back({.made = read});
    }
}

// Where a value read lies in a list still waiting, as the instructions before it say; none for any other.
std::optional<WaitingPlace> BodyChecker::waitingPlace(const Operand& value) {
    if (isWaiting(value)) {
        return WaitingPlace{.local = value.id};
    }
    // A variable's part lies in no such list, and its read may have been taken back (readPart).
    if (waitingLists.empty() || value.kind != OperandKind::value || value.placeLocal) {
        return std::nullopt;
    }
    WaitingPlace place = {};
    const program::Instruction* from = &body().instructions[program::InstructionId{.value = value.id}];
    while (from->op == Op::listElement || from->op == Op::tuplePart) {
        place.path.push_back(from->op == Op::tuplePart ? from->second : 0);
        from = &body().instructions[program::InstructionId{.value = from->first}];
    }
    if (from->op != Op::readLocal || !waitingLists.contains(from->first)) {
        return std::nullopt;
    }
    std::ranges::reverse(place.path);
    place.local = from->first;
    return place;
}

// An element, or a part of one, of a list still waiting is one about to be changed: a read would have settled it.
void BodyChecker::noteChangedElement(const Operand& element) {
    if (std::optional<WaitingPlace> place = waitingPlace(element)) {
        waitingLists.at(place->local).typed.push_back({.made = {.value = element.id}, .path = std::move(place->path)});
    }
}

// A look at an element of a waiting list has its type.
void BodyChecker::noteWaitingLook(program::LocalId look, const Operand& element) {
    if (std::optional<WaitingPlace> place = waitingPlace(element)) {
        waitingLists.at(place->local).looks.push_back({.look = look, .path = std::move(place->path)});
    }
}

// A window asked its length or printed, of a list still waiting, has the list's type: read at once, so that read is
// noted too.
void BodyChecker::noteWaitingWindow(Operand& look, const Operand& list, program::InstructionId made) {
    const std::optional<WaitingPlace> place = waitingPlace(list);
    if (!place) {
        return;
    }
    const program::InstructionId read = materialize(look, look.type);
    look.readAs = read.value;
    WaitingList& waiting = waitingLists.at(place->local);
    waiting.looks.push_back({.look = {.value = look.id}, .path = place->path});
    waiting.typed.push_back({.made = made, .path = place->path});
    waiting.typed.push_back({.made = read, .path = place->path});
}

// A list whose type can't be known, told: its later uses are silent.
ErrorCause BodyChecker::breakWaiting(std::uint32_t local, ErrorCause told) {
    waitingLists.erase(local);
    brokenLocals.emplace(local, told);
    roles[local] = LocalRole::broken;
    return told;
}

// Nothing given yet, or only empty lists: the list has no type to read, told at `span`.
ErrorCause BodyChecker::reportUnknownList(std::uint32_t local, std::size_t lists, base::Span span) {
    if (const std::optional<ErrorCause> broken = waitingLists.at(local).givenBroken) {
        return breakWaiting(local, *broken);
    }
    if (unnamedChoices.contains(local)) {
        return breakWaiting(local, reportUntypedChoice(local));
    }
    const std::string_view name = nameOfLocal(local);
    return breakWaiting(local,
                        context.reportError(diagnostics::Kind::listTypeUnknown, span,
                                            std::format("`{}` is given {} before this, so its type is unknown here",
                                                        name, lists == 1 ? "nothing" : "only empty lists"),
                                            {writeItsType(name, lists)}));
}

// `if c then [] else []` where nothing says what it holds.
diagnostics::Reported BodyChecker::reportUntypedChoice(std::uint32_t local) {
    return context.reportError(diagnostics::Kind::listTypeUnknown, unnamedChoices.at(local).span,
                               "these empty lists' type is unknown; write it, as in `xs: List[f64] = []`");
}

// Reading an element settles the list as what its written numbers take alone, a List[i64] (the user's choice), and
// `value`, the list or a place in it, with it; why it has no type to read, told.
std::optional<ErrorCause> BodyChecker::readWaiting(Operand& value, base::Span span) {
    const std::optional<WaitingPlace> place = waitingPlace(value);
    if (!place) {
        return std::nullopt;
    }
    const WaitingKind& kind = waitingLists.at(place->local).kind;
    if (const std::optional<std::size_t> lists = listsAroundNothing(kind)) {
        return reportUnknownList(place->local, *lists, span);
    }
    settleList(place->local, typeAlone(context.program.types, kind), span);
    value.type = typeAt(context.program.types, typeOfLocal(place->local), place->path);
    return std::nullopt;
}

bool BodyChecker::holdsUnknown(const Operand& value) const {
    if (isWaiting(value)) {
        return listsAroundNothing(waitingLists.at(value.id).kind).has_value();
    }
    const std::optional<Type> type = typeOf(value);
    return type && context.program.types.isList(*type) && isOfUnknownType(context.program.types.shape(*type).element);
}

// `rows[0]` at the cursor in `rows[0].appendd(1)`, the rows known to be lists and nothing more: the name is the
// mistake, not that nothing is known.
bool BodyChecker::callsUnknownOnRow(const Operand& list) const {
    if (!isWaiting(list) || listsAroundNothing(waitingLists.at(list.id).kind).value_or(0) < 2) {
        return false;
    }
    return context.node(cursor + 1).kind == parse::NodeKind::dotName &&
           context.node(cursor + 2).kind == parse::NodeKind::callStart &&
           !isListMethod(context.names.text(context.nameAt(cursor + 1)));
}

// `rows[0]` in `rows[0][1] = 2.5`, `rows[0].append(1)` or `rows[0].len()` is no read, but with nothing known of it
// there is nothing to change or ask in it, told.
std::optional<ErrorCause> BodyChecker::changeInside(const Operand& list, base::Span span) {
    std::optional<WaitingPlace> place = waitingPlace(list);
    if (!place) {
        return std::nullopt;
    }
    place->path.push_back(0);
    WaitingKind kind = waitingLists.at(place->local).kind;
    if (kindAt(context.program.types, kind, place->path).known != Known::nothing) {
        return std::nullopt;
    }
    return reportUnknownList(place->local, place->path.size(), span);
}

// A list read whole, by a move, a copy or a loop, its type then the one it settled as.
std::optional<ErrorCause> BodyChecker::settleWhole(Operand& list) {
    if (const std::optional<ErrorCause> told = readWaiting(list, list.span)) {
        return told;
    }
    if (list.kind == OperandKind::local) {
        list.type = typeOfLocal(list.id);
    }
    return std::nullopt;
}

// Whether the list still waits once that place in it is given this too. One that disagrees settles it as what it was
// before, left to the caller to tell; where that has no type, it is told here.
std::expected<bool, ErrorCause> BodyChecker::waitsAfter(const WaitingPlace& place, const WaitingKind& given,
                                                        const Operand& value) {
    const std::uint32_t local = place.local;
    WaitingList& waiting = waitingLists.at(local);
    program::TypeTable& types = context.program.types;
    WaitingKind now = waiting.kind;
    WaitingKind& changed = kindAt(types, now, place.path);
    const std::optional<WaitingKind> both = together(context, changed, given);
    if (!both) {
        if (const std::optional<std::size_t> lists = listsAroundNothing(waiting.kind)) {
            std::string held = "a list";
            for (std::size_t list = 1; list < *lists; ++list) {
                held += " of lists";
            }
            const std::string message =
                std::format("`{}` became {} on line {}, but this is {}", nameOfLocal(local), held,
                            context.lineOf(waiting.shapedAt.start), describeOperand(value));
            return std::unexpected(
                breakWaiting(local, context.reportError(diagnostics::Kind::mismatchedTypes, value.span, message)));
        }
        settleList(local, typeAlone(types, waiting.kind), waiting.shapedAt);
        return false;
    }
    changed = *both;
    now = settled(types, std::move(now));
    if (now.known == Known::type) {
        settleList(local, now.type, value.span);
        return false;
    }
    if (now != waiting.kind) {
        waiting.kind = std::move(now);
        waiting.shapedAt = value.span;
        // Read whole while it waits, as `print` does, it has the type it would have alone.
        setWaitingType(local, waiting, typeAlone(types, waiting.kind));
    }
    return true;
}

// A value given to a place in a waiting list, by `append` or `xs[i] = v`: one saying too little leaves it waiting and
// gives its instruction, with the type it has for now; anything else settles it, giving none.
std::expected<std::optional<program::InstructionId>, ErrorCause> BodyChecker::giveWaiting(const WaitingPlace& place,
                                                                                          const Operand& value) {
    if (!isEmptyList(value) || value.clashes || holdsEmptyStruct(value)) {
        if (const std::expected<void, ErrorCause> isOne = isValue(value); !isOne) {
            return std::unexpected(isOne.error());
        }
        if (const std::optional<std::string> why = notListedYet(context.program.types, defaultType(value))) {
            return std::unexpected(context.reportError(diagnostics::Kind::notBuiltYet, value.span, *why));
        }
    }
    const std::expected<bool, ErrorCause> waits =
        waitsAfter(place, kindOf(context.program.types, {&value}, defaultType(value)), value);
    if (!waits) {
        return std::unexpected(waits.error());
    }
    if (!*waits) {
        return std::nullopt;
    }
    return emitGiven(place, value);
}

// The value given to that place, which already counts it.
program::InstructionId BodyChecker::emitGiven(const WaitingPlace& place, const Operand& value) {
    WaitingList& waiting = waitingLists.at(place.local);
    WaitingKind list = waiting.kind;
    std::vector<std::uint32_t> path = place.path;
    return emitWaiting(waiting, value, kindAt(context.program.types, list, place.path), path);
}

// A waiting list moved to a place of a written type takes that one, if what it was given can.
void BodyChecker::settleAs(std::uint32_t local, Type declared, base::Span at) {
    if (together(context, waitingLists.at(local).kind, {.known = Known::type, .type = declared})) {
        settleList(local, declared, at);
    }
}

void BodyChecker::settleList(std::uint32_t local, Type list, base::Span at) {
    const auto found = waitingLists.find(local);
    const WaitingList waiting = std::move(found->second);
    waitingLists.erase(found);
    settledLists.emplace(local, at);
    const program::TypeTable& types = context.program.types;
    setWaitingType(local, waiting, list);
    for (const WaitingList::Typed& typed : waiting.typed) {
        const Type type = typeAt(types, list, typed.path);
        body().instructions[typed.made].type = type;
        noteStandIns(type, typed.made, std::nullopt);
    }
    for (const WaitingList::Look& look : waiting.looks) {
        const Type type = typeAt(types, list, look.path);
        body().locals[look.look].type = type;
        noteStandIns(type, std::nullopt, look.look.value);
    }
    for (const WaitingList::Written& written : waiting.written) {
        retypeWritten(written.made, written.number, typeAt(types, list, written.path), local);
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
        // One returned as written has no name.
        const bool hasName = body().locals[program::LocalId{.value = local}].name != base::NameId{};
        const std::string help =
            std::format("line {} makes {} {}", context.lineOf(settledLists.at(local).start),
                        hasName ? std::format("`{}`", nameOfLocal(local)) : "this", describe(typeOfLocal(local)));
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
        const std::optional<std::size_t> lists = listsAroundNothing(waiting.kind);
        if (!lists) {
            settleList(first->first, typeAlone(context.program.types, waiting.kind), waiting.name);
            continue;
        }
        if (waiting.givenBroken) {
            waitingLists.erase(first);
            continue;
        }
        if (unnamedChoices.contains(first->first)) {
            reportUntypedChoice(first->first);
            waitingLists.erase(first);
            continue;
        }
        const std::string_view name = context.textOf(waiting.name);
        context.reportError(diagnostics::Kind::listTypeUnknown, waiting.name,
                            std::format("`{}` is {}, so its type is unknown", name,
                                        *lists == 1 ? "never given anything" : "given only empty lists"),
                            {writeItsType(name, *lists)});
        waitingLists.erase(first);
    }
}

void BodyChecker::setWaitingType(std::uint32_t local, const WaitingList& waiting, Type type) {
    body().locals[program::LocalId{.value = local}].type = type;
    noteStandIns(type, std::nullopt, local);
    for (const std::uint32_t other : waiting.inOtherBranches) {
        body().locals[program::LocalId{.value = other}].type = type;
        noteStandIns(type, std::nullopt, other);
    }
}

// What a name is after an `if`, each branch's value, a list or any other, taken as one; none if their types differ.
std::optional<BodyChecker::BranchesKind> BodyChecker::kindOfBranches(const std::vector<Binding>& branches) {
    program::TypeTable& types = context.program.types;
    // Structs waiting in some of them are of one type after the `if`.
    for (const Binding& branch : branches) {
        if (!waitingLists.contains(branch.id) && !waitingLists.contains(branches.front().id)) {
            const base::Span at = {.start = branch.definedAt, .length = 0};
            settleTogether(typeOfLocal(branches.front().id), typeOfLocal(branch.id), at);
        }
    }
    std::optional<BranchesKind> together;
    for (const Binding& branch : branches) {
        const auto waiting = waitingLists.find(branch.id);
        const bool waits = waiting != waitingLists.end();
        const WaitingKind kind =
            waits ? waiting->second.kind : WaitingKind{.known = Known::type, .type = typeOfLocal(branch.id)};
        const auto settledAt = settledLists.find(branch.id);
        const base::Span at = waits                             ? waiting->second.shapedAt
                              : settledAt != settledLists.end() ? settledAt->second
                                                                : base::Span{.start = branch.definedAt, .length = 0};
        if (!together) {
            together = {.kind = kind, .at = at};
            continue;
        }
        std::optional<WaitingKind> shared = sharedByBranches(context, together->kind, kind);
        if (!shared) {
            return std::nullopt;
        }
        *shared = settled(types, std::move(*shared));
        if (*shared != together->kind) {
            together = {.kind = std::move(*shared), .at = at};
        }
    }
    const Type type = typeAlone(types, together->kind);
    together->keepsNumbers = std::ranges::none_of(branches, [&](const Binding& branch) {
        const auto waiting = waitingLists.find(branch.id);
        return waiting != waitingLists.end() &&
               std::ranges::any_of(waiting->second.written, [&](const WaitingList::Written& number) {
                   return typeAt(types, type, number.path) != Type::i64;
               });
    });
    return together;
}

// The branches' lists still waiting become one under the first's local, or take the type the branches settle.
void BodyChecker::settleBranches(const std::vector<Binding>& branches, const BranchesKind& together) {
    if (together.kind.known == Known::type) {
        for (const Binding& branch : branches) {
            if (waitingLists.contains(branch.id)) {
                settleList(branch.id, together.kind.type, together.at);
            }
        }
        return;
    }
    WaitingList& first = waitingLists.at(branches.front().id);
    for (const Binding& branch : branches | std::views::drop(1)) {
        WaitingList& other = waitingLists.at(branch.id);
        first.typed.append_range(std::move(other.typed));
        first.looks.append_range(std::move(other.looks));
        first.written.append_range(std::move(other.written));
        first.inOtherBranches.push_back(branch.id);
        first.inOtherBranches.append_range(other.inOtherBranches);
        first.givenBroken = first.givenBroken ? first.givenBroken : other.givenBroken;
        waitingLists.erase(branch.id);
    }
    first.kind = together.kind;
    first.shapedAt = together.at;
    setWaitingType(branches.front().id, first, typeAlone(context.program.types, first.kind));
}

// Another branch's line for the name is wrong, so whether these are ever given anything isn't known: silent too.
void BodyChecker::breakEmptyLists(const std::vector<Binding>& branches, const ErrorCause& told) {
    for (const Binding& branch : branches) {
        const auto waiting = waitingLists.find(branch.id);
        if (waiting != waitingLists.end() && listsAroundNothing(waiting->second.kind)) {
            breakWaiting(branch.id, told);
        }
    }
}

// A later use disagreeing with what settled the list, naming both lines.
std::string BodyChecker::becameText(std::uint32_t local, const Operand& value) {
    const program::Local& list = body().locals[program::LocalId{.value = local}];
    return std::format("`{}` became {} on line {}, but this is {}", nameOfLocal(local), describe(list.type),
                       context.lineOf(settledLists.at(local).start), describeOperand(value));
}

} // namespace check
