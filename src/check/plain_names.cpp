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

// Where a value lies, through every look on the way; none where only the running program knows, as for what an `if`
// picked or a call gave back.
std::optional<ExactPlace> BodyChecker::exactPlace(const Operand& value) {
    const std::optional<ExactPlace> written = stepsWritten(value);
    std::optional<ExactPlace> place = written ? exactPlaceOf(written->variable) : std::nullopt;
    if (place) {
        for (const ExactStep& step : written->steps) {
            place->add(step);
        }
    }
    return place;
}

std::optional<ExactPlace> BodyChecker::exactPlaceOf(std::uint32_t local) {
    if (pickedLooks.contains(local)) {
        return std::nullopt;
    }
    if (const auto given = givenLooks.find(local); given != givenLooks.end()) {
        const GivenLook& look = given->second;
        if (!look.isWindow || look.isWhole || look.calledCopy || !look.changed.empty()) {
            return std::nullopt;
        }
        std::optional<ExactPlace> place = exactPlace(look.list);
        if (place) {
            place->add({.part = ListPlace::anElement});
            place->isWindow = true;
        }
        return place;
    }
    const program::Local& variable = body().locals[program::LocalId{.value = local}];
    const auto holder = lookHolders.find(local);
    if (holder == lookHolders.end()) {
        return variable.isLook ? std::nullopt : std::optional(ExactPlace{.variable = variable.storage.value});
    }
    std::optional<ExactPlace> place = exactPlace(holder->second);
    if (!place) {
        return std::nullopt;
    }
    if (const auto element = elementLooks.find(local); element != elementLooks.end()) {
        place->add({.part = ListPlace::anElement, .position = element->second.position});
    } else if (const auto round = loopRounds.find(local); round != loopRounds.end()) {
        place->add({.part = ListPlace::anElement, .position = round->second});
    }
    return place;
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

// `first := ships[0]` or `for ship in ships`, no `mut`, looking at the element itself. A window is not asked yet.
bool BodyChecker::isPlainLook(std::uint32_t local) {
    if (loopRounds.contains(local)) {
        return roles[local] == LocalRole::loopVariable;
    }
    const auto looked = lookedParts.find(local);
    return looked != lookedParts.end() && !looked->second.mutAt && !givenLooks.contains(local);
}

// What is written there is about to change: each plain name in reach that looks at it, or at a part of it, or at what
// holds it, may not read that part any more. Where only the running program knows whether it does, it checks, before
// anything changes. Grows with the names in reach.
void BodyChecker::noteChangedUnderNames(const Operand& changed, base::Span at) {
    std::optional<ExactPlace> place;
    for (const std::uint32_t look : openLooks) {
        if (!isPlainLook(look)) {
            continue;
        }
        if (!place && !(place = exactPlace(changed))) {
            return;
        }
        const std::optional<ExactPlace> lies = exactPlaceOf(look);
        std::optional<std::vector<ExactPair>> pairs = lies ? pairsToCompare(*lies, *place) : std::nullopt;
        if (!pairs) {
            continue;
        }
        std::optional<std::uint32_t> check;
        if (!pairs->empty()) {
            check = static_cast<std::uint32_t>(context.program.nameChecks.size());
            context.program.nameChecks.push_back({.positions = *std::move(pairs)});
            emit({.op = Op::checkNameKept, .first = *check, .at = at.start});
        }
        const std::span<const ExactStep> inside =
            std::span(place->steps).subspan(std::min(lies->steps.size(), place->steps.size()));
        flowEvents.push_back({.at = nextInstruction(),
                              .kind = FlowEvent::Kind::changes,
                              .item = look,
                              .span = at,
                              .by = FlowEvent::By::changed,
                              .name = nameOfSteps(typeOfLocal(look), inside),
                              .path = pathOfSteps(inside),
                              .check = check});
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

// "`first` still looks at `ships[0]`, so its `fuel` can't change here", and where it is read again. While running, an
// element's position is told as the number it is.
program::ApartCheck BodyChecker::sayStillLooks(const FlowEvent& change, std::string_view used) {
    const std::string start = std::format("`{}` still looks at `", nameOfLocal(change.item));
    const std::string end = std::format("`, so {} can't change here; {}",
                                        change.name.empty() ? "it" : std::format("its `{}`", change.name), used);
    if (const auto round = loopRounds.find(change.item); round != loopRounds.end()) {
        const std::string_view list = context.textOf(loopedOver.at(change.item).span);
        if (list.contains('(')) {
            return {.before = std::format("`{}` still looks into `{}{}", nameOfLocal(change.item), list, end)};
        }
        return {.before = std::format("{}{}[", start, list), .position = round->second, .after = "]" + end};
    }
    const auto element = elementLooks.find(change.item);
    // Written in brackets, `(fleet[1])`, a list's text would begin with half of them.
    if (change.check && element != elementLooks.end() && !context.textOf(element->second.written).contains('(')) {
        return {.before = std::format("{}{}[", start, context.textOf(element->second.written)),
                .position = element->second.position,
                .after = "]" + end};
    }
    return {.before = std::format("{}{}{}", start, context.textOf(lookedParts.at(change.item).value), end)};
}

// The name is read later, so the check put before the change is needed.
void BodyChecker::stopChangeUnderName(const FlowEvent& change, std::string_view used) {
    program::NameCheck& check = context.program.nameChecks[*change.check];
    check.said = sayStillLooks(change, used);
    check.isNeeded = true;
}

// `used` says where the name is read again. Never a loop's own name: which element its round is on, only the running
// program knows.
void BodyChecker::reportChangedUnderName(const FlowEvent& change, std::string_view used) {
    const CopiedPart& looked = lookedParts.at(change.item);
    const std::string_view name = nameOfLocal(change.item);
    const std::string_view at = context.textOf(looked.value);
    std::vector<diagnostics::Help> help = {
        copyInstead(std::format("to keep the old value, write `{} := {}.copy()`", name, at), looked.value)};
    if (looked.holder) {
        help.push_back(
            {.text = std::format("to follow the change, write `{} := mut {}`", name, at),
             .fix = diagnostics::Fix{.edits = {{.span = {.start = looked.value.start, .length = 0}, .text = "mut "}}}});
    }
    context.report(diagnostics::Kind::lookedInto, change.span, sayStillLooks(change, used).before, std::move(help));
}

} // namespace check
