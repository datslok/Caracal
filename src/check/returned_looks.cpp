// A list, or a struct or tuple holding some, that a function was given and gives back (the user's rule,
// docs/design/returned-lists.md): the caller looks at it where it lies. A function's returns work out which inputs its
// result may be; a call then puts the result in a nameless variable of its own, which remembers the arguments it may be
// (docs/architecture/returned-lists.md).

#include "check/checker.h"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <tuple>

namespace check {

using program::Op;
using program::Type;

namespace {

// In one order whatever the returns' (rule 9), and the same two sets alike.
void addPlace(std::vector<ListPlace>& places, const ListPlace& place) {
    const auto inOrder = [](const ListPlace& one) { return std::tie(one.variable, one.path); };
    const auto at = std::ranges::lower_bound(places, inOrder(place), {}, inOrder);
    if (at == places.end() || *at != place) {
        places.insert(at, place);
    }
}

ListPlace partOf(const ListPlace& whole, const std::vector<std::uint32_t>& path) {
    ListPlace part = whole;
    part.path.append_range(path);
    return part;
}

// The help that writes `mut` before the value at `at`.
diagnostics::Help mutBefore(std::string text, base::Span at) {
    const base::Span before = {.start = at.start, .length = 0};
    return {.text = std::move(text), .fix = diagnostics::Fix{.edits = {{.span = before, .text = "mut "}}}};
}

} // namespace

const BodyChecker::GivenLook* BodyChecker::givenLook(const Operand& value) const {
    const auto found = value.kind == OperandKind::local ? givenLooks.find(value.id) : givenLooks.end();
    return found == givenLooks.end() ? nullptr : &found->second;
}

// Whether a value of it holds lists, or may: a `T`, or what is known only by its interface, can be any type.
bool Context::mayHoldLists(Type type) const {
    return program.types.holdsList(type) || isPlaceholder(type) ||
           (program.types.hasParts(type) &&
            std::ranges::any_of(program.types.shape(type).parts, [&](Type part) { return mayHoldLists(part); }));
}

// Whether a value of one type may lie where one of the other does: the same type, or a tuple's names left out.
bool Context::isSameButNames(Type left, Type right) {
    return left == right || (program.types.isTuple(left) && joinNames(left, right) == joinNames(right, left));
}

// Where values of the wanted type lie in one of the type `whole`, itself too; `insideLists`, also those its lists hold.
// Parts' names don't matter: `(xs: List[i64], n: i64)` may be given back as a `(List[i64], i64)`.
std::vector<std::vector<std::uint32_t>> Context::placesLike(Type whole, Type wanted, bool insideLists) {
    if (isSameButNames(whole, wanted)) {
        return {{}};
    }
    const bool isList = program.types.isList(whole);
    const bool hasPlaces =
        isList || isPlaceholder(whole) || (program.types.hasParts(whole) && !program.types.isFunction(whole));
    // Lists lie only in what may hold some; a number, in any part but a function's.
    if ((isList && !insideLists) || !(mayHoldLists(wanted) ? mayHoldLists(whole) : hasPlaces)) {
        return {};
    }
    // A copy: joining names may move the shapes.
    const std::vector<Type> parts =
        isList ? std::vector{program.types.shape(whole).element} : program.types.shape(whole).parts;
    std::vector<std::vector<std::uint32_t>> found;
    // Somewhere in what isn't known: anything but what is built from itself, as no `T` holds a `List[T]`.
    if (insideLists && isPlaceholder(whole) && replaced(wanted, {whole}, {Type::boolean}) == wanted) {
        found.push_back({ListPlace::anElement});
    }
    for (std::uint32_t part = 0; part < parts.size(); ++part) {
        for (std::vector<std::uint32_t>& path : placesLike(parts[part], wanted, insideLists)) {
            path.insert(path.begin(), isList ? ListPlace::anElement : part);
            found.push_back(std::move(path));
        }
    }
    return found;
}

// What `-> look List[f64]` may give back, going by the types alone, whatever the body gives (the user's choice,
// docs/design/returned-lists.md). A small one is copied, so it lies nowhere. `t.values()` may have dropped any name, so
// none counts.
std::vector<ListPlace> Context::looksAllowed(const std::vector<Type>& given, Type returned) {
    if (!program.types.holdsList(returned)) {
        return {};
    }
    std::vector<Type> types;
    for (const Type type : given) {
        types.push_back(withoutNames(type));
    }
    return placesAllowed(types, withoutNames(returned));
}

// Where a value of the type may lie in inputs of the types `given`. Costs one look at each part of each input's type.
std::vector<ListPlace> Context::placesAllowed(const std::vector<Type>& given, Type returned) {
    std::vector<ListPlace> places;
    for (std::uint32_t index = 0; index < given.size(); ++index) {
        for (std::vector<std::uint32_t>& path : placesLike(given[index], returned, true)) {
            addPlace(places, {.variable = index, .path = std::move(path)});
        }
    }
    return places;
}

// A place in a parameter of the type `from`, in the argument given for it. They differ where a function is known only
// as it is written: a field its interface asks for is found by its name, and what lies somewhere inside may be anywhere
// a value of the wanted type is.
std::vector<ListPlace> Context::placesInGiven(const ListPlace& place, Type from, Type given, Type wanted) {
    ListPlace found = {.variable = place.variable};
    for (auto step = place.path.begin(); step != place.path.end() && from != given; ++step) {
        const bool isElement = *step == ListPlace::anElement;
        std::uint32_t part = *step;
        if (isPlaceholder(from)) {
            const std::vector<base::NameId>& names = program.types.shape(given).names;
            const auto named =
                isElement ? names.end() : std::ranges::find(names, program.types.shape(from).names[*step]);
            if (named == names.end()) {
                std::vector<ListPlace> places;
                for (const std::vector<std::uint32_t>& path :
                     placesLike(withoutNames(given), withoutNames(wanted), true)) {
                    addPlace(places, partOf(found, path));
                }
                return places;
            }
            part = static_cast<std::uint32_t>(named - names.begin());
        }
        found.path.push_back(part);
        from = isElement ? program.types.shape(from).element : program.types.shape(from).parts[*step];
        given = isElement ? program.types.shape(given).element : program.types.shape(given).parts[part];
    }
    found.path.insert(found.path.end(), place.path.begin() + static_cast<std::ptrdiff_t>(found.path.size()),
                      place.path.end());
    return {found};
}

// Whether what lies there may be an argument a call gave back, or lie in one. `byNumbers`: only a list given as its
// three numbers, not by where it lies.
bool BodyChecker::comesFromGiven(const ListPlace& place, bool byNumbers) {
    const bool isGiven = givenLooks.contains(place.variable) &&
                         !(byNumbers && body().locals[program::LocalId{.value = place.variable}].isLook);
    return isGiven ||
           (pickedLooks.contains(place.variable) &&
            std::ranges::any_of(pickedFrom(place.variable), [&](std::uint32_t branch) {
                const auto look = looks.find(branch);
                return comesFromGiven(look == looks.end() ? ListPlace{.variable = branch} : placeOfPart(look->second),
                                      byNumbers);
            }));
}

// Which of its inputs a call may give back, as far as known: all of them once the function's body is checked. One
// with its types waiting gives what it does where it is written. A filler still open gives what its function does.
std::vector<ListPlace> BodyChecker::looksGivenBy(std::uint32_t called) const {
    const CopyInfo& copied = context.copies[called];
    if (copied.state != BodyState::open || !copied.fills) {
        return copied.looksInto;
    }
    std::vector<ListPlace> given;
    for (const ListPlace& place : context.copies[*copied.fills].looksInto) {
        if (copied.given[place.variable]) {
            const auto before = std::ranges::count(copied.given.begin(), copied.given.begin() + place.variable, true);
            given.push_back({.variable = static_cast<std::uint32_t>(before), .path = place.path});
        }
    }
    return given;
}

// The same in the arguments of a call, of the types `given`, which gives a value of the type `returns`.
std::vector<ListPlace> BodyChecker::looksGivenBy(std::uint32_t called, const std::vector<Type>& given, Type returns) {
    // A copy: finding places may add copies.
    const std::vector<Type> types = context.copies[called].parameterTypes;
    std::vector<ListPlace> places;
    for (const ListPlace& place : looksGivenBy(called)) {
        for (const ListPlace& one :
             context.placesInGiven(place, types[place.variable], given[place.variable], returns)) {
            addPlace(places, one);
        }
    }
    return places;
}

// `made()[0]`, read again from a nameless variable holding the whole list: an element stays in its list, so what may
// be given back needs the list to last, not the element alone.
program::InstructionId BodyChecker::readFromKept(program::InstructionId read) {
    // A copy: what is emitted moves the instructions.
    program::Instruction step = body().instructions[read];
    if (step.op != Op::listElement && step.op != Op::tuplePart) {
        const program::LocalId local = addLocal({}, step.type, LocalRole::variable);
        emit({.op = Op::writeLocal, .first = local.value, .second = read.value});
        return emit({.op = Op::readLocal, .type = step.type, .first = local.value});
    }
    step.first = readFromKept({.value = step.first}).value;
    return emit(step);
}

// A new list given to a function that may give it back gets a variable, as it must last as long as the result.
void BodyChecker::keepForResult(const std::vector<ListPlace>& given, bool isOpen, const std::vector<Type>& types,
                                std::vector<Operand>& passed, bool givesPlaces) {
    for (std::uint32_t index = 0; index < passed.size(); ++index) {
        Operand& argument = passed[index];
        const bool mayBe = isOpen || std::ranges::contains(given, index, &ListPlace::variable);
        if (!mayBe || !(givesPlaces || context.mayHoldLists(types[index])) || placeOfList(argument)) {
            continue;
        }
        if (elementPlace(argument)) {
            argument = valueOperand(readFromKept({.value = argument.id}), argument.type, argument.span);
            continue;
        }
        const program::InstructionId made = own(argument, types[index], MovedInto::definition);
        const program::LocalId local = addLocal({}, types[index], LocalRole::variable);
        emit({.op = Op::writeLocal, .first = local.value, .second = made.value});
        argument = {.kind = OperandKind::local, .span = argument.span, .type = types[index], .id = local.value};
    }
}

// The call's result: if a list, or a value holding some, a look at the arguments it may be, or a new list as any other
// call's.
Operand BodyChecker::resultOf(std::uint32_t called, const std::vector<ListPlace>& given, program::InstructionId result,
                              Type type, const std::vector<Operand>& passed, base::Span span) {
    // Its first line may say all of it before its body is checked.
    const bool isKnown = context.copies[called].state == BodyState::done ||
                         context.functions[context.copies[called].definition].returnsMut;
    const bool mayGrow = (context.program.types.holdsList(type) || context.copies[called].givesPlaces) && !isKnown;
    const Operand value = given.empty() ? valueOperand(result, type, span)
                                        : lookAtGiven(given, mayGrow || context.copies[called].givesNew, result, type,
                                                      passed, span, context.copies[called].givesPlaces);
    if (mayGrow) {
        earlyCalls.push_back({.called = called,
                              .span = span,
                              .known = looksGivenBy(called),
                              .result = value.id,
                              .isLocal = !given.empty(),
                              .passed = passed,
                              .made = result});
    }
    if (!given.empty()) {
        const CopyInfo& gives = context.copies[called];
        GivenLook& look = givenLooks.at(value.id);
        look.calledCopy = called;
        look.mayBeWindow = !isKnown || gives.mayGiveWindow ||
                           (gives.fills && context.copies[*gives.fills].mayGiveWindow) ||
                           std::ranges::any_of(look.inputs, [&](const GivenInput& input) {
                               return input.path.empty() && mayBeWindow(input.argument);
                           });
        if (isKnown && givesWayBack(gives)) {
            return givenToChange(value, given, passed, result, gives);
        }
    }
    return value;
}

// The call's result as a look at these places in its arguments.
Operand BodyChecker::lookAtGiven(const std::vector<ListPlace>& given, bool mayBeNew, program::InstructionId result,
                                 Type type, const std::vector<Operand>& passed, base::Span span, bool isPlace) {
    const std::uint32_t local = addLocal({}, type, LocalRole::look).value;
    if (context.program.types.isList(type) && !isPlace) {
        emit({.op = Op::writeLocal, .first = local, .second = result.value});
    } else {
        // Where it lies, so what changes there shows.
        body().locals[program::LocalId{.value = local}].isLook = true;
        emit({.op = Op::lookAtResult, .first = local, .second = result.value});
    }
    return givenAt(local, given, mayBeNew, passed, span);
}

// The nameless local as a look at these places in what was given.
Operand BodyChecker::givenAt(std::uint32_t local, const std::vector<ListPlace>& given, bool mayBeNew,
                             const std::vector<Operand>& passed, base::Span span) {
    GivenLook look = {.mayBeNew = mayBeNew};
    for (const ListPlace& place : given) {
        const Operand& argument = passed[place.variable];
        look.places.push_back(partOf(placeOfList(argument).value(), place.path));
        look.inputs.push_back({.argument = argument, .path = place.path});
        std::string said = sayGiven(argument, place.path);
        if (!std::ranges::contains(look.arguments, said)) {
            look.arguments.push_back(std::move(said));
        }
    }
    givenLooks.emplace(local, std::move(look));
    looks[local] = {.local = local};
    lookedParts.emplace(local, CopiedPart{.value = span, .holder = std::nullopt});
    unnamedChoices[local] = {.span = span, .places = {}};
    return {.kind = OperandKind::local, .span = span, .type = typeOfLocal(local), .id = local};
}

// What a call of the first line alone gives back to change, as Context::copyFor says for a function's own. A slice
// asked for may turn out a whole list, so `=` is refused as for an `if` picking either (refuseMixedPick).
CopyInfo BodyChecker::changesAsked(const FunctionInfo& called, const std::vector<Type>& types,
                                   const std::vector<Operand>& passed, std::optional<std::uint32_t> writtenAt) {
    const Type returns = *called.writtenReturnType;
    CopyInfo gives;
    gives.givesWholes = true;
    gives.givesWindows = called.returnsSlice;
    gives.mayGiveWindow = called.returnsSlice;
    const bool isChanged = called.returnsMut && writtenAt && changesCall(*writtenAt, returns);
    // A small one only read is a value of the caller's own.
    if (!called.returnsMut || !(isChanged || context.program.types.holdsList(returns))) {
        return gives;
    }
    gives.looksInto = context.changesAllowed(called, types, {}, returns);
    gives.givesPlaces = isChanged && !gives.givesWindows && !givesWindowBack(gives.looksInto, passed);
    return gives;
}

// A call of what an interface asks for, or of a function given as a value, in a body that joins no program: its type
// matters, and what of its arguments its first line says it looks at or changes. `writtenAt`: the call's node.
Operand BodyChecker::callAsked(const FunctionInfo& called, std::vector<Operand> passed, base::Span span,
                               std::optional<std::uint32_t> writtenAt) {
    // Copies: looking up places may add functions.
    const Type returns = *called.writtenReturnType;
    const std::vector<bool> muts = called.parameterMuts;
    const std::vector<bool> keeps = called.parameterKeeps;
    const std::string name(context.nameOf(called));
    std::vector<Type> types;
    for (const std::optional<Type>& parameter : called.parameterTypes) {
        types.push_back(*parameter);
    }
    // An element given to a `mut` parameter is reached where it lies in its list, as at any call.
    for (std::size_t index = 0; index < passed.size(); ++index) {
        if (muts[index]) {
            passed[index] = lookedAt(passed[index]);
        }
    }
    const bool isLook = called.returnsLook;
    const CopyInfo gives = changesAsked(called, types, passed, writtenAt);
    const std::vector<ListPlace> given = isLook ? context.looksAllowed(types, returns) : gives.looksInto;
    keepForResult(given, false, types, passed, gives.givesPlaces);
    // Handed over whatever the function is called with, also one that only looks.
    if (std::ranges::contains(keeps, true)) {
        valuesPassed(passed, types, muts, keeps, MovedInto::kept, name);
    }
    const program::InstructionId result = emit({.op = Op::call, .type = returns});
    for (std::size_t index = 0; index < passed.size(); ++index) {
        const Operand& argument = passed[index];
        // As at any call, a window can't grow, so only looks into the lists among its elements are lost.
        const bool isWindow = !windowsOf(argument).empty();
        const Type changedType = isWindow ? context.program.types.shape(argument.type).element : argument.type;
        const std::optional<ListPlace> changed = muts[index] ? placeOfContents(argument) : std::nullopt;
        if (changed && context.mayHoldLists(changedType)) {
            cutLooksInto(*changed, FlowEvent::By::given, argument.span, name,
                         context.program.types.isList(changedType));
        }
    }
    if (returns == Type::nothing) {
        return {.kind = OperandKind::nothing};
    }
    if (given.empty()) {
        return valueOperand(result, returns, {});
    }
    const Operand value = lookAtGiven(given, isLook, result, returns, passed, span, gives.givesPlaces);
    if (isLook) {
        return value;
    }
    GivenLook& look = givenLooks.at(value.id);
    look.mayBeWindow = gives.mayGiveWindow || std::ranges::any_of(look.inputs, [&](const GivenInput& input) {
                           return input.path.empty() && mayBeWindow(input.argument);
                       });
    return givenToChange(value, given, passed, result, gives);
}

// `best := longest(monday, tuesday)`: the result's variable gets the name.
void BodyChecker::nameGivenLook(const Operand& binding, const Operand& value, std::optional<Type> declared) {
    const base::NameId name{.value = binding.id};
    if (declared && !meets(value, *declared)) {
        reportMisfit(value, *declared, binding.span,
                     std::format("`{}` is {}, but this is {}", context.names.text(name), describe(*declared),
                                 describeOperand(value)));
        newLocal(name, *declared, binding.span.start, LocalRole::variable);
        return;
    }
    unnamedChoices.erase(value.id);
    body().locals[program::LocalId{.value = value.id}].name = name;
    context.scopes.define(name, {.kind = BindingKind::local, .id = value.id, .definedAt = binding.span.start});
    startLook(value.id, {.local = value.id}, binding.span);
}

// The part of the argument a call may have given back: "`a.points`", or "inside `grid`", as which row isn't known.
std::string BodyChecker::sayGiven(const Operand& argument, std::span<const std::uint32_t> path) {
    const bool isChoice = argument.kind == OperandKind::local && pickedLooks.contains(argument.id) &&
                          unnamedChoices.contains(argument.id);
    const std::string_view written = context.textOf(argument.span);
    const std::string parts = nameOfParts(argument.type, path);
    const bool isInside = std::ranges::contains(path, ListPlace::anElement);
    return std::format("{}`{}{}`", isInside ? "inside " : "",
                       isChoice && !parts.empty() ? std::format("({})", written) : written, parts);
}

// "`monday` or `tuesday`", each once.
std::string BodyChecker::describeGiven(const GivenLook& look) const {
    return listedOr(look.arguments);
}

// "may be `monday` or `tuesday`", or "only looks at `b`" for `b.values()`.
std::string BodyChecker::sayLooked(const GivenLook& look) const {
    return (look.isValues ? "only looks at " : "may be ") + describeGiven(look);
}

// `best.append(5.0)`: `changer` is the function given it, if any.
diagnostics::Reported BodyChecker::reportGivenLook(std::uint32_t local, base::Span span, std::string_view changer) {
    const std::string_view name = nameOfLocal(local);
    const std::string said = sayLooked(givenLooks.at(local));
    const std::string_view what = context.program.types.isList(typeOfLocal(local)) ? "a list" : "one";
    const CopiedPart& looked = lookedParts.at(local);
    const std::string_view written = context.textOf(looked.value);
    std::vector<diagnostics::Help> help;
    if (!givenLooks.at(local).changed.empty() && looked.holder) {
        help.push_back(
            mutBefore(std::format("to change `{0}` itself, write `{1} := mut {0}`", written, name), looked.value));
        takeOutLook(*help.back().fix, {local}, true);
    }
    help.push_back(
        copyInstead(std::format("for {} of your own, copy it: `{} := {}.copy()`", what, name, written), looked.value));
    takeOutLook(*help.back().fix, {local}, false);
    return context.reportError(diagnostics::Kind::lookCantChange, span,
                               changer.empty() ? std::format("`{}` can't change here: it {}", name, said)
                                               : std::format("`{}` changes `{}`, which {}", changer, name, said),
                               std::move(help));
}

diagnostics::Reported BodyChecker::reportGivenMoved(const Operand& value) {
    const std::string_view name = context.textOf(value.span);
    const GivenLook& given = givenLooks.at(value.id);
    const bool isPlace = body().locals[program::LocalId{.value = value.id}].isLook;
    const bool isThere = isPlace && !given.mayBeNew && context.program.types.isList(value.type);
    return context.reportError(
        diagnostics::Kind::movedOutOfList, value.span,
        isThere          ? std::format("`{}` is {}, so it can't be moved", name, describePlaceGiven(given, value.type))
        : given.word     ? std::format("`{}` may be a slice, as its type says, so it can't be moved", name)
        : given.isWhole  ? std::format("`{}` is {}, so it can't be moved", name, describeWindowed(given))
        : given.isWindow ? std::format("`{}` is a slice of {}, so it can't be moved", name, describeWindowed(given))
                         : std::format("`{}` {}, so it can't be moved", name, sayLooked(given)),
        {copyInstead(std::format("copy it: `{}.copy()`", name), value.span)});
}

// What a list about to be returned may be: an input, or a part of one, which the caller looks at; or the function's
// own, or a part of it, handed over. False if it may lie inside a list of its own, which can't give it up; all it may
// be is found then too.
bool BodyChecker::gatherHanded(const ListPlace& place, HandedOver& found) {
    const std::uint32_t variable = place.variable;
    if (const auto given = givenLooks.find(variable); given != givenLooks.end()) {
        bool mayGo = true;
        if (given->second.mayBeNew) {
            mayGo = !place.inList();
            found.own.push_back(place);
        }
        for (const ListPlace& argument : given->second.places) {
            mayGo = gatherHanded(partOf(argument, place.path), found) && mayGo;
        }
        return mayGo;
    }
    if (pickedLooks.contains(variable)) {
        bool mayGo = true;
        for (const std::uint32_t branch : pickedFrom(variable)) {
            const auto look = looks.find(branch);
            const ListPlace lies = look == looks.end() ? ListPlace{.variable = branch} : placeOfPart(look->second);
            mayGo = gatherHanded(partOf(lies, place.path), found) && mayGo;
        }
        return mayGo;
    }
    if (variable < parameterCount()) {
        found.looked.push_back(place);
        return true;
    }
    // In a `T` that may be a number: what it holds, and so where it lies, is known at the calls, which are told.
    if (place.inList() && !context.program.types.holdsList(typeOfLocal(variable))) {
        return true;
    }
    found.own.push_back(place);
    return !place.inList() && roles[variable] != LocalRole::kept && roles[variable] != LocalRole::loopVariable;
}

// A copy's inputs are its first locals; a filler's only those its call gave.
std::size_t BodyChecker::parameterCount() const {
    return filling ? context.copies[*copy].parameterTypes.size() : info->parameterNames.size();
}

// Why a list that is an input, or may be one, can't be given back, told; none if it can.
std::optional<ErrorCause> BodyChecker::mayGiveInputBack(const Operand& value) {
    HandedOver found;
    const std::string_view name = context.textOf(value.span);
    const diagnostics::Help copied = copyInstead(std::format("copy it: `{}.copy()`", name), value.span);
    const ListPlace place = placeOfList(value).value();
    if (!gatherHanded(place, found)) {
        return context.reportError(diagnostics::Kind::movedOutOfList, value.span,
                                   std::format("`{}` may lie in a list that ends with `{}`, so it can't be given back",
                                               name, context.nameOf(*info)),
                                   {copied});
    }
    if (!info->returnWritten || info->returnsPart() || found.looked.empty()) {
        return std::nullopt;
    }
    const bool isInput = place.variable < parameterCount();
    std::vector<diagnostics::Help> help = {copied};
    const auto say = [&](std::string text, std::string word) {
        help.push_back({.text = std::move(text),
                        .fix = diagnostics::Fix{.sureness = diagnostics::Sureness::maybe,
                                                .edits = {{.span = {.start = info->returnTypeSpan.start},
                                                           .text = std::move(word) + " "}}}});
    };
    const std::string gives = context.program.types.name(value.type, context.names,
                                                         static_cast<std::size_t>(context.checkOptions.maxTypeDepth));
    if (info->returnsSeveral) {
        // A part looked at is a list for certain, so its type is written out.
        help.push_back({.text = std::format("or say that it is only to look at: `-> look {}`", gives),
                        .fix = diagnostics::Fix{.sureness = diagnostics::Sureness::maybe,
                                                .edits = {{.span = info->returnTypeSpan, .text = "look " + gives}}}});
    } else {
        say("or say that it is only to look at: `-> look`", "look");
    }
    if (!info->returnsSeveral && found.own.empty() && changesItsPlace(value)) {
        const std::string word = windowAmong(value) == nullptr ? "mut" : "mut slice";
        say(std::format("or that it can be changed: `-> {}`", word), word);
    }
    return context.reportError(
        diagnostics::Kind::movedOutOfList, value.span,
        std::format("`{}` {} the caller's, but `-> {}` says `{}` gives {} of the caller's own to change", name,
                    isInput ? "is already" : "may already be",
                    info->returnsSeveral ? context.textOf(info->returnTypeSpan) : std::string_view(gives),
                    context.nameOf(*info), context.program.types.isList(value.type) ? "a list" : "one"),
        std::move(help));
}

// The list as the caller gets it: one that is an input has no room there, so the caller frees nothing; one of the
// function's own is the caller's from here on. Which it is shows as the program runs. A struct or tuple holding lists
// is given by where it lies, one of the function's own moved to the caller's place.
program::InstructionId BodyChecker::giveInputBack(const Operand& value, HandedOver found) {
    program::InstructionId result;
    const bool isPlace = placeOfList(value).has_value();
    if (isPlace) {
        result = context.program.types.isList(value.type) && !givesPlaces()
                     ? emit({.op = Op::giveLook, .type = value.type, .first = materialize(value, value.type).value})
                     : addressOf(whereItLies(value));
    } else {
        result = {.value = value.id};
        noteGivesNew();
    }
    if (copy && !info->returnsMut && mayBeWindow(value)) {
        context.copies[*copy].mayGiveWindow = true;
    }
    const EarlyCall* ofItself = nullptr;
    for (EarlyCall& call : earlyCalls) {
        // Of a part of what it gives, only what it was known to give is taken: checked once its body is.
        const bool isResult = isPlace
                                  ? call.isLocal && std::ranges::contains(found.own, ListPlace{.variable = call.result})
                                  : !call.isLocal && call.result == value.id;
        if (isResult && isNameless(call)) {
            call.givenBack = true;
            handOverArguments(call, value.type, found);
            if (call.called == copy && call.isLocal && call.result == value.id) {
                ofItself = &call;
            }
        }
    }
    for (const ListPlace& own : found.own) {
        result = emit({.op = Op::handOver,
                       .type = value.type,
                       .first = result.value,
                       .second = own.variable,
                       .third = addPath(own.path)});
        // What a call of itself gives is new only if another `return` gives a new one.
        if (ofItself == nullptr || own.variable != ofItself->result) {
            noteGivesNew();
        }
    }
    if (ofItself != nullptr) {
        tellHoldersOfItself(*ofItself, ofItself->made);
    } else if (isPlace) {
        noteWayBack(value);
    }
    for (const ListPlace& place : found.looked) {
        noteLooksInto(place);
    }
    return result;
}

// What the call gives back may turn out to be any of its arguments, or a part of one, so each of the function's own
// among them is handed over if it is that one. Costs one comparison for each of its parts of that type.
void BodyChecker::handOverArguments(const EarlyCall& call, Type type, HandedOver& found) {
    if (givesPlaces()) {
        // Whether one is given back is asked once the body is (settleLooksInto): a number has no list to free.
        return;
    }
    for (const Operand& argument : call.passed) {
        const std::optional<ListPlace> place = placeOfList(argument);
        if (!place) {
            continue;
        }
        for (const std::vector<std::uint32_t>& path :
             context.placesLike(context.withoutNames(argument.type), context.withoutNames(type), false)) {
            HandedOver lists;
            if (!gatherHanded(partOf(*place, path), lists)) {
                continue;
            }
            for (const ListPlace& own : lists.own) {
                if (!std::ranges::contains(found.own, own)) {
                    found.own.push_back(own);
                }
            }
        }
    }
}

bool BodyChecker::isNameless(const EarlyCall& call) const {
    return !call.isLocal || unnamedChoices.contains(call.result);
}

void BodyChecker::noteLooksInto(const ListPlace& place) {
    if (copy) {
        addPlace(context.copies[*copy].looksInto, place);
    }
}

void BodyChecker::noteGivesNew() {
    if (copy) {
        context.copies[*copy].givesNew = true;
    }
}

// `rest(b, a).copy()`: whatever the call turns out to give back, the copy is a list of its own.
void BodyChecker::noteResultCopied(const Operand& value) {
    for (EarlyCall& call : earlyCalls) {
        if (call.result == value.id && call.isLocal == (value.kind == OperandKind::local) && isNameless(call)) {
            call.isCopied = true;
        }
    }
}

/*
 * At the body's end all its returns are known. A call of itself given straight back may give any input that one gives,
 * which may add more, until none does: at most once round for each input. Any other call made before the function gave
 * all it may give back took too little for granted, and is told.
 */
void BodyChecker::settleLooksInto() {
    if (!copy) {
        return;
    }
    std::vector<ListPlace>& looksInto = context.copies[*copy].looksInto;
    for (std::size_t before = looksInto.size() + 1; before != looksInto.size();) {
        before = looksInto.size();
        for (const EarlyCall& call : earlyCalls) {
            if (!call.givenBack || call.called != *copy) {
                continue;
            }
            HandedOver found;
            for (const ListPlace& place : std::vector<ListPlace>(looksInto)) {
                const Operand& passed = call.passed[place.variable];
                const ListPlace argument = placeOfList(passed).value();
                const Type from = context.copies[*copy].parameterTypes[place.variable];
                for (const ListPlace& one :
                     context.placesInGiven(place, from, passed.type, *context.copies[*copy].returnType)) {
                    const bool mayGo = gatherHanded(partOf(argument, one.path), found);
                    if (givesPlaces()) {
                        context.copies[*copy].givesNew = context.copies[*copy].givesNew || !mayGo || !found.own.empty();
                    } else if (!mayGo) {
                        reportKnownTooLate(*copy, call.span, place);
                        return;
                    }
                }
            }
            for (const ListPlace& place : found.looked) {
                addPlace(looksInto, place);
            }
        }
    }
    if (!scratch) {
        for (const ListPlace& place : looksInto) {
            if (!std::ranges::contains(body().looksInto, place.variable)) {
                body().looksInto.push_back(place.variable);
            }
        }
        if (context.checksLists && givesWayBack(context.copies[*copy])) {
            body().toldHolders = checkedAround(looksInto, context.copies[*copy].parameterTypes);
        }
    }
    for (const EarlyCall& call : earlyCalls) {
        if (!call.isCopied && !(call.givenBack && call.called == *copy)) {
            context.earlyLooks[call.called].push_back({.span = call.span, .known = call.known});
        }
    }
    const auto early = context.earlyLooks.extract(*copy);
    if (!early.empty()) {
        for (const EarlyLook& look : early.mapped()) {
            checkKnown(*copy, look);
        }
    }
}

// What a call took the copy to give back, now that all it may give is known.
void BodyChecker::checkKnown(std::uint32_t called, const EarlyLook& early) {
    const std::vector<ListPlace>& gives = context.copies[called].looksInto;
    const auto unknown =
        std::ranges::find_if(gives, [&](const ListPlace& place) { return !std::ranges::contains(early.known, place); });
    if (unknown != gives.end()) {
        reportKnownTooLate(called, early.span, *unknown);
    }
}

// A call whose types waited: its copy is found only now.
void BodyChecker::expectLooks(std::uint32_t called, EarlyLook early) {
    if (context.copies[called].state == BodyState::done) {
        checkKnown(called, early);
    } else {
        context.earlyLooks[called].push_back(std::move(early));
    }
}

// The call took what the copy gives for a new list, or for fewer of its inputs than it may be.
void BodyChecker::reportKnownTooLate(std::uint32_t called, base::Span span, const ListPlace& place) {
    const CopyInfo& gives = context.copies[called];
    const FunctionInfo& definition = context.functions[gives.definition];
    std::size_t parameter = place.variable;
    if (!gives.given.empty()) {
        for (std::size_t index = 0, given = 0; index < gives.given.size(); ++index) {
            if (gives.given[index] && given++ == place.variable) {
                parameter = index;
                break;
            }
        }
    }
    context.reportError(diagnostics::Kind::recursionNeedsReturnType, span,
                        std::format("`{}` may give back {}its `{}{}`, which no `return` had said yet at this call",
                                    context.nameOf(definition),
                                    std::ranges::contains(place.path, ListPlace::anElement) ? "a part of " : "",
                                    context.names.text(definition.parameterNames[parameter]),
                                    nameOfParts(gives.parameterTypes[place.variable], place.path)),
                        {copyInstead(std::format("copy what it gives: `{}.copy()`", context.textOf(span)), span)});
}

} // namespace check
