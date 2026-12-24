// A plain name keeps its value (docs/design/plain-names.md): `first := ships[0]` only looks at a big element, so a part
// of it changed by any other name can't be read through `first` afterwards. Each change notes the plain names it is
// under, and the walk over the finished body finds which are read (looks.cpp, docs/architecture/looks.md). Where only
// the running program knows whether two positions are one, `ships[i]` and `ships[j]`, it checks before the change.

#include "check/checker.h"

#include <algorithm>
#include <format>
#include <ranges>
#include <utility>

namespace check {

using program::Op;
using program::Type;

void ExactPlace::add(ExactStep step) {
    // A window's element is one of its list's, a step taken already.
    if (std::exchange(isWindow, false)) {
        steps.back().position = step.position;
        steps.back().windows.append_range(step.windows);
        return;
    }
    steps.push_back(std::move(step));
}

// The variable a value read by these instructions is in, and the steps from it; none for one with no name.
std::optional<ExactPlace> BodyChecker::stepsRead(program::InstructionId read) {
    std::vector<ExactStep> innermostFirst;
    const program::Instruction* from = &body().instructions[read];
    while (from->op == Op::listElement || from->op == Op::tuplePart) {
        innermostFirst.push_back(
            from->op == Op::tuplePart
                ? ExactStep{.part = from->second}
                : ExactStep{.part = ListPlace::anElement, .position = program::InstructionId{.value = from->second}});
        from = &body().instructions[program::InstructionId{.value = from->first}];
    }
    if (from->op != Op::readLocal && from->op != Op::readPlace) {
        return std::nullopt;
    }
    ExactPlace place = {.variable = from->first};
    if (from->op == Op::readPlace) {
        for (const std::uint32_t part : pathAt(from->second)) {
            place.steps.push_back({.part = part});
        }
    }
    place.steps.append_range(std::views::reverse(innermostFirst));
    return place;
}

// The variable a value is written through, a look's own name too, and the steps from it.
std::optional<ExactPlace> BodyChecker::stepsWritten(const Operand& value) {
    if (value.kind == OperandKind::local) {
        return ExactPlace{.variable = value.id};
    }
    if (value.placeLocal) {
        ExactPlace place = {.variable = *value.placeLocal};
        for (const std::uint32_t part : value.placePath) {
            place.steps.push_back({.part = part});
        }
        return place;
    }
    return value.kind == OperandKind::value ? stepsRead({.value = value.id}) : std::nullopt;
}

// Where a value lies, through every look on the way.
ExactPlaces BodyChecker::exactPlaces(const Operand& value) {
    const std::optional<ExactPlace> written = stepsWritten(value);
    if (!written) {
        return {.isAll = false};
    }
    ExactPlaces all = exactPlacesOf(written->variable);
    for (ExactPlace& place : all.places) {
        for (const ExactStep& step : written->steps) {
            place.add(step);
        }
    }
    return all;
}

// Grows with the sides of the `if`s on the way.
ExactPlaces BodyChecker::exactPlacesOf(std::uint32_t local) {
    if (pickedLooks.contains(local)) {
        return placesPicked(local);
    }
    if (const auto given = givenLooks.find(local); given != givenLooks.end()) {
        const GivenLook& look = given->second;
        // One a call gave back has the call for its ends, a list, not an interval.
        if (!look.isWindow || context.program.types.isList(body().instructions[look.ends].type)) {
            return placesGiven(local);
        }
        ExactPlaces all = exactPlaces(look.list);
        for (ExactPlace& place : all.places) {
            place.add({.part = ListPlace::anElement, .windows = {look.ends}});
            place.isWindow = true;
        }
        return all;
    }
    const auto holder = lookHolders.find(local);
    if (holder == lookHolders.end()) {
        return placesOfField(local);
    }
    ExactPlaces all = exactPlaces(holder->second);
    for (ExactPlace& place : all.places) {
        if (const auto element = elementLooks.find(local); element != elementLooks.end()) {
            place.add({.part = ListPlace::anElement, .position = element->second.position});
        } else if (const auto round = loopRounds.find(local); round != loopRounds.end()) {
            place.add({.part = ListPlace::anElement, .position = round->second});
        }
    }
    return all;
}

// A variable itself; or a field looked at with `mut` on a side of an `if`, `mut fleet.lead`.
ExactPlaces BodyChecker::placesOfField(std::uint32_t local) {
    const program::Local& variable = body().locals[program::LocalId{.value = local}];
    ExactPlaces all;
    if (!variable.isLook) {
        all.places.push_back({.variable = variable.storage.value});
        return all;
    }
    const auto look = looks.find(local);
    if (look == looks.end() || look->second.local == local) {
        all.isAll = false;
        return all;
    }
    all = exactPlacesOf(look->second.local);
    for (ExactPlace& place : all.places) {
        for (const std::uint32_t part : look->second.path) {
            place.add({.part = part});
        }
    }
    return all;
}

// What an `if` picked: each side's place, only where that side ran.
ExactPlaces BodyChecker::placesPicked(std::uint32_t picked) {
    ExactPlaces all;
    for (const std::uint32_t side : pickedFrom(picked)) {
        ExactPlaces ofSide = exactPlacesOf(side);
        all.isAll = all.isAll && ofSide.isAll;
        for (ExactPlace& place : ofSide.places) {
            place.sides.push_back({.picked = picked, .side = side});
            all.places.push_back(std::move(place));
        }
    }
    return all;
}

// What a call gave back: each argument it may be, or the part of it. Where the function always gives one and the same,
// that is its place as if written out; else only the running program knows. A list that may be a window lies in the
// one it is a window into, at elements only the running program knows.
ExactPlaces BodyChecker::placesGiven(std::uint32_t given) {
    const GivenLook& look = givenLooks.at(given);
    const bool mayBeWindow = look.mayBeWindow && context.program.types.isList(typeOfLocal(given));
    const bool isOne = look.inputs.size() == 1 && !look.mayBeNew && !mayBeWindow;
    // One given by where it lies is a whole list.
    const bool inList = mayBeWindow && !body().locals[program::LocalId{.value = given}].isLook;
    const auto isUnknown = [](const ExactStep& step) { return step.part == ListPlace::anElement && !step.position; };
    ExactPlaces all = {.isAll = !look.mayBeNew};
    for (std::uint32_t input = 0; input < look.inputs.size(); ++input) {
        ExactPlaces inside = exactPlaces(look.inputs[input].argument);
        all.isAll = all.isAll && inside.isAll;
        for (ExactPlace& place : inside.places) {
            for (const std::uint32_t part : look.inputs[input].path) {
                place.add({.part = part});
            }
            if (place.isWindow && !inList) {
                all.isAll = false;
                continue;
            }
            // What lies in a window lies in its list.
            if (place.isWindow) {
                place.steps.pop_back();
            }
            const bool isKnown =
                isOne && (!place.given || place.given->isKnown) && std::ranges::none_of(place.steps, isUnknown);
            place.given = {.look = given, .input = input, .steps = place.steps.size(), .isKnown = isKnown};
            place.isWindow = inList;
            if (inList) {
                place.steps.push_back({.part = ListPlace::anElement, .inGiven = true});
            }
            all.places.push_back(std::move(place));
        }
    }
    return all;
}

// The sides that must have run for both; none where one `if` would need two of its sides.
static std::optional<std::vector<program::SideRan>> sidesOfBoth(const ExactPlace& one, const ExactPlace& other) {
    std::vector<program::SideRan> sides = one.sides;
    for (const program::SideRan& ran : other.sides) {
        const auto same = std::ranges::find(sides, ran.picked, &program::SideRan::picked);
        if (same == sides.end()) {
            sides.push_back(ran);
        } else if (*same != ran) {
            return std::nullopt;
        }
    }
    return sides;
}

static std::optional<std::int64_t> sumOf(std::optional<std::int64_t> one, std::optional<std::int64_t> other) {
    std::int64_t sum = 0;
    return one && other && !__builtin_add_overflow(*one, *other, &sum) ? std::optional(sum) : std::nullopt;
}

// A window in another starts where both starts together lead.
WrittenSpan BodyChecker::writtenSpan(const ExactStep& step) {
    if (step.inGiven) {
        return {};
    }
    WrittenSpan span = {.first = 0};
    for (const program::InstructionId window : step.windows) {
        const WrittenWindowEnds ends = writtenEndsOf(window);
        span = {.first = sumOf(span.first, ends.first), .past = sumOf(sumOf(span.first, ends.last), 1)};
    }
    if (step.position) {
        span.first = sumOf(span.first, writtenWhole(*step.position));
        span.past = sumOf(span.first, 1);
    }
    return step.position || !step.windows.empty() ? span : WrittenSpan{};
}

// Whether both lead to one place, or share an element where one is a window; an element whose position isn't known may
// be any.
Meeting BodyChecker::stepsMeeting(const ExactStep& one, const ExactStep& other) {
    if (one.part != other.part) {
        return Meeting::never;
    }
    if (one.part != ListPlace::anElement) {
        return Meeting::always;
    }
    if (one.position && other.position && one.windows == other.windows && !one.inGiven && !other.inGiven) {
        return sameRead(*one.position, *other.position);
    }
    const WrittenSpan left = writtenSpan(one);
    const WrittenSpan right = writtenSpan(other);
    const auto endsBefore = [](const WrittenSpan& before, const WrittenSpan& after) {
        return before.past && after.first && *before.past <= *after.first;
    };
    // An empty window ends before it starts.
    if (endsBefore(left, right) || endsBefore(right, left) || endsBefore(left, left) || endsBefore(right, right)) {
        return Meeting::never;
    }
    return left.first && left.past && right.first && right.past ? Meeting::always : Meeting::maybe;
}

static program::ElementsAt elementsAt(const ExactStep& step) {
    return {.windows = step.windows, .position = step.position};
}

// What to ask while running to know whether one place is the other or lies in it: positions to compare, and whether
// what a call gave back lies there. Nothing where it surely does, none where it surely doesn't, or where a position
// isn't known (not asked yet).
std::optional<program::NameCheck> BodyChecker::whenMeeting(const ExactPlace& named, ExactPlace changed) {
    if (named.variable != changed.variable) {
        return std::nullopt;
    }
    const bool isAsked = named.given && !named.given->isKnown;
    // None for a whole variable given back.
    const std::size_t given = isAsked ? named.given->steps : 0;
    // It lies in a window given back, or is one: which elements that covers is asked by where they lie, not by
    // position.
    const bool isInWindow = isAsked && named.steps.size() > given && named.steps[given].inGiven;
    // Changed as a whole around what was given back: the part of it at the same steps. One in a list there is cut off,
    // an error of its own.
    for (std::size_t step = changed.steps.size(); step < given; ++step) {
        if (named.steps[step].part == ListPlace::anElement) {
            return std::nullopt;
        }
        changed.steps.push_back(named.steps[step]);
    }
    // All of a window changed around a list given back replaces that list, cut off too. A struct given back is looked
    // at where it lies, so whether that is in the window can be asked.
    const auto isWhole = [](const ExactStep& step) { return !step.windows.empty() && !step.position; };
    if (isAsked && !body().locals[program::LocalId{.value = named.given->look}].isLook &&
        std::ranges::any_of(std::span(changed.steps).first(given), isWhole)) {
        return std::nullopt;
    }
    const auto isKnown = [](const ExactStep& step) {
        return !step.inGiven && (step.position || !step.windows.empty());
    };
    program::NameCheck when;
    for (std::size_t step = 0; step < std::min(named.steps.size(), changed.steps.size()); ++step) {
        const ExactStep& left = named.steps[step];
        const ExactStep& right = changed.steps[step];
        const Meeting meeting = stepsMeeting(left, right);
        if (meeting == Meeting::never || (meeting == Meeting::maybe && !isKnown(right))) {
            return std::nullopt;
        }
        if (meeting == Meeting::always || (step < given && !isKnown(left)) || (step == given && isInWindow)) {
            continue;
        }
        if (!isKnown(left)) {
            return std::nullopt;
        }
        when.positions.emplace_back(elementsAt(left), elementsAt(right));
    }
    if (isAsked) {
        when.given = program::GivenLiesAt{
            .look = {.value = named.given->look}, .variable = {.value = named.variable}, .steps = {}};
        for (const ExactStep& step : std::span(changed.steps).first(given)) {
            when.given->steps.push_back(step.part == ListPlace::anElement
                                            ? program::PlaceStep{.elements = elementsAt(step)}
                                            : program::PlaceStep{.part = step.part});
        }
        if (isInWindow) {
            when.given->elements = {elementsAt(named.steps[given]), changed.steps.size() > given
                                                                        ? elementsAt(changed.steps[given])
                                                                        : program::ElementsAt{}};
        }
    }
    return when;
}

// A position as an event's path has it; one not written as a number may be every element.
static std::uint32_t partAtPosition(std::optional<std::int64_t> position) {
    const bool fits = position && *position >= 0 && *position < std::int64_t{ListPlace::anElement};
    return fits ? static_cast<std::uint32_t>(*position) : ListPlace::anElement;
}

// The step as an event's path has it: a part's number, or a position.
std::uint32_t BodyChecker::partOfStep(const ExactStep& step) {
    return step.part != ListPlace::anElement || !step.position ? step.part : partAtPosition(writtenSpan(step).first);
}

// Which of the window's elements the change is one of: `part[1]` for `u[2]`, `part` being `u[1 .. 3]`.
std::uint32_t BodyChecker::partInWindow(const ExactStep& window, const ExactStep& changed) {
    const std::optional<std::int64_t> start = writtenSpan(window).first;
    const std::optional<std::int64_t> at = changed.position ? writtenSpan(changed).first : std::nullopt;
    return start && at ? partAtPosition(*at - *start) : ListPlace::anElement;
}

std::vector<std::uint32_t> BodyChecker::pathOfSteps(std::span<const ExactStep> steps) {
    std::vector<std::uint32_t> path;
    for (const ExactStep& step : steps) {
        path.push_back(partOfStep(step));
    }
    return path;
}

// The steps as they are written, `fuel` or `crew[1]`, up to a position not written as a number; nothing where they
// begin with one, as after a list's own name.
std::string BodyChecker::nameOfSteps(Type type, std::span<const ExactStep> steps) {
    std::string name;
    for (const ExactStep& step : steps) {
        const program::BuiltType& shape = context.program.types.shape(type);
        const std::uint32_t part = partOfStep(step);
        const bool isElement = step.part == ListPlace::anElement;
        const bool isNamed = !isElement && !shape.names.empty();
        if (part == ListPlace::anElement || (name.empty() && !isNamed)) {
            break;
        }
        name += isNamed ? std::format("{}{}", name.empty() ? "" : ".", context.names.text(shape.names[part]))
                        : std::format("[{}]", part);
        type = isElement ? shape.element : shape.parts[part];
    }
    return name;
}

// `first := ships[0]` or `for ship in ships`, no `mut`, looking at the element itself; or what an `if` picked, one side
// at least being so; or a window, or what a call gave back.
bool BodyChecker::isPlainLook(std::uint32_t local) {
    if (loopRounds.contains(local)) {
        return roles[local] == LocalRole::loopVariable;
    }
    if (pickedLooks.contains(local)) {
        return std::ranges::any_of(pickedFrom(local), [&](std::uint32_t side) { return isPlainLook(side); });
    }
    const auto looked = lookedParts.find(local);
    return looked != lookedParts.end() && !looked->second.mutAt;
}

// Each way the change may be to what the name looks at. Just one, with nothing to ask, where it surely is, whichever
// sides ran; else each to be asked while running.
std::vector<NameMet> BodyChecker::meetingsWithName(std::uint32_t look, const ExactPlaces& changed) {
    const ExactPlaces lies = exactPlacesOf(look);
    const bool isPicked = pickedLooks.contains(look);
    bool isSure = lies.isAll && changed.isAll;
    std::vector<NameMet> all;
    for (const ExactPlace& named : lies.places) {
        const std::uint32_t side = isPicked ? named.sides.back().side : look;
        for (const ExactPlace& place : changed.places) {
            std::optional<std::vector<program::SideRan>> sides = sidesOfBoth(named, place);
            if (!sides) {
                continue;
            }
            // Through what a call gave back: its `mut` argument was told as changed; one named with `mut` is not asked
            // yet.
            if (place.given) {
                isSure = false;
                continue;
            }
            // A side with `mut` is a live name, and one with a value of its own is changed by no other.
            std::optional<program::NameCheck> when = isPlainLook(side) ? whenMeeting(named, place) : std::nullopt;
            if (!when) {
                isSure = false;
                continue;
            }
            const std::span<const ExactStep> inside =
                std::span(place.steps).subspan(std::min(named.steps.size(), place.steps.size()));
            std::vector<std::uint32_t> path = pathOfSteps(inside);
            if (named.isWindow && place.steps.size() >= named.steps.size()) {
                path.insert(path.begin(), partInWindow(named.steps.back(), place.steps[named.steps.size() - 1]));
            }
            isSure = isSure && when->positions.empty() && !when->given && (all.empty() || all.front().path == path);
            when->sides = *std::move(sides);
            // Two arguments in one list ask the same.
            if (std::ranges::any_of(all, [&](const NameMet& met) {
                    return met.path == path && met.when.sides == when->sides && met.when.given == when->given &&
                           met.when.positions == when->positions;
                })) {
                continue;
            }
            const bool isGiven = named.given && named.given->look == side && !named.isWindow;
            all.push_back({.side = side,
                           .when = *std::move(when),
                           .name = named.isWindow ? "" : nameOfSteps(typeOfLocal(look), inside),
                           .path = std::move(path),
                           .isWindow = named.isWindow,
                           .input = isGiven ? std::optional(named.given->input) : std::nullopt});
        }
    }
    if (isSure && !all.empty()) {
        all.resize(1);
        all.front().when = {};
    }
    return all;
}

// The position in what is changed, `i` in `u[i]`, where that is all that isn't known in it.
std::optional<program::InstructionId> BodyChecker::positionTold(const Operand& changed) {
    const std::optional<ElementLook> element = elementOf(changed);
    if (!element) {
        return std::nullopt;
    }
    const std::string_view list = context.textOf(element->written);
    const std::string_view written = context.textOf(changed.span);
    const bool isElement = written.starts_with(std::format("{}[", list)) && written.find(']') == written.size() - 1;
    return isElement && list.find_first_of("([") == std::string_view::npos ? std::optional(element->position)
                                                                           : std::nullopt;
}

// What is written there is about to change: each plain name in reach that looks at it, or at a part of it, or at what
// holds it, may not read that part any more. Where only the running program knows whether it does, it checks, before
// anything changes. Grows with the names in reach, and with the sides an `if` picked from.
void BodyChecker::noteChangedUnderNames(const Operand& changed, base::Span at) {
    std::optional<ExactPlaces> places;
    for (const std::uint32_t look : openLooks) {
        if (!isPlainLook(look)) {
            continue;
        }
        if (!places) {
            places = exactPlaces(changed);
        }
        for (NameMet& met : meetingsWithName(look, *places)) {
            std::optional<std::uint32_t> check;
            if (!met.when.sides.empty() || !met.when.positions.empty() || met.when.given) {
                check = static_cast<std::uint32_t>(context.program.nameChecks.size());
                context.program.nameChecks.push_back(std::move(met.when));
                emit({.op = Op::checkNameKept, .first = *check, .at = at.start});
            }
            flowEvents.push_back({.at = nextInstruction(),
                                  .kind = FlowEvent::Kind::changes,
                                  .item = look,
                                  .span = at,
                                  .by = FlowEvent::By::changed,
                                  .name = std::move(met.name),
                                  .path = std::move(met.path),
                                  .check = check,
                                  .side = met.side,
                                  .input = met.input,
                                  .written = met.isWindow ? std::string(context.textOf(changed.span)) : "",
                                  .position = met.isWindow ? positionTold(changed) : std::nullopt});
        }
    }
}

// An element read through a plain name, `first.crew[0]`: only that part of it was used, not the whole list.
void BodyChecker::noteElementNamed(const Operand& read) {
    const std::optional<ExactPlace> place = stepsWritten(read);
    if (!place || !isPlainLook(place->variable)) {
        return;
    }
    const auto named = std::ranges::find_if(flowEvents.rbegin(), flowEvents.rend(), [&](const FlowEvent& event) {
        return event.kind == FlowEvent::Kind::uses && event.item == place->variable &&
               event.span.start == read.span.start;
    });
    if (named != flowEvents.rend()) {
        named->path = pathOfSteps(place->steps);
        named->span = read.span;
    }
}

// Each round of a loop over a list reads its next element there, so a plain name it is reached by is used until the
// loop ends.
void BodyChecker::noteLoopedOver(const Operand& over) {
    const std::optional<ExactPlace> place = stepsWritten(over);
    if (place && isPlainLook(place->variable)) {
        std::vector<std::uint32_t> path = pathOfSteps(place->steps);
        path.push_back(ListPlace::anElement);
        flowEvents.push_back({.at = nextInstruction(),
                              .kind = FlowEvent::Kind::uses,
                              .item = place->variable,
                              .span = over.span,
                              .path = std::move(path)});
    }
}

// "`, so its `fuel` can't change here; `first` is used on line 3", the first mark ending what was looked at; for a
// window "so `u[1]` can't".
static std::string cantChange(const FlowEvent& change, std::string_view used) {
    const std::string changed = !change.written.empty() ? std::format("`{}`", change.written)
                                : change.name.empty()   ? "it"
                                                        : std::format("its `{}`", change.name);
    return std::format("`, so {} can't change here; {}", changed, used);
}

// "`pick(ships, i)` gave back `ships[3]`, and `best` still looks at it, so its `fuel` can't change here", the number
// being the change's, as only the function knows its own.
program::ApartCheck BodyChecker::sayGaveBack(const FlowEvent& change, std::string_view used) {
    const std::uint32_t looking = change.side.value_or(change.item);
    const GivenInput& input = givenLooks.at(looking).inputs[*change.input];
    const std::span<const std::uint32_t> path = input.path;
    if (givenLooks.at(looking).isValues) {
        return {.before = std::format("`{}` still looks at {}{}", nameOfLocal(change.item),
                                      sayGiven(input.argument, path), cantChange(change, used).substr(1))};
    }
    const std::string start = std::format("`{}` gave back ", context.textOf(lookedParts.at(looking).value));
    const std::string end = std::format(", and `{}` still looks at it{}", nameOfLocal(change.item),
                                        std::string_view(cantChange(change, used)).substr(1));
    const auto element = std::ranges::find(path, ListPlace::anElement);
    if (element == path.end()) {
        return {.before = start + sayGiven(input.argument, path) + end};
    }
    const std::string_view written = context.textOf(input.argument.span);
    const auto& given = change.check ? context.program.nameChecks[*change.check].given : std::nullopt;
    const auto before = static_cast<std::size_t>(element - path.begin());
    const std::optional<program::ElementsAt> changed =
        given ? given->steps[given->steps.size() - path.size() + before].elements : std::nullopt;
    // The number told is the list's own: neither one in a window given to the function, nor in one changed.
    const bool isInWindow = path.front() == ListPlace::anElement && mayBeWindow(input.argument);
    if (!changed || !changed->windows.empty() || isInWindow || written.contains('(') ||
        std::ranges::count(path, ListPlace::anElement) > 1) {
        return {.before = std::format("{}a part of `{}`{}", start, written, end)};
    }
    Type list = input.argument.type;
    for (const std::uint32_t part : path.first(before)) {
        list = context.program.types.shape(list).parts[part];
    }
    const Type held = context.program.types.shape(list).element;
    return {.before = std::format("{}`{}{}[", start, written, nameOfParts(input.argument.type, path.first(before))),
            .position = changed->position,
            .after = std::format("]{}`{}", nameOfParts(held, path.subspan(before + 1)), end)};
}

// "`first` still looks at `ships[0]`, so its `fuel` can't change here", and where it is read again. While running, an
// element's position is told as the number it is.
program::ApartCheck BodyChecker::sayStillLooks(const FlowEvent& change, std::string_view used) {
    if (change.input) {
        return sayGaveBack(change, used);
    }
    const std::uint32_t looking = change.side.value_or(change.item);
    const std::string start = std::format("`{}` still looks at `", nameOfLocal(change.item));
    const std::string end = cantChange(change, used);
    if (const auto round = loopRounds.find(looking); round != loopRounds.end()) {
        const std::string_view list = context.textOf(loopedOver.at(looking).span);
        if (list.contains('(')) {
            return {.before = std::format("`{}` still looks into `{}{}", nameOfLocal(change.item), list, end)};
        }
        return {.before = std::format("{}{}[", start, list), .position = round->second, .after = "]" + end};
    }
    const auto element = elementLooks.find(looking);
    // Written in brackets, `(fleet[1])`, a list's text would begin with half of them.
    if (change.check && element != elementLooks.end() && !context.textOf(element->second.written).contains('(')) {
        return {.before = std::format("{}{}[", start, context.textOf(element->second.written)),
                .position = element->second.position,
                .after = "]" + end};
    }
    const std::string_view looked = context.textOf(lookedParts.at(looking).value);
    if (change.check && change.position) {
        const std::string_view list = std::string_view(change.written).substr(0, change.written.find('['));
        return {.before = std::format("{}{}`, so `{}[", start, looked, list),
                .position = change.position,
                .after = std::format("]` can't change here; {}", used)};
    }
    return {.before = std::format("{}{}{}", start, looked, end)};
}

// The same while compiling, where whichever side an `if` picked is changed: "`best` still looks at `a.lead` or
// `a.second`".
std::string BodyChecker::sayStillLooksAtAll(const FlowEvent& change, std::string_view used) {
    std::vector<std::string> places;
    for (const std::uint32_t side : pickedFrom(change.item)) {
        const std::string place(context.textOf(lookedParts.at(side).value));
        if (!std::ranges::contains(places, place)) {
            places.push_back(place);
        }
    }
    std::string text = std::format("`{}` still looks at {}", nameOfLocal(change.item), eitherOf(places));
    text.pop_back();
    return text + cantChange(change, used);
}

// The name is read later, so the check put before the change is needed.
void BodyChecker::stopChangeUnderName(const FlowEvent& change, std::string_view used) {
    program::NameCheck& check = context.program.nameChecks[*change.check];
    check.said = sayStillLooks(change, used);
    check.isNeeded = true;
}

// The two ways out: `.copy()` for the old value, `mut` for the live one, written on every side an `if` picked from.
std::vector<diagnostics::Help> BodyChecker::keepOrFollow(std::uint32_t local) {
    const std::string_view name = nameOfLocal(local);
    const auto picked = pickedLooks.find(local);
    const std::vector<std::uint32_t> sides = pickedFrom(local);
    const auto writing = [&](std::string_view before, std::string_view after) {
        if (picked == pickedLooks.end()) {
            return std::format("`{} := {}{}{}`", name, before.empty() ? "" : "mut ",
                               context.textOf(lookedParts.at(local).value), after);
        }
        return std::format("`{}` {}", before.empty() ? after : before,
                           picked->second.oneLine ? "on each side" : "in every branch");
    };
    diagnostics::Help keep = {.text = std::format("to keep the old value, write {}", writing("", ".copy()")),
                              .fix = diagnostics::Fix{}};
    diagnostics::Help follow = {.text = std::format("to follow the change, write {}", writing("mut", "")),
                                .fix = diagnostics::Fix{}};
    bool mayChange = true;
    for (const std::uint32_t side : sides) {
        const CopiedPart& looked = lookedParts.at(side);
        keep.fix->edits.append_range(copyInstead("", looked.value).fix->edits);
        follow.fix->edits.push_back({.span = {.start = looked.value.start, .length = 0}, .text = "mut "});
        mayChange = mayChange && looked.holder;
    }
    takeOutLook(*keep.fix, sides, false);
    std::vector<diagnostics::Help> help = {std::move(keep)};
    if (mayChange) {
        takeOutLook(*follow.fix, sides, true);
        help.push_back(std::move(follow));
    }
    return help;
}

// `used` says where the name is read again. Never a loop's own name: which element its round is on, only the running
// program knows.
void BodyChecker::reportChangedUnderName(const FlowEvent& change, std::string_view used) {
    context.report(diagnostics::Kind::lookedInto, change.span,
                   pickedLooks.contains(change.item) ? sayStillLooksAtAll(change, used)
                                                     : sayStillLooks(change, used).before,
                   keepOrFollow(change.item));
}

} // namespace check
