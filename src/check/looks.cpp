// Looks that change (docs/design/memory.md): `p := mut ps[3]` and `v := mut ball.velocity` name a place, as writing it
// out in full would, and `for p in mut ps` each element in turn. What may happen while a look is used later, and which
// changed copies nothing reads, is found once the body is finished (docs/architecture/looks.md).

#include "check/checker.h"
#include "check/follow.h"

#include <algorithm>
#include <format>
#include <map>
#include <set>

namespace check {

using program::Op;
using program::Type;

// A name's line, `mutAt` being the `mut` before its value, and `declared` the type written for it, if any.
void BodyChecker::defineNamed(const Operand& binding, const Operand& value, std::optional<base::Position> mutAt,
                              const Operand* declared) {
    if (mutAt) {
        defineLook(binding, value, *mutAt, declared);
    } else if (declared != nullptr && declared->slice) {
        refuseSliceUnneeded(binding, value, *declared);
    } else {
        define(binding, value, declared != nullptr ? std::optional(declared->type) : std::nullopt);
    }
}

// `p := mut ps[3]`: the name stands for the element or the field itself. `declared` is the type written for it, if any.
void BodyChecker::defineLook(const Operand& binding, Operand value, base::Position mutAt, const Operand* declared) {
    statementReturns(false);
    const base::NameId name{.value = binding.id};
    if (!mayDefine(name, binding.span, nullptr)) {
        return;
    }
    const base::Position at = binding.span.start;
    if (declared != nullptr) {
        settleMeeting(declared->type, value, value.span);
        if (const std::optional<ErrorCause> told = refuseTypedLook(binding, value, *declared)) {
            newBrokenLocal(name, Type::nothing, at, *told);
            return;
        }
        if (declared->slice) {
            value = asSlice(value, *declared->slice);
        }
    }
    if (nameChangingWindow(binding, value, mutAt) || nameWayBack(binding, value, mutAt)) {
        return;
    }
    const std::expected<std::uint32_t, ErrorCause> holder = lookHolder(value);
    if (!holder) {
        newBrokenLocal(name, Type::nothing, at, holder.error());
        return;
    }
    const bool inList = elementPlace(value).has_value();
    const Operand place = lookedAt(value);
    const std::uint32_t root = *place.placeLocal;
    if (inList) {
        body().locals[program::LocalId{.value = root}].name = name;
    }
    std::uint32_t local = root;
    if (inList && place.placePath.empty()) {
        context.scopes.define(name, {.kind = BindingKind::local, .id = root, .definedAt = at});
    } else {
        local = newLocal(name, value.type, at, LocalRole::variable).value;
        body().locals[program::LocalId{.value = local}].isLook = true;
        if (blocks.back().owner == BlockOwner::branch) {
            // Only a look after the `if` needs to know where it is.
            emit({.op = Op::lookAtPart, .first = local, .second = root, .third = addPath(place.placePath)});
        }
    }
    lookedParts.emplace(local, CopiedPart{.value = value.span, .holder = *holder, .mutAt = mutAt});
    startLook(local, {.local = root, .path = place.placePath}, binding.span);
}

// Why `x: f64 = mut xs[0]` can't have the type written, told: the name is the place itself, so nothing is converted.
// None for what `mut` can't name, which `lookHolder` tells.
std::optional<ErrorCause> BodyChecker::refuseTypedLook(const Operand& binding, const Operand& value,
                                                       const Operand& declared) {
    if (!elementPlace(value) && !value.placeLocal && givenLook(value) == nullptr) {
        return std::nullopt;
    }
    const std::string_view name = context.names.text({.value = binding.id});
    const std::string_view place = context.textOf(value.span);
    const GivenLook* slice = windowAmong(value);
    const std::string_view word = slice != nullptr && !declared.slice && !declared.look ? "slice " : "";
    if (value.type != declared.type) {
        const std::string type =
            std::string(word) + context.program.types.name(value.type, context.names,
                                                           static_cast<std::size_t>(context.checkOptions.maxTypeDepth));
        const std::string_view said = declared.slice ? "slice " : "";
        return context.reportError(
            diagnostics::Kind::mismatchedTypes, value.span,
            std::format("`{}` is {}, but `{}` is {}, and `mut` names it where it lies, never converted", name,
                        describe(declared.type), place, describe(value.type)),
            {{.text = std::format("write its own type: `{}: {}{} = mut {}`", name, said, type, place),
              .fix = diagnostics::Fix{.edits = {{.span = declared.span, .text = type}}}}});
    }
    if (!word.empty()) {
        const bool isSurely = windowLook(value) != nullptr && !slice->isWhole;
        return context.reportError(
            diagnostics::Kind::mismatchedTypes, value.span,
            std::format("`{}: {}` says a whole list, which can grow, but `{}` {} a slice", name,
                        context.textOf(declared.span), place, isSurely ? "is" : "may be"),
            {{.text = std::format("say so in its type: `{}: slice {} = mut {}`", name, context.textOf(declared.span),
                                  place),
              .fix = diagnostics::Fix{
                  .edits = {{.span = {.start = declared.span.start, .length = 0}, .text = std::string(word)}}}}});
    }
    return std::nullopt;
}

// `row := grid[1]` or `points := ship.points`: a list inside another value, or a value holding some, is looked at,
// never copied or moved out, and only to read (the user's rule, docs/design/memory.md). Its name is already free.
void BodyChecker::defineRow(const Operand& binding, const Operand& value, std::optional<Type> declared) {
    const base::NameId name{.value = binding.id};
    const base::Position at = binding.span.start;
    if (declared && !meets(value, *declared)) {
        reportMisfit(value, *declared, binding.span,
                     std::format("`{}` is {}, but this is {}", context.names.text(name), describe(*declared),
                                 describeOperand(value)));
        newLocal(name, *declared, at, LocalRole::variable);
        return;
    }
    const std::optional<std::uint32_t> holder = changeableHolder(value);
    const std::uint32_t local = lookAt(value);
    body().locals[program::LocalId{.value = local}].name = name;
    roles[local] = LocalRole::look;
    lookedParts.emplace(local, CopiedPart{.value = value.span, .holder = holder});
    context.scopes.define(name, {.kind = BindingKind::local, .id = local, .definedAt = at});
    startLook(local, {.local = local}, binding.span);
}

// A look without `mut` only reads.
diagnostics::Reported BodyChecker::reportLook(std::uint32_t local, base::Span span, std::string_view changer) {
    if (pickedLooks.contains(local)) {
        return reportPickedLook(local, span, changer);
    }
    if (givenLooks.contains(local) && !givenLooks.at(local).isWindow) {
        return reportGivenLook(local, span, changer);
    }
    const std::string_view name = context.names.text(body().locals[program::LocalId{.value = local}].name);
    const CopiedPart& looked = lookedParts.at(local);
    const std::string_view at = context.textOf(looked.value);
    std::vector<diagnostics::Help> help;
    if (looked.holder) {
        help.push_back(
            {.text = std::format("to change `{0}` itself, write `{1} := mut {0}`", at, name),
             .fix = diagnostics::Fix{.edits = {{.span = {.start = looked.value.start, .length = 0}, .text = "mut "}}}});
        takeOutLook(*help.back().fix, {local}, true);
    }
    const bool isList = context.program.types.isList(typeOfLocal(local));
    help.push_back(
        {.text = std::format("for {} of your own, copy it: `{} := {}.copy()`", isList ? "a list" : "one", name, at)});
    return context.reportError(diagnostics::Kind::lookCantChange, span,
                               changer.empty()
                                   ? std::format("`{}` can't change here: it only looks at `{}`", name, at)
                                   : std::format("`{}` changes `{}`, which only looks at `{}`", changer, name, at),
                               std::move(help));
}

// The variable a look may change a part of: the list's, for an element; or why there is none, told.
std::expected<std::uint32_t, ErrorCause> BodyChecker::lookHolder(const Operand& value) {
    if (const std::expected<void, ErrorCause> isOne = isValue(value); !isOne) {
        return std::unexpected(isOne.error());
    }
    if (value.kind == OperandKind::local && !unnamedChoices.contains(value.id)) {
        return std::unexpected(context.reportError(
            diagnostics::Kind::misplacedMut, value.span,
            std::format("`mut` names an element or a field, but `{}` is a whole variable, which has a name already",
                        context.textOf(value.span))));
    }
    if (const std::optional<diagnostics::Reported> told = reportNoWayBack(value)) {
        return std::unexpected(*told);
    }
    if (value.constName) {
        return changeableLocal(value);
    }
    if (!elementPlace(value) && !value.placeLocal) {
        return std::unexpected(context.reportError(
            diagnostics::Kind::mutNeedsVariable, value.span,
            "`mut` names an element of a list or a field of a variable, so that it can change, but this is neither"));
    }
    return changeableLocal(value);
}

// The look is in reach from here on, beside any other, at the same place too (the user's rule).
void BodyChecker::startLook(std::uint32_t local, Place place, base::Span span) {
    flowEvents.push_back({.at = nextInstruction(), .kind = FlowEvent::Kind::starts, .item = local, .span = span});
    looks[local] = std::move(place);
    openLooks.insert(local);
}

// The list a look lies in, the innermost; none for a variable's own, or a part of one; several where an `if` picked.
std::vector<ListPlace> BodyChecker::listsAround(std::uint32_t local) {
    std::vector<ListPlace> lists;
    for (ListPlace& place : everyPlace(placeOfVariable(local))) {
        const auto last = std::ranges::find(place.path.rbegin(), place.path.rend(), ListPlace::anElement);
        if (last != place.path.rend()) {
            place.path.erase(std::prev(last.base()), place.path.end());
            lists.push_back(std::move(place));
        }
    }
    return lists;
}

std::uint32_t BodyChecker::storageOf(std::uint32_t local) {
    return body().locals[program::LocalId{.value = local}].storage.value;
}

std::uint32_t BodyChecker::nextInstruction() {
    return static_cast<std::uint32_t>(body().instructions.size());
}

// A variable's name met in the code: a use of a look or a list, a read of a copy.
void BodyChecker::noteNamed(std::uint32_t local, base::Span span) {
    const bool holds = context.program.types.holdsList(typeOfLocal(local));
    if (holds || looks.contains(local) || copies.contains(local)) {
        flowEvents.push_back({.at = nextInstruction(), .kind = FlowEvent::Kind::uses, .item = local, .span = span});
    }
}

// The name just met was only of the whole: `ship.name` uses that part, and not a list moved out of another.
void BodyChecker::notePartNamed(const Operand& whole, const std::vector<std::uint32_t>& path, base::Span span) {
    if (flowEvents.empty()) {
        return;
    }
    FlowEvent& named = flowEvents.back();
    const bool isWhole = named.kind == FlowEvent::Kind::uses && named.span.start == whole.span.start &&
                         named.item == whole.placeLocal.value_or(whole.id);
    if (isWhole && context.program.types.holdsList(typeOfLocal(named.item))) {
        named.path = path;
        named.span = span;
    }
}

// What an `=` or `+=` changes was named to be changed, which reads no copy, nor the list an `=` replaces. Replacing
// through a look uses the look.
void BodyChecker::noteTarget(const Operand& target) {
    const bool isVariable = target.kind == OperandKind::local || target.placeLocal.has_value();
    const std::uint32_t local = target.placeLocal.value_or(target.id);
    const bool replacesOwn =
        (isListVariable(target) || isListPart(target)) && !body().locals[program::LocalId{.value = local}].isLook;
    if (!replacesOwn && (!isVariable || !copies.contains(target.placeLocal.value_or(target.id)))) {
        return;
    }
    const auto named = std::ranges::find_if(flowEvents.rbegin(), flowEvents.rend(), [&](const FlowEvent& event) {
        return event.span.start == target.span.start;
    });
    const bool isOwn = named != flowEvents.rend() && named->kind == FlowEvent::Kind::uses;
    if (isOwn && (!replacesOwn || named->item == local)) {
        flowEvents.erase(std::next(named).base());
    } else if (isOwn) {
        named->part = placeOfList(target);
    }
}

void BodyChecker::noteChangedCopy(std::uint32_t local, base::Span span) {
    if (copies.contains(local)) {
        flowEvents.push_back({.at = nextInstruction(), .kind = FlowEvent::Kind::changes, .item = local, .span = span});
    }
}

// The list changes size, which may move its elements: no look into it may be used after.
void BodyChecker::noteResized(std::uint32_t list, base::Span span) {
    cutLooksInto(placeOfVariable(list), FlowEvent::By::resized, span);
}

// The list, or the value holding some, changes size, is replaced or moved: no look at what lies inside it may be used
// after, nor, once moved, at itself. One inside another list of the same kind neither, as which of them it is isn't
// known.
void BodyChecker::cutLooksInto(const ListPlace& list, FlowEvent::By by, base::Span span, std::string_view function,
                               bool isList) {
    for (const std::uint32_t look : openLooks) {
        const ListPlace lies = placeOfPart(looks.at(look));
        // A list a call gave back goes straight to the elements, so it is lost with them, the list itself changed or
        // not. What is looked at where it lies is lost only when the whole variable is replaced.
        const bool isGiven = lies.path.empty() && comesFromGiven(lies);
        const bool atElements =
            isGiven && context.program.types.isList(typeOfLocal(lies.variable)) && comesFromGiven(lies, true);
        // Replaced through its own name, it shows the new one.
        const bool atVariable = isGiven && !atElements && by == FlowEvent::By::replaced && lies != list;
        const bool cuts = std::ranges::any_of(everyPlace(list), [&](const ListPlace& changed) {
            return std::ranges::any_of(everyPlace(lies), [&](const ListPlace& one) {
                if (!changed.holds(one)) {
                    return false;
                }
                // A function changes what it is given where it lies, so only a look into a list's block is lost.
                return atElements || (atVariable && !changed.inList()) ||
                       (by == FlowEvent::By::given ? !changed.holdsByItself(one)
                                                   : by == FlowEvent::By::holderMoved || one != changed);
            });
        });
        if (cuts) {
            flowEvents.push_back({.at = nextInstruction(),
                                  .kind = FlowEvent::Kind::changes,
                                  .item = look,
                                  .span = span,
                                  .by = by,
                                  .name = nameOfPlace(list),
                                  .inside = list.inList(),
                                  .function = std::string(function),
                                  .isList = isList});
        }
    }
}

// A whole value is replaced, `ball = ...`: no look at a part of it may be used after (the user's rule).
void BodyChecker::noteReplaced(const Place& replaced, base::Span span) {
    for (const std::uint32_t look : openLooks) {
        const bool holds = std::ranges::any_of(everyPlace(replaced), [&](const Place& whole) {
            return std::ranges::any_of(everyPlace(looks.at(look)), [&](const Place& place) {
                return storageOf(place.local) == storageOf(whole.local) && whole.path.size() < place.path.size() &&
                       ListPlace::startsWith(place.path, whole.path);
            });
        });
        if (holds) {
            flowEvents.push_back({.at = nextInstruction(),
                                  .kind = FlowEvent::Kind::changes,
                                  .item = look,
                                  .span = span,
                                  .by = FlowEvent::By::replaced});
        }
    }
}

// `p := ps[i]` or `v := ball.velocity` copied an element or a field: a change to it nobody reads is lost.
void BodyChecker::noteCopy(std::uint32_t local, const Operand& value) {
    const std::optional<ElementPlace> element = elementPlace(value);
    if (!element && !value.placeLocal) {
        return;
    }
    copies[local] = {.value = value.span, .holder = changeableHolder(value)};
    flowEvents.push_back({.at = nextInstruction(), .kind = FlowEvent::Kind::starts, .item = local, .span = value.span});
}

namespace {

// By a look, a copy or a list variable: the changes since, by their event, that no use of it met yet.
using Changes = std::map<std::uint32_t, std::set<std::uint32_t>>;

class ChangeFollower : public FlowFollower<Changes, ChangeFollower> {
public:
    ChangeFollower(const program::Function& function, const std::vector<FlowEvent>& events)
        : FlowFollower(function), function(function), events(events) {}

    void find() {
        follow();
    }

    static void join(Changes& into, const Changes& other) {
        for (const auto& [item, changes] : other) {
            into[item].insert(changes.begin(), changes.end());
        }
    }

    void startAgain() {
        next = 0;
    }

    void arrive(std::uint32_t index) {
        for (; next < events.size() && events[next].at <= index; ++next) {
            if (reached) {
                take(next);
            }
        }
        if (reached && leavesAt(index)) {
            noteLeftWithout(index);
        }
    }

    void visit(std::uint32_t) {}

    // Each change with the first use after it, in the order written, and the changes that can happen at all.
    std::map<std::uint32_t, std::uint32_t> usedAfter;
    std::set<std::uint32_t> happens;
    // Each move of the caller's list out of a `mut` parameter after which the function may end with no new one there,
    // by the first place it may: a return, or the body's end.
    std::map<std::uint32_t, std::uint32_t> leftWithout;

private:
    bool leavesAt(std::uint32_t index) const {
        return index == function.instructions.size() ||
               function.instructions[program::InstructionId{.value = index}].op == program::Op::returnValue;
    }

    // The only change noted of a `mut` parameter itself is its move.
    void noteLeftWithout(std::uint32_t index) {
        for (const auto& [item, changes] : now) {
            if (!function.locals[program::LocalId{.value = item}].byAddress) {
                continue;
            }
            for (const std::uint32_t change : changes) {
                leftWithout.try_emplace(change, index);
            }
        }
    }

    // Looks named in an `if`'s branches go on as the one after it, so what changed in a branch is remembered there.
    std::uint32_t itemOf(std::uint32_t local) const {
        program::LocalId item = function.locals[program::LocalId{.value = local}].storage;
        while (function.locals[item].pickedAs) {
            item = *function.locals[item].pickedAs;
        }
        return item.value;
    }

    void take(std::uint32_t index) {
        const FlowEvent& event = events[index];
        const std::uint32_t item = itemOf(event.item);
        std::set<std::uint32_t>& changes = now[item];
        const auto pathOf = [&](std::uint32_t change) -> const std::vector<std::uint32_t>& {
            return events[change].path;
        };
        switch (event.kind) {
        case FlowEvent::Kind::starts:
            if (event.part) {
                std::erase_if(changes, [&](std::uint32_t change) {
                    return events[change].part && event.part->holds(*events[change].part);
                });
                break;
            }
            // A part given a new value inside a whole that was moved: that uses the whole.
            for (const std::uint32_t change : changes) {
                if (pathOf(change).size() < event.path.size() && ListPlace::startsWith(event.path, pathOf(change))) {
                    usedAfter.try_emplace(change, index);
                }
            }
            std::erase_if(changes,
                          [&](std::uint32_t change) { return ListPlace::startsWith(pathOf(change), event.path); });
            break;
        case FlowEvent::Kind::changes:
            changes.insert(index);
            happens.insert(index);
            break;
        case FlowEvent::Kind::uses:
            // A part moved away is used by naming it, what holds it, or what is in it.
            std::erase_if(changes, [&](std::uint32_t change) {
                // Named by an `=` that gives the part moved away a new list.
                if (event.part && events[change].part && event.part->holds(*events[change].part)) {
                    return false;
                }
                const bool meets = ListPlace::mayMeet(pathOf(change), event.path);
                if (meets) {
                    usedAfter.try_emplace(change, index);
                }
                return meets;
            });
            break;
        }
        if (changes.empty()) {
            now.erase(item);
        }
    }

    const program::Function& function;
    const std::vector<FlowEvent>& events;
    std::uint32_t next = 0;
};

} // namespace

/*
 * Once the body is finished: each change that a look's later use forbids, each list used after it was moved or not
 * given back to the caller, and each copy whose changes nothing reads. Only where the body holds no other mistake, as
 * what a mistake left out could be a `return`. A function checked where it is written is told the errors too, for every
 * call at once; a copy's warnings wait for its calls, which know what a `T` is. Costs nothing in a body with no look,
 * no move and no changed copy; else it grows with the body, walked again for loops inside loops.
 */
void BodyChecker::checkLooks() {
    const bool anyChange = std::ranges::contains(flowEvents, FlowEvent::Kind::changes, &FlowEvent::kind);
    const bool joinsNoProgram = scratch.has_value();
    if (!anyChange || (joinsNoProgram && (!copy || uncalledBody)) || context.errorsSoFar() != context.lookErrors) {
        return;
    }
    ChangeFollower follower(body(), flowEvents);
    follower.find();
    const std::size_t errorsBefore = context.errorsSoFar();
    std::set<std::uint32_t> lost;
    // One change may both cut a look off and change what a plain name reads: told once, by the look cut off.
    std::set<std::pair<std::uint32_t, std::uint32_t>> cutOff;
    for (const auto& [change, use] : follower.usedAfter) {
        if (flowEvents[change].by != FlowEvent::By::changed) {
            cutOff.emplace(flowEvents[change].item, flowEvents[change].span.start.value);
        }
    }
    for (const std::uint32_t change : follower.happens) {
        const FlowEvent& event = flowEvents[change];
        const auto use = follower.usedAfter.find(change);
        if (event.by != FlowEvent::By::copy) {
            if (use != follower.usedAfter.end()) {
                if (event.by != FlowEvent::By::changed || !cutOff.contains({event.item, event.span.start.value})) {
                    reportLookedInto(event, flowEvents[use->second], use->second < change);
                }
            } else if (const auto left = follower.leftWithout.find(change); left != follower.leftWithout.end()) {
                reportNotRefilled(event, left->second);
            }
        } else if (!joinsNoProgram && use == follower.usedAfter.end() && lost.insert(event.item).second) {
            warnLostChange(event);
        }
    }
    context.lookErrors += context.errorsSoFar() - errorsBefore;
}

// Met before the change, the use is a loop's next round's.
void BodyChecker::reportLookedInto(const FlowEvent& change, const FlowEvent& useEvent, bool nextRound) {
    const base::Span use = useEvent.span;
    const auto nameOf = [&](std::uint32_t local) {
        return context.names.text(body().locals[program::LocalId{.value = local}].name);
    };
    const std::string_view look = nameOf(change.item);
    const std::uint32_t line = context.lineOf(use.start);
    const std::string used = nextRound
                                 ? std::format("`{}` is used again on line {}, in the loop's next round", look, line)
                                 : std::format("`{}` is used on line {}", look, line);
    if (change.by == FlowEvent::By::changed) {
        if (change.check) {
            stopChangeUnderName(change, used);
        } else {
            reportChangedUnderName(change, used);
        }
        return;
    }
    if (change.by == FlowEvent::By::given && !change.isList) {
        context.report(diagnostics::Kind::lookedInto, change.span,
                       std::format("`{}` still looks into `{}`, and `{}` may change the lists in it here; {}", look,
                                   change.name, change.function, used),
                       {{.text = std::format("do this after the last use of `{}`", look)}});
        return;
    }
    if (change.by == FlowEvent::By::given) {
        context.report(diagnostics::Kind::lookedInto, change.span,
                       std::format("`{}` still looks into {}`{}`, and `{}` may change the size of {} here; {}", look,
                                   change.inside ? "a list inside " : "", change.name, change.function,
                                   change.inside ? "one" : "it", used),
                       {{.text = std::format("do this after the last use of `{}`", look)}});
        return;
    }
    if (change.inside) {
        context.report(diagnostics::Kind::lookedInto, change.span,
                       std::format("`{}` still looks into a list inside `{}`, so no list there can {} here; {}", look,
                                   change.name, change.by == FlowEvent::By::resized ? "change size" : "be replaced",
                                   used),
                       {{.text = std::format("do this after the last use of `{}`", look)}});
        return;
    }
    switch (change.by) {
    case FlowEvent::By::moved:
        reportUsedAfterMove(change, useEvent);
        return;
    case FlowEvent::By::holderMoved:
        context.report(
            diagnostics::Kind::lookedInto, change.span,
            std::format("`{0}` still looks into `{1}`, so `{1}` can't be moved here; {2}", look, change.name, used),
            {{.text = std::format("do this after the last use of `{}`", look)}});
        return;
    case FlowEvent::By::resized:
        context.report(
            diagnostics::Kind::lookedInto, change.span,
            std::format("`{0}` still looks into `{1}`, so `{1}` can't change size here; {2}", look, change.name, used),
            {{.text = std::format("do this after the last use of `{}`", look)}});
        return;
    case FlowEvent::By::replaced:
        context.report(diagnostics::Kind::lookedInto, change.span,
                       std::format("`{0}` still looks into `{1}`, so `{1}` can't be replaced here; {2}", look,
                                   context.textOf(change.span), used),
                       {{.text = std::format("do this after the last use of `{}`", look)}});
        return;
    case FlowEvent::By::given:
    case FlowEvent::By::copy:
    case FlowEvent::By::changed:
        return;
    }
}

void BodyChecker::warnLostChange(const FlowEvent& change) {
    const CopiedPart& copied = copies.at(change.item);
    const std::string_view name = context.names.text(body().locals[program::LocalId{.value = change.item}].name);
    std::vector<diagnostics::Help> help;
    if (copied.holder) {
        const std::string_view holder =
            context.names.text(body().locals[program::LocalId{.value = *copied.holder}].name);
        help.push_back(
            {.text = std::format("did you mean `{} := mut {}`? It changes `{}`", name, context.textOf(copied.value),
                                 holder),
             .fix = diagnostics::Fix{.edits = {{.span = {.start = copied.value.start, .length = 0}, .text = "mut "}}}});
    }
    context.report(diagnostics::Kind::lostChange, change.span,
                   std::format("`{0}` is a copy, so this change is lost: `{0}` is never read after it", name),
                   std::move(help));
}

} // namespace check
