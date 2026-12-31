// Lists so far (docs/design/lists.md): written with their elements, read by position, `last` and `len`. Their other
// uses wait for later steps of ROADMAP.md and say so.

#include "check/checker.h"
#include "check/suggest.h"

#include <algorithm>
#include <array>
#include <format>
#include <optional>
#include <stdexcept>

namespace check {

using program::BuiltKind;
using program::Op;
using program::Type;

std::optional<std::string> notListedYet(const program::TypeTable& types, Type type) {
    if (program::isNumber(type) || type == Type::boolean || !program::isBuilt(type)) {
        return std::nullopt;
    }
    switch (types.shape(type).kind) {
    case BuiltKind::list:
        return std::nullopt;
    case BuiltKind::interval:
        return "a list of intervals isn't built yet";
    case BuiltKind::range:
        return "a list of ranges isn't built yet";
    case BuiltKind::function:
    case BuiltKind::signature:
        return "a list of functions isn't built yet";
    case BuiltKind::tuple:
    case BuiltKind::structure:
        return std::nullopt;
    case BuiltKind::nothing:
        break;
    }
    return "a list of these isn't built yet";
}

// `[1, 2.5]`: the elements share one type, as the sides of a sum do, a written number taking the others'.
Operand BodyChecker::list(base::Span closeSpan) {
    std::vector<Operand> elements;
    while (operands.back().kind != OperandKind::listStart) {
        elements.insert(elements.begin(), asValue(pop()));
    }
    const base::Span span = joined(pop().span, closeSpan);
    return listOf(std::move(elements), span);
}

Operand BodyChecker::listOf(std::vector<Operand> elements, base::Span span) {
    if (elements.empty()) {
        return {.kind = OperandKind::writtenList, .span = span, .type = Type::nothing};
    }
    // Each element is checked, so each mistake is told; the first one's cause is the list's.
    std::optional<ErrorCause> broken;
    for (Operand& element : elements) {
        // An empty list, or a `Stack()`, takes the others' type.
        if (hasNoType(element)) {
            continue;
        }
        if (element.kind == OperandKind::error) {
            broken = broken.value_or(causeOf(element));
        } else if (const std::expected<void, ErrorCause> value = isValue(element); !value) {
            broken = broken.value_or(value.error());
        } else if (const std::optional<std::string> why = notListedYet(context.program.types, defaultType(element))) {
            const ErrorCause told = context.reportError(diagnostics::Kind::notBuiltYet, element.span, *why);
            broken = broken.value_or(told);
        } else if (const std::optional<ErrorCause> told = mayOwn(element, "", std::nullopt)) {
            broken = broken.value_or(*told);
        }
    }
    if (broken) {
        return Operand::broken(*broken, span);
    }
    // `[[]]` has no type alone either, and takes the one it meets.
    const bool rowClashes = std::ranges::any_of(elements, &Operand::clashes);
    if (!rowClashes && std::ranges::all_of(elements, [&](const Operand& element) { return hasNoType(element); })) {
        return {
            .kind = OperandKind::writtenList, .span = span, .type = Type::nothing, .writtenParts = std::move(elements)};
    }
    std::vector<const Operand*> values;
    for (const Operand& value : elements) {
        values.push_back(&value);
    }
    const std::optional<Type> element = sharedElement(values);
    // Made when it meets a type; a variable's value is read now, where it is written.
    Operand list = {.kind = OperandKind::writtenList, .span = span, .type = Type::nothing, .clashes = !element};
    if (element) {
        list.type = context.program.types.intern({.kind = BuiltKind::list, .element = *element});
    }
    for (const Operand& value : elements) {
        list.writtenParts.push_back(readNow(value, MovedInto::writtenList));
    }
    return list;
}

// The one type a list's elements take, as the sides of a sum do; written tuples and rows share theirs part by part, so
// `[(0, 1.5), (1.5, 0)]` holds pairs of decimals. None when they clash.
std::optional<Type> BodyChecker::sharedElement(const std::vector<const Operand*>& values) {
    if (std::ranges::any_of(values, &Operand::clashes)) {
        return std::nullopt;
    }
    program::TypeTable& types = context.program.types;
    // Those with a type of their own first, as theirs may be the one shared; an empty list takes the others'.
    std::vector<BlankArgument> typedFirst;
    for (const bool empty : {false, true}) {
        for (const Operand* value : values) {
            if (hasNoType(*value) == empty) {
                typedFirst.push_back({.parameter = 0,
                                      .value = value,
                                      .type = defaultType(*value),
                                      .span = value->span,
                                      .rule = BlankRule::meets});
            }
        }
    }
    if (const std::optional<Type> shared = sharedType(typedFirst)) {
        return shared;
    }
    const auto all = [&](auto&& is) {
        return std::ranges::all_of(values, [&](const Operand* value) { return is(*value); });
    };
    if (all([](const Operand& value) { return value.kind == OperandKind::writtenList; })) {
        std::vector<const Operand*> elements;
        for (const Operand* list : values) {
            for (const Operand& element : list->writtenParts) {
                elements.push_back(&element);
            }
        }
        const std::optional<Type> element = sharedElement(elements);
        return element ? std::optional(types.intern({.kind = BuiltKind::list, .element = *element})) : std::nullopt;
    }
    const std::size_t count = values.front()->writtenParts.size();
    if (!all([&](const Operand& value) {
            return value.kind == OperandKind::writtenTuple && types.isTuple(value.type) &&
                   value.writtenParts.size() == count;
        })) {
        return std::nullopt;
    }
    program::BuiltType tuple = {.kind = BuiltKind::tuple};
    for (const Operand* value : values) {
        const std::vector<base::NameId>& names = types.shape(value->type).names;
        if (tuple.names.empty()) {
            tuple.names = names;
        } else if (!names.empty() && names != tuple.names) {
            return std::nullopt;
        }
    }
    for (std::size_t part = 0; part < count; ++part) {
        std::vector<const Operand*> parts;
        for (const Operand* value : values) {
            parts.push_back(&value->writtenParts[part]);
        }
        const std::optional<Type> shared = sharedElement(parts);
        if (!shared) {
            return std::nullopt;
        }
        tuple.parts.push_back(*shared);
    }
    return types.intern(std::move(tuple));
}

// The list of these elements, each widened to the element type of `type`, a list type; a list variable's is moved in.
program::InstructionId BodyChecker::makeList(const std::vector<Operand>& elements, Type type, base::Span span) {
    const Type element = context.program.types.shape(type).element;
    std::vector<program::InstructionId> values;
    for (const Operand& part : elements) {
        values.push_back(own(part, element, MovedInto::writtenList));
    }
    return makeListOf(values, type, span);
}

program::InstructionId BodyChecker::makeListOf(const std::vector<program::InstructionId>& values, Type type,
                                               base::Span span) {
    const auto first = static_cast<std::uint32_t>(context.program.arguments.size());
    context.program.arguments.insert(context.program.arguments.end(), values.begin(), values.end());
    return emit({.op = Op::makeList,
                 .type = type,
                 .first = first,
                 .second = static_cast<std::uint32_t>(values.size()),
                 .at = span.start});
}

// Told at the first element that can't share the first one's type, nor give it its own; in a row, at the row's.
diagnostics::Reported BodyChecker::reportElementClash(const std::vector<Operand>& elements) {
    if (const auto row = std::ranges::find_if(elements, &Operand::clashes); row != elements.end()) {
        return reportElementClash(row->writtenParts);
    }
    const Operand& first =
        *std::ranges::find_if_not(elements, [&](const Operand& element) { return hasNoType(element); });
    const Operand* clashing = &elements.back();
    for (const Operand& element : elements) {
        if (!sharedElement({&first, &element})) {
            clashing = &element;
            break;
        }
    }
    return context.reportError(
        diagnostics::Kind::mismatchedTypes, clashing->span,
        std::format("a list's elements share one type, but this is {} and {} {}", describeOperand(*clashing),
                    &first == &elements.front() ? "the first" : "another", describeOperand(first)));
}

// A list whose elements share no type, given where `type` is expected: told at the first element that doesn't fit it,
// in a row at the row's.
diagnostics::Reported BodyChecker::reportElementMisfit(const Operand& list, Type type) {
    if (!context.program.types.isList(type)) {
        return reportElementClash(list.writtenParts);
    }
    const Type element = context.program.types.shape(type).element;
    const auto misfit =
        std::ranges::find_if_not(list.writtenParts, [&](const Operand& part) { return meets(part, element); });
    if (misfit->kind == OperandKind::writtenList && context.program.types.isList(element)) {
        return reportElementMisfit(*misfit, element);
    }
    return context.reportError(diagnostics::Kind::mismatchedTypes, misfit->span,
                               std::format("an element of {} is {}, but this is {}", describe(type), describe(element),
                                           describeOperand(*misfit)));
}

// `xs[i]`: one position, a whole number of any type, checked against the length when the program runs.
Operand BodyChecker::listElement(const Operand& list, const std::vector<Operand>& inside, base::Position at,
                                 base::Span span) {
    if (inside.size() > 1) {
        return Operand::broken(context.reportError(diagnostics::Kind::notBuiltYet, inside[1].span,
                                                   "positions in two directions, as in `grid[i, j]`, aren't built yet"),
                               span);
    }
    const Operand& position = inside.front();
    if (const std::expected<void, ErrorCause> fine = isPosition(position); !fine) {
        return Operand::broken(fine.error(), span);
    }
    const program::InstructionId listValue = materialize(list, list.type);
    const program::InstructionId index = materialize(position, defaultType(position));
    const Type element = context.program.types.shape(list.type).element;
    const Operand read = valueOperand(
        emit({.op = Op::listElement, .type = element, .first = listValue.value, .second = index.value, .at = at}),
        element, span);
    noteElementNamed(read);
    return read;
}

// A position in a list, `i` in `xs[i]` and `xs.remove(i)`: a whole number of any type, checked as the program runs.
std::expected<void, ErrorCause> BodyChecker::isPosition(const Operand& position) {
    if (position.kind == OperandKind::error) {
        return std::unexpected(causeOf(position));
    }
    if (const std::expected<void, ErrorCause> value = isValue(position); !value) {
        return value;
    }
    const bool whole = position.kind == OperandKind::wholeNumber || (!isConstant(position) && isWhole(position.type));
    if (!whole) {
        const bool decimal =
            position.kind == OperandKind::decimalNumber || (!isConstant(position) && isDecimal(position.type));
        std::vector<diagnostics::Help> help;
        if (decimal) {
            help.push_back({.text = "make it whole with `floor`, `round` or `trunc`"});
        }
        return std::unexpected(context.reportError(
            diagnostics::Kind::mismatchedTypes, position.span,
            std::format("a position is a whole number, but this is {}", describeOperand(position)), std::move(help)));
    }
    return {};
}

// `xs[i]`, or a part of it, `ps[i].position.x`: the element read from a list and the parts' numbers leading from it, as
// the instructions before the value say; none for a value that came from elsewhere.
std::optional<ElementPlace> BodyChecker::elementPlace(const Operand& value) {
    if (value.kind != OperandKind::value || value.placeLocal) {
        return std::nullopt;
    }
    ElementPlace place = {.read = {.value = value.id}};
    while (body().instructions[place.read].op == Op::tuplePart) {
        place.path.insert(place.path.begin(), body().instructions[place.read].second);
        place.read = {.value = body().instructions[place.read].first};
    }
    return body().instructions[place.read].op == Op::listElement ? std::optional(place) : std::nullopt;
}

// The variable holding the element, to ask whether it may change, `grid` for `grid[1][0]` and `ship` for
// `ship.points[0]`; or a value with no name.
Operand BodyChecker::holderOf(const ElementPlace& place, base::Span span) {
    const program::Instruction* from = &body().instructions[place.read];
    while (from->op == Op::listElement || from->op == Op::tuplePart) {
        from = &body().instructions[program::InstructionId{.value = from->first}];
    }
    if (from->op != Op::readLocal && from->op != Op::readPlace) {
        return {.kind = OperandKind::value, .span = span};
    }
    return {.kind = OperandKind::local, .span = span, .type = typeOfLocal(from->first), .id = from->first};
}

// The variable a value is, or is a part or an element of, if it may change.
std::optional<std::uint32_t> BodyChecker::changeableHolder(const Operand& value) {
    const std::optional<ElementPlace> element = elementPlace(value);
    const Operand holder = element ? holderOf(*element, value.span) : value;
    if (holder.kind != OperandKind::local && !holder.placeLocal) {
        return std::nullopt;
    }
    const std::uint32_t local = holder.placeLocal.value_or(holder.id);
    return roles[local] == LocalRole::variable && !unnamedChoices.contains(local) ? std::optional(local) : std::nullopt;
}

// Where a variable's value is: its own, or inside another's for a look, as `row` after `row := grid[1]`.
ListPlace BodyChecker::placeOfVariable(std::uint32_t local) {
    const auto look = lookPlaces.find(local);
    return look == lookPlaces.end() ? ListPlace{.variable = storageOf(local)} : look->second;
}

ListPlace BodyChecker::placeOfPart(const Place& place) {
    ListPlace part = placeOfVariable(place.local);
    part.path.append_range(place.path);
    return part;
}

// Where a list, or a value holding some, lies: a variable's, a part's or an element's; none for one with no name.
std::optional<ListPlace> BodyChecker::placeOfList(const Operand& list) {
    if (list.kind == OperandKind::local) {
        return placeOfVariable(list.id);
    }
    if (list.placeLocal) {
        return placeOfPart({.local = *list.placeLocal, .path = list.placePath});
    }
    if (list.kind != OperandKind::value) {
        return std::nullopt;
    }
    // Innermost first.
    std::vector<std::uint32_t> steps;
    const program::Instruction* from = &body().instructions[program::InstructionId{.value = list.id}];
    while (from->op == Op::listElement || from->op == Op::tuplePart) {
        steps.push_back(from->op == Op::tuplePart ? from->second : ListPlace::anElement);
        from = &body().instructions[program::InstructionId{.value = from->first}];
    }
    if (from->op != Op::readLocal && from->op != Op::readPlace) {
        return std::nullopt;
    }
    ListPlace place = placeOfVariable(from->first);
    if (from->op == Op::readPlace) {
        place.path.append_range(pathAt(from->second));
    }
    place.path.insert(place.path.end(), steps.rbegin(), steps.rend());
    return place;
}

// The place as it is written, `ship.points` or `pair[0]`, up to the first list it lies in: `grid` for `grid[1]`.
std::string BodyChecker::nameOfPlace(const ListPlace& place) {
    const program::Local& local = body().locals[program::LocalId{.value = place.variable}];
    return std::string(nameOfLocal(place.variable)) + nameOfParts(local.type, place.path);
}

// The parts leading from a value of the type as they are written, `.position.x` or `[0]`, up to the first list.
std::string BodyChecker::nameOfParts(Type type, std::span<const std::uint32_t> path) const {
    std::string name;
    for (const std::uint32_t part : path) {
        if (part == ListPlace::anElement) {
            break;
        }
        const program::BuiltType& shape = context.program.types.shape(type);
        name +=
            shape.names.empty() ? std::format("[{}]", part) : std::format(".{}", context.names.text(shape.names[part]));
        type = shape.parts[part];
    }
    return name;
}

// The local to change a list by, a variable's own or a look at a list inside one, `grid[0].append(1)`; or why it
// can't change size here, told.
std::expected<std::uint32_t, ErrorCause> BodyChecker::listToChange(const Operand& list, base::Span call,
                                                                   SizeChange change) {
    if (const std::optional<ErrorCause> told = refuseWindowResized(list)) {
        return std::unexpected(*told);
    }
    const std::expected<std::uint32_t, ErrorCause> variable = changeableLocal(list);
    if (!variable) {
        return variable;
    }
    if (const std::expected<void, ErrorCause> fine = refuseIfLooped(placeOfList(list).value(), call, change); !fine) {
        return std::unexpected(fine.error());
    }
    noteSizeChange(list, change, call);
    return list.kind == OperandKind::local ? *variable : lookAt(list);
}

// A nameless local lying where the value does: an element, a variable's part, or a part of an element.
std::uint32_t BodyChecker::lookAt(const Operand& value) {
    const Operand place = lookedAt(value);
    if (place.placePath.empty()) {
        return *place.placeLocal;
    }
    const program::LocalId local = addLocal({}, value.type, LocalRole::variable);
    body().locals[local].isLook = true;
    noteWaitingLook(local, value);
    lookPlaces.emplace(local.value, placeOfPart({.local = *place.placeLocal, .path = place.placePath}));
    lookHolders.emplace(local.value, place);
    emit({.op = Op::lookAtPart, .first = local.value, .second = *place.placeLocal, .third = addPath(place.placePath)});
    return local.value;
}

/*
 * The element as a local of its own lying in the list, as a `mut` parameter lies in its caller, so writing a part,
 * checking a struct again and giving a `mut` parameter its place work as on any variable's. Its position is the one
 * already read, so it is worked out once.
 */
Operand BodyChecker::lookedAt(const Operand& value) {
    const std::optional<ElementPlace> place = elementPlace(value);
    if (!place) {
        return value;
    }
    const program::Instruction read = body().instructions[place->read];
    const program::LocalId local = addLocal({}, read.type, LocalRole::variable);
    body().locals[local].isLook = true;
    noteWaitingLook(local, {.kind = OperandKind::value, .span = value.span, .id = place->read.value});
    const Type listType = body().instructions[program::InstructionId{.value = read.first}].type;
    const Operand list = {.kind = OperandKind::value, .span = value.span, .type = listType, .id = read.first};
    if (std::optional<ListPlace> element = placeOfList(list)) {
        element->path.push_back(ListPlace::anElement);
        lookPlaces.emplace(local.value, std::move(*element));
    }
    lookHolders.emplace(local.value, list);
    elementLooks.emplace(local.value, *elementOf(value));
    emit({.op = Op::lookAtElement, .first = local.value, .second = read.first, .third = read.second, .at = read.at});
    Operand look = value;
    look.placeLocal = local.value;
    look.placePath = place->path;
    return look;
}

// `xs[i] = v`, `xs[i] += v` or `ps[i].x = v`: the read stands for it in `+=`; the list is a variable that may change.
void BodyChecker::assignElement(std::uint32_t node, const Operand& target, const ElementPlace& place,
                                const Operand& value) {
    if (!changeableLocal(target)) {
        return;
    }
    Operand element = target;
    const auto given = givenToWaiting(element, value);
    if (!given) {
        return;
    }
    std::optional<program::InstructionId> stored = *given;
    if (!stored && context.program.types.holdsList(element.type)) {
        replaceListElement(node, element, place, value);
        return;
    }
    if (!stored) {
        stored = assignedValue(node, element, value);
    }
    if (!stored) {
        return;
    }
    noteChangedUnderNames(element, element.span);
    checkElement(element, place, writeElement(element, place, *stored));
}

// The value given to an element of a waiting list, whose type may then be known; none where nothing waits.
std::expected<std::optional<program::InstructionId>, ErrorCause> BodyChecker::givenToWaiting(Operand& element,
                                                                                             const Operand& value) {
    const std::optional<WaitingPlace> waiting = waitingPlace(element);
    if (!waiting) {
        Operand says = value;
        settleMeeting(element.type, says, value.span);
        takeSettledTypes(element);
        return std::nullopt;
    }
    auto given = giveWaiting(*waiting, value);
    element.type = body().instructions[program::InstructionId{.value = element.id}].type;
    return given;
}

// Writes an element, or the part of it given back, at the position already read.
std::optional<Place> BodyChecker::writeElement(const Operand& target, const ElementPlace& place,
                                               program::InstructionId stored) {
    if (!place.path.empty()) {
        const Place part = {.local = *lookedAt(target).placeLocal, .path = place.path};
        writeTo(part, stored);
        return part;
    }
    const program::Instruction read = body().instructions[place.read];
    emit({.op = Op::setListElement, .first = read.first, .second = read.second, .third = stored.value, .at = read.at});
    return std::nullopt;
}

// The structs an element written by writeElement lies in are checked.
void BodyChecker::checkElement(const Operand& target, const ElementPlace& place, const std::optional<Place>& part) {
    if (part) {
        checkChanged(part->local, part->path, false, target.span);
        return;
    }
    const std::uint32_t list = body().instructions[place.read].first;
    checkHolder({.kind = OperandKind::value, .span = target.span, .id = list}, target.span);
}

// `grid[1] = row`, or `ships[1].points = row`: the list there is freed and the new one moved in (the user's rule,
// docs/design/memory.md).
void BodyChecker::replaceListElement(std::uint32_t node, const Operand& target, const ElementPlace& place,
                                     Operand value) {
    if (context.tokenKind(node) != lex::TokenKind::equal) {
        listNotBuiltYet(target, "changing ", " as a whole with arithmetic");
        return;
    }
    if (const std::optional<program::InstructionId> stored = listForElement(target, std::move(value))) {
        cutLooksInto(placeOfList(target).value(), FlowEvent::By::replaced, target.span);
        noteChangedUnderNames(target, target.span);
        checkElement(target, place, writeElement(target, place, *stored));
    }
}

// The list, or the value holding some, an element is given by `=`, not yet stored; none when it can't be, told.
std::optional<program::InstructionId> BodyChecker::listForElement(const Operand& target, Operand value) {
    const std::string_view name = context.textOf(target.span);
    const ListPlace list = placeOfList(target).value();
    if (refuseIfReplacedInLoop(list, target.span) || (!mayBecome(value, target.type) && !isValue(value)) ||
        mayOwn(value, std::format("{} =", name), target.type)) {
        return std::nullopt;
    }
    if (!meets(value, target.type)) {
        reportMisfit(value, target.type, target.span,
                     std::format("`{}` is {}, but this is {}", name, describe(target.type), describeOperand(value)));
        return std::nullopt;
    }
    return own(value, target.type, MovedInto::namedList, nameOfPlace(list));
}

namespace {

// Each ListMethod's name, in its order.
constexpr std::array<std::string_view, 8> listMethodNames = {"append", parse::positionMethod, "removeWhere", "reserve",
                                                             "clear",  "shrinkToFit",         "copy",        "len"};

// Other languages' names for `removeWhere`: its condition says what goes, or what stays.
constexpr std::array<std::string_view, 4> namesForWhatGoes = {"removeAll", "removeIf", "eraseIf", "deleteIf"};
constexpr std::array<std::string_view, 4> namesForWhatStays = {"filter", "retain", "retainAll", "keepIf"};

std::string_view nameOf(ListMethod method) {
    return listMethodNames[static_cast<std::size_t>(method)];
}

} // namespace

bool isListMethod(std::string_view name) {
    return std::ranges::find(listMethodNames, name) != listMethodNames.end();
}

bool changesItsList(std::string_view method) {
    return method != nameOf(ListMethod::copy) && method != nameOf(ListMethod::len) && isListMethod(method);
}

bool asksItsLength(std::string_view method) {
    return method == nameOf(ListMethod::len);
}

// `xs.append`: a list's method by its name; a misspelt one gets the closest as a fix. A list has no fields.
Operand BodyChecker::listMethodNamed(std::uint32_t node, const Operand& list, base::Span span) {
    const base::Span nameSpan = context.nodeSpan(node);
    const std::string_view wanted = context.names.text(context.nameAt(node));
    if (const auto found = std::ranges::find(listMethodNames, wanted); found != listMethodNames.end()) {
        return {.kind = OperandKind::listMethod,
                .span = nameSpan,
                .id = static_cast<std::uint32_t>(found - listMethodNames.begin()),
                .writtenParts = {list}};
    }
    std::vector<diagnostics::Help> help;
    std::optional<std::string_view> meant;
    if (std::ranges::contains(namesForWhatGoes, wanted)) {
        meant = nameOf(ListMethod::removeWhere);
    } else if (std::ranges::contains(namesForWhatStays, wanted)) {
        // No fix: the same condition would take out what should stay.
        help.push_back({.text = "`removeWhere` takes out the elements its condition holds for, so ask the opposite"});
    } else if (const std::optional<std::size_t> closest = closestName(wanted, listMethodNames)) {
        meant = listMethodNames[*closest];
    }
    if (meant) {
        help.push_back({.text = std::format("did you mean `{}`?", *meant),
                        .fix = diagnostics::Fix{.edits = {{.span = nameSpan, .text = std::string(*meant)}}}});
    }
    return Operand::broken(context.reportError(diagnostics::Kind::noSuchField, nameSpan,
                                               std::format("a list has no method `{}`; it has {}", wanted,
                                                           listed({listMethodNames.begin(), listMethodNames.end()})),
                                               std::move(help)),
                           span);
}

Operand BodyChecker::callListMethod(const Operand& callee, const std::vector<Operand>& arguments, base::Span span) {
    switch (static_cast<ListMethod>(callee.id)) {
    case ListMethod::append:
        return callAppend(callee, arguments, span);
    case ListMethod::remove:
        return callRemove(callee, arguments, span);
    case ListMethod::removeWhere:
        return callRemoveWhere(callee, arguments, span);
    case ListMethod::reserve:
        return callReserve(callee, arguments, span);
    case ListMethod::clear:
    case ListMethod::shrinkToFit:
        return callRoomMethod(callee, arguments, span);
    case ListMethod::copy:
        return callCopy(callee, arguments, span);
    case ListMethod::len:
        return callLength(callee, arguments, span);
    case ListMethod::values:
        return callValues(callee, arguments, span);
    }
    throw std::logic_error("a list method with no checker");
}

// `xs.append(v)`: `v` goes in at the end, the room doubled first when full; the list is a variable that may change.
Operand BodyChecker::callAppend(const Operand& callee, const std::vector<Operand>& arguments, base::Span span) {
    const Operand& list = callee.writtenParts.front();
    const auto refused = [&](const ErrorCause& told) {
        noteGivenBroken(list, told);
        return Operand::broken(told);
    };
    if (const std::expected<void, ErrorCause> fine = unnamedArguments("append", callee, arguments, 1, true); !fine) {
        return refused(fine.error());
    }
    Operand value = arguments.front();
    if (value.kind == OperandKind::error) {
        noteGivenBroken(list, causeOf(value));
    }
    const std::expected<std::uint32_t, ErrorCause> local = listToChange(list, span, SizeChange::adds);
    if (!local) {
        return Operand::broken(local.error());
    }
    settleMeeting(context.program.types.shape(typeOfLocal(*local)).element, value, value.span);
    std::optional<WaitingPlace> waiting = waitingPlace(list);
    const std::optional<Type> wanted =
        waiting ? std::nullopt : std::optional(context.program.types.shape(typeOfLocal(*local)).element);
    if (const std::optional<ErrorCause> told = mayOwn(value, "", wanted)) {
        return refused(*told);
    }
    if (waiting) {
        waiting->path.push_back(0);
        const auto given = giveWaiting(*waiting, value);
        if (!given) {
            return refused(given.error());
        }
        if (*given) {
            noteChangedUnderNames({.kind = OperandKind::local, .id = *local}, span);
            emit({.op = Op::appendToList, .first = *local, .second = (*given)->value, .at = span.start});
            noteResized(*local, span);
            checkChanged(*local, {}, false, span);
            return {.kind = OperandKind::nothing, .span = span};
        }
    }
    const Type element = context.program.types.shape(body().locals[program::LocalId{.value = *local}].type).element;
    if (!meets(value, element)) {
        const std::string message =
            settledLists.contains(*local)
                ? becameText(*local, value)
                : std::format("an element of `{}` is {}, but this is {}", context.textOf(list.span), describe(element),
                              describeOperand(value));
        return Operand::broken(reportMisfit(value, element, list.span, message));
    }
    const program::InstructionId stored =
        own(value, element, MovedInto::namedList, nameOfPlace(placeOfVariable(*local)));
    noteChangedUnderNames({.kind = OperandKind::local, .id = *local}, span);
    emit({.op = Op::appendToList, .first = *local, .second = stored.value, .at = span.start});
    noteResized(*local, span);
    checkChanged(*local, {}, false, span);
    return {.kind = OperandKind::nothing, .span = span};
}

// `xs.remove(i, keepOrder = false)`, each argument by its place or `keepOrder` by its name (docs/design/arguments.md);
// the position has no name, as no built-in method's first argument has. The first mistake is told.
std::expected<BodyChecker::RemoveArguments, ErrorCause>
BodyChecker::removeArguments(const Operand& callee, const std::vector<Operand>& arguments) {
    constexpr std::string_view option = "keepOrder";
    const Operand* position = nullptr;
    const Operand* keepOrder = nullptr;
    for (std::size_t place = 0; place < arguments.size(); ++place) {
        const Operand& argument = arguments[place];
        if (argument.argumentName && context.names.text(*argument.argumentName) != option) {
            return std::unexpected(reportUnknownOption(parse::positionMethod, argument, {option}));
        }
        if (argument.argumentName && keepOrder != nullptr) {
            return std::unexpected(context.reportError(diagnostics::Kind::givenTwice, argument.argumentNameSpan,
                                                       std::format("`{}` is given twice", option)));
        }
        if (!argument.argumentName && place == 1 && keepOrder != nullptr) {
            return std::unexpected(context.reportError(
                diagnostics::Kind::givenTwice, argument.span,
                std::format("`{}` stands in `{}`'s place, but `{}` is already given `{}`",
                            context.textOf(argument.span), option, option, context.textOf(keepOrder->span)),
                {{.text = std::format("put the position first: `remove({}, {} = {})`", context.textOf(argument.span),
                                      option, context.textOf(keepOrder->span))}}));
        }
        if (argument.argumentName || place == 1) {
            keepOrder = &argument;
        } else if (place == 0) {
            position = &argument;
        }
    }
    if (arguments.empty() || arguments.size() > 2) {
        return std::unexpected(context.reportError(
            diagnostics::Kind::wrongArgumentCount, callee.span,
            std::format("`remove` takes a position, and `{}` if you like, but was given {} arguments", option,
                        arguments.size())));
    }
    if (position == nullptr) {
        return std::unexpected(context.reportError(diagnostics::Kind::missingArgument, callee.span,
                                                   "`remove` needs a position, such as `last`"));
    }
    return RemoveArguments{.position = *position,
                           .keepOrder = keepOrder == nullptr ? std::nullopt : std::optional(*keepOrder)};
}

// `xs.remove(i)`: the element at `i` moved out and given back, the later ones each one place down, or the last one put
// in the gap where the order needn't be kept (the user's choices, docs/design/taking-out.md).
Operand BodyChecker::callRemove(const Operand& callee, const std::vector<Operand>& arguments, base::Span span) {
    const std::expected<RemoveArguments, ErrorCause> given = removeArguments(callee, arguments);
    if (!given) {
        return Operand::broken(given.error(), span);
    }
    Operand list = callee.writtenParts.front();
    // Giving an element back reads the list.
    if (const std::optional<ErrorCause> told = settleWhole(list)) {
        return Operand::broken(*told, span);
    }
    if (const std::expected<void, ErrorCause> fine = isPosition(given->position); !fine) {
        return Operand::broken(fine.error(), span);
    }
    const program::InstructionId index = materialize(given->position, defaultType(given->position));
    const std::expected<program::InstructionId, ErrorCause> keepOrder =
        condition(given->keepOrder ? *given->keepOrder : boolOperand(true, span));
    if (!keepOrder) {
        return Operand::broken(keepOrder.error(), span);
    }
    const std::expected<std::uint32_t, ErrorCause> local = listToShorten(list, span);
    if (!local) {
        return Operand::broken(local.error(), span);
    }
    const Type element = context.program.types.shape(list.type).element;
    const program::InstructionId taken = emit({.op = Op::removeFromList,
                                               .type = element,
                                               .first = *local,
                                               .second = index.value,
                                               .third = keepOrder->value,
                                               .at = callee.span.start});
    noteResized(*local, span);
    checkChanged(*local, {}, false, span);
    return valueOperand(taken, element, span);
}

// The local to take elements out by. It changes the list in the middle of a line, as a call of a function with `mut xs`
// does, so what the line has named before is read, or refused, the same way.
std::expected<std::uint32_t, ErrorCause> BodyChecker::listToShorten(const Operand& list, base::Span span) {
    readWaitingVariables();
    const std::expected<std::uint32_t, ErrorCause> local = listToChange(list, span, SizeChange::removes);
    if (!local) {
        return local;
    }
    std::vector<ReadBeside> readsBeside;
    noteChangedUnreadOnLine(list, 0, readsBeside);
    const Operand changed = {.kind = OperandKind::local, .span = list.span, .type = list.type, .id = *local};
    if (!readsBeside.empty()) {
        checkReadsApart(readsBeside, {changed}, {addressOf(changed)});
    }
    noteChangedUnderNames({.kind = OperandKind::local, .id = *local}, span);
    return local;
}

// `xs.reserve(n)`: room for `n` elements in all (the user's choice, docs/design/lists.md). Saying nothing of what the
// list holds, it leaves a waiting list waiting.
Operand BodyChecker::callReserve(const Operand& callee, const std::vector<Operand>& arguments, base::Span span) {
    if (const std::expected<void, ErrorCause> fine = unnamedArguments("reserve", callee, arguments, 1); !fine) {
        return Operand::broken(fine.error());
    }
    const std::expected<std::uint32_t, ErrorCause> local =
        listToChange(callee.writtenParts.front(), span, SizeChange::changesRoom);
    if (!local) {
        return Operand::broken(local.error());
    }
    const std::expected<program::InstructionId, ErrorCause> count = reserveCount(arguments.front());
    if (!count) {
        return Operand::broken(count.error());
    }
    emit({.op = Op::reserveList, .first = *local, .second = count->value, .at = span.start});
    noteResized(*local, span);
    return {.kind = OperandKind::nothing, .span = span};
}

// How many elements `reserve` makes room for: a whole number of any type; one below 0 stops the program, or is told
// here when written.
std::expected<program::InstructionId, ErrorCause> BodyChecker::reserveCount(const Operand& count) {
    const bool whole = count.kind == OperandKind::wholeNumber || (!isConstant(count) && isWhole(count.type));
    if (!whole) {
        const bool decimal = count.kind == OperandKind::decimalNumber || (!isConstant(count) && isDecimal(count.type));
        std::vector<diagnostics::Help> help;
        if (decimal) {
            help.push_back({.text = "make it whole with `floor`, `round` or `trunc`"});
        }
        return std::unexpected(context.reportError(
            diagnostics::Kind::mismatchedTypes, count.span,
            std::format("`reserve` takes how many elements, a whole number, but this is {}", describeOperand(count)),
            std::move(help)));
    }
    if (count.kind == OperandKind::wholeNumber && count.whole < base::BigInteger(0)) {
        return std::unexpected(context.reportError(
            diagnostics::Kind::numberDoesntFit, count.span,
            std::format("`reserve` takes how many elements, 0 or more, but this is {}", context.textOf(count.span))));
    }
    return materialize(count, defaultType(count));
}

// `xs.clear()` keeps the room; `xs.shrinkToFit()` gives back what the elements don't need (docs/design/lists.md).
Operand BodyChecker::callRoomMethod(const Operand& callee, const std::vector<Operand>& arguments, base::Span span) {
    const auto method = static_cast<ListMethod>(callee.id);
    if (const std::expected<void, ErrorCause> fine = unnamedArguments(nameOf(method), callee, arguments, 0); !fine) {
        return Operand::broken(fine.error());
    }
    const std::expected<std::uint32_t, ErrorCause> local = listToChange(
        callee.writtenParts.front(), span, method == ListMethod::clear ? SizeChange::empties : SizeChange::changesRoom);
    if (!local) {
        return Operand::broken(local.error());
    }
    // Less room leaves every value as it was.
    if (method == ListMethod::clear) {
        noteChangedUnderNames({.kind = OperandKind::local, .id = *local}, span);
    }
    emit({.op = method == ListMethod::clear ? Op::clearList : Op::shrinkList, .first = *local, .at = span.start});
    noteResized(*local, span);
    checkChanged(*local, {}, false, span);
    return {.kind = OperandKind::nothing, .span = span};
}

// `xs.copy()`, the one way a list, or a tuple or struct holding some, is copied (the user's rule,
// docs/design/memory.md): of any, changing none. A small value's too is an instruction of its own: only read, it would
// still be the element's place, which `mut ships[0].copy()` would change.
Operand BodyChecker::callCopy(const Operand& callee, const std::vector<Operand>& arguments, base::Span span) {
    if (const std::expected<void, ErrorCause> fine = unnamedArguments("copy", callee, arguments, 0); !fine) {
        return Operand::broken(fine.error());
    }
    Operand list = callee.writtenParts.front();
    if (const std::optional<ErrorCause> told = settleWhole(list)) {
        return Operand::broken(*told, span);
    }
    noteResultCopied(list);
    const program::InstructionId copied = materialize(list, list.type);
    return valueOperand(emit({.op = Op::copyList, .type = list.type, .first = copied.value, .at = span.start}),
                        list.type, span);
}

// What `last` is a position in: what the innermost `[ ]` indexes, or the list the innermost `remove` is called on;
// none where the only `remove` around it is no list's.
const Operand* BodyChecker::listOfLast() const {
    for (std::size_t opening = operands.size(); opening-- > 1;) {
        const Operand& before = operands[opening - 1];
        if (operands[opening].kind == OperandKind::indexStart) {
            return &before;
        }
        const bool isRemove =
            before.kind == OperandKind::listMethod && before.id == static_cast<std::uint32_t>(ListMethod::remove);
        if (operands[opening].kind == OperandKind::callStart && isRemove) {
            return &before.writtenParts.front();
        }
    }
    return nullptr;
}

// `last`: the length less one of the list it is a position in, read where it is written.
Operand BodyChecker::lastPosition(base::Span span) {
    const Operand* list = listOfLast();
    if (list == nullptr) {
        const auto unknown = std::ranges::find(operands, OperandKind::error, &Operand::kind);
        if (unknown != operands.end()) {
            return Operand::broken(causeOf(*unknown), span);
        }
        return Operand::broken(
            context.reportError(diagnostics::Kind::lastOutsideBrackets, span,
                                "`last` is a list's last position, but this `remove` isn't a list's"),
            span);
    }
    const Operand& indexed = *list;
    if (indexed.kind == OperandKind::error) {
        return Operand::broken(causeOf(indexed), span);
    }
    if (!typeOf(indexed) || !context.program.types.isList(indexed.type)) {
        return Operand::broken(context.reportError(diagnostics::Kind::mismatchedTypes, span,
                                                   std::format("`last` is a list's last position, but this indexes {}",
                                                               describeOperand(indexed))),
                               span);
    }
    const program::InstructionId length = listLength(indexed);
    const program::InstructionId one =
        emit({.op = Op::integer, .type = Type::i64, .first = context.program.integers.push(1).value});
    return valueOperand(
        emit({.op = Op::subtract, .type = Type::i64, .first = length.value, .second = one.value, .at = span.start}),
        Type::i64, span);
}

program::InstructionId BodyChecker::listLength(const Operand& list) {
    const program::InstructionId listValue = materialize(list, list.type);
    return emit({.op = Op::listLength, .type = Type::i64, .first = listValue.value});
}

// `xs.len()`, an i64.
Operand BodyChecker::callLength(const Operand& callee, const std::vector<Operand>& arguments, base::Span callSpan) {
    if (const std::expected<void, ErrorCause> fine = unnamedArguments("len", callee, arguments, 0); !fine) {
        return Operand::broken(fine.error());
    }
    return valueOperand(listLength(callee.writtenParts.front()), Type::i64, callSpan);
}

// A list, or a value holding one, met where that isn't built yet: told, the two texts going round what it is, as in
// "passing a struct holding a list to a function".
std::optional<ErrorCause> BodyChecker::listNotBuiltYet(const Operand& value, std::string_view before,
                                                       std::string_view after) {
    if (!holdsList(value)) {
        return std::nullopt;
    }
    const program::TypeTable& types = context.program.types;
    const std::string_view what = types.isList(value.type)     ? "a list"
                                  : types.isStruct(value.type) ? "a struct holding a list"
                                                               : "a tuple holding a list";
    return context.reportError(diagnostics::Kind::notBuiltYet, value.span,
                               std::format("{}{}{} isn't built yet", before, what, after));
}

// Whether it is a list, or a tuple or struct with one in it, which is moved, and copied only by `.copy()`.
bool BodyChecker::holdsList(const Operand& value) const {
    const std::optional<Type> type = typeOf(value);
    return type && context.program.types.holdsList(*type);
}

} // namespace check
