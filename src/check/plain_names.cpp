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
    // A window's element is some element of its list, a step taken already.
    if (std::exchange(isWindow, false)) {
        return;
    }
    steps.push_back(step);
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
        if (!look.isWindow || look.isWhole || look.calledCopy || !look.changed.empty()) {
            return {.isAll = false};
        }
        ExactPlaces all = exactPlaces(look.list);
        for (ExactPlace& place : all.places) {
            place.add({.part = ListPlace::anElement});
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

// Whether both lead to one place. An element of a window's, its position not known, may be any.
Meeting BodyChecker::stepsMeeting(const ExactStep& one, const ExactStep& other) {
    if (one.part != other.part) {
        return Meeting::never;
    }
    if (one.part != ListPlace::anElement) {
        return Meeting::always;
    }
    return one.position && other.position ? sameRead(*one.position, *other.position) : Meeting::maybe;
}

// The positions to compare while running to know whether one place is the other or lies in it; empty where it surely
// does, none where it surely doesn't, or where a position isn't known (not asked yet).
std::optional<std::vector<ExactPair>> BodyChecker::pairsToCompare(const ExactPlace& one, const ExactPlace& other) {
    if (one.variable != other.variable) {
        return std::nullopt;
    }
    std::vector<ExactPair> pairs;
    for (const auto& [left, right] : std::views::zip(one.steps, other.steps)) {
        const Meeting meeting = stepsMeeting(left, right);
        if (meeting == Meeting::never || (meeting == Meeting::maybe && !(left.position && right.position))) {
            return std::nullopt;
        }
        if (meeting == Meeting::maybe) {
            pairs.emplace_back(*left.position, *right.position);
        }
    }
    return pairs;
}

// The step as an event's path has it: a part's number, or a position written as one; any other may be every element.
std::uint32_t BodyChecker::partOfStep(const ExactStep& step) {
    if (step.part != ListPlace::anElement || !step.position) {
        return step.part;
    }
    const program::Instruction& position = body().instructions[*step.position];
    if (position.op != Op::integer) {
        return ListPlace::anElement;
    }
    const std::int64_t written = context.program.integers[{.value = position.first}];
    const bool fits = written >= 0 && written < std::int64_t{ListPlace::anElement};
    return fits ? static_cast<std::uint32_t>(written) : ListPlace::anElement;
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
// at least being so. A window is not asked yet.
bool BodyChecker::isPlainLook(std::uint32_t local) {
    if (loopRounds.contains(local)) {
        return roles[local] == LocalRole::loopVariable;
    }
    if (pickedLooks.contains(local)) {
        return std::ranges::any_of(pickedFrom(local), [&](std::uint32_t side) { return isPlainLook(side); });
    }
    const auto looked = lookedParts.find(local);
    return looked != lookedParts.end() && !looked->second.mutAt && !givenLooks.contains(local);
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
            // A side with `mut` is a live name, and one with a value of its own is changed by no other.
            std::optional<std::vector<ExactPair>> pairs =
                isPlainLook(side) ? pairsToCompare(named, place) : std::nullopt;
            if (!pairs) {
                isSure = false;
                continue;
            }
            const std::span<const ExactStep> inside =
                std::span(place.steps).subspan(std::min(named.steps.size(), place.steps.size()));
            std::vector<std::uint32_t> path = pathOfSteps(inside);
            isSure = isSure && pairs->empty() && (all.empty() || all.front().path == path);
            all.push_back({.side = side,
                           .when = {.sides = *std::move(sides), .positions = *std::move(pairs)},
                           .name = nameOfSteps(typeOfLocal(look), inside),
                           .path = std::move(path)});
        }
    }
    if (isSure && !all.empty()) {
        all.resize(1);
        all.front().when = {};
    }
    return all;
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
            if (!met.when.sides.empty() || !met.when.positions.empty()) {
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
                                  .side = met.side});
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

// "`, so its `fuel` can't change here; `first` is used on line 3", the first mark ending what was looked at.
static std::string cantChange(const FlowEvent& change, std::string_view used) {
    return std::format("`, so {} can't change here; {}",
                       change.name.empty() ? "it" : std::format("its `{}`", change.name), used);
}

// "`first` still looks at `ships[0]`, so its `fuel` can't change here", and where it is read again. While running, an
// element's position is told as the number it is.
program::ApartCheck BodyChecker::sayStillLooks(const FlowEvent& change, std::string_view used) {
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
    return {.before = std::format("{}{}{}", start, context.textOf(lookedParts.at(looking).value), end)};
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
    std::vector<diagnostics::Help> help = {std::move(keep)};
    if (mayChange) {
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
