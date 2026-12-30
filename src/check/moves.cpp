// `b := a` and `b = a` hand a list over (the user's rule, docs/design/memory.md): its elements stay where they are, and
// `a` can't be read until `=` gives it a new one. A tuple or struct holding lists moves so too, whole, and a list may
// be moved out of a field, the other fields still there. Found once the body is finished, with what looks and changed
// copies ask (looks.cpp), as a later line, or a loop's next round, may be the use.

#include "check/checker.h"

#include <format>

namespace check {

using program::Op;
using program::Type;

// The help that writes `.copy()` after the list moved at `list`.
diagnostics::Help copyInstead(std::string text, base::Span list) {
    const base::Span after = {.start = {.value = list.start.value + list.length}, .length = 0};
    return {.text = std::move(text), .fix = diagnostics::Fix{.edits = {{.span = after, .text = ".copy()"}}}};
}

// A variable whose value is a list or holds some.
bool BodyChecker::isListVariable(const Operand& value) const {
    return value.kind == OperandKind::local && holdsList(value);
}

// The same, a variable's part: `ship.points`.
bool BodyChecker::isListPart(const Operand& value) const {
    return value.placeLocal && holdsList(value);
}

program::Type BodyChecker::typeOfLocal(std::uint32_t local) {
    return body().locals[program::LocalId{.value = local}].type;
}

// `target` is the line's start, `b :=` or `b =`. Settles a waiting list, as the type it must have if there is one; a
// list a loop runs over stays, as the loop still reads it. Why it can't be moved, told.
std::optional<ErrorCause> BodyChecker::mayMove(Operand& list, const std::string& target, std::optional<Type> declared) {
    if (const UnnamedChoice* choice = lookedChoice(list)) {
        return maySidesMove(*choice, declared);
    }
    if (givenLook(list)) {
        return reportGivenMoved(list);
    }
    const std::uint32_t local = list.placeLocal.value_or(list.id);
    if (list.byLook || body().locals[program::LocalId{.value = local}].isLook) {
        return reportMovedOut(list);
    }
    if (roles[local] == LocalRole::parameter) {
        return reportParameterMoved(list);
    }
    if (isWaiting(list) && declared && context.program.types.isList(*declared)) {
        settleAs(list.id, *declared, list.span);
    }
    if (const std::optional<ErrorCause> told = settleWhole(list)) {
        return told;
    }
    const ListPlace place = placeOfList(list).value();
    const Frame* loop = loopOver(place);
    if (!loop) {
        return std::nullopt;
    }
    const std::string_view name = context.textOf(list.span);
    const std::string copied = std::format("{}{}{}.copy()", target, target.empty() ? "" : " ", name);
    return context.reportError(
        diagnostics::Kind::lookedInto, list.span,
        std::format("`{}` can't be moved while the loop on line {} runs over {}", name, context.lineOf(loop->at),
                    loopedText(place, *loop->loopedList)),
        {{.text = "move it after the loop"}, copyInstead(std::format("or copy it: `{}`", copied), list.span)});
}

// A list inside another stays there: moved out, it would leave a hole (the user's rule, docs/design/memory.md). What
// only looks at a variable's part can't move it either.
diagnostics::Reported BodyChecker::reportMovedOut(const Operand& list) {
    const std::string_view name = context.textOf(list.span);
    const std::optional<ListPlace> place = placeOfList(list);
    if (place && unnamedChoices.contains(place->variable)) {
        return context.reportError(
            diagnostics::Kind::movedOutOfList, list.span,
            std::format("`{}` can't be moved out of what `{}` only looks at", name, nameOfLocal(place->variable)),
            {copyInstead(std::format("copy it: `{}.copy()`", name), list.span)});
    }
    if (place && !place->inList() && pickedLooks.contains(place->variable)) {
        return reportPickedMoved(place->variable, list);
    }
    const auto given = place ? givenLooks.find(place->variable) : givenLooks.end();
    const std::string why =
        !place || place->inList() ? std::format("`{}` belongs to the list it is in, so it can't be moved out", name)
        : given != givenLooks.end()
            ? std::format("`{}` is part of `{}`, which {}, so it can't be moved", name, nameOfLocal(place->variable),
                          sayLooked(given->second))
            : std::format("`{}` only looks at `{}`, so it can't be moved", name, nameOfPlace(*place));
    return context.reportError(diagnostics::Kind::movedOutOfList, list.span, why,
                               {copyInstead(std::format("copy it: `{}.copy()`", name), list.span)});
}

// A parameter is the caller's own value, which it may still use; a field read by a later one's default is the struct's.
diagnostics::Reported BodyChecker::reportParameterMoved(const Operand& list) {
    const std::string_view name = context.textOf(list.span);
    const diagnostics::Help help = copyInstead(std::format("copy it: `{}.copy()`", name), list.span);
    if (info->builds) {
        return context.reportError(diagnostics::Kind::movedOutOfList, list.span,
                                   std::format("`{}` belongs to the `{}` being built, so it can't be moved out", name,
                                               context.names.text(info->name)),
                                   {help});
    }
    // `again = xs`: the function gets `xs` too, so saying `keep` would not help.
    if (filling || defaultOf) {
        return context.reportError(
            diagnostics::Kind::movedOutOfList, list.span,
            std::format("`{}` still needs `{}` itself, so a default can't take it", context.nameOf(*info), name),
            {help});
    }
    const base::NameId parameter = body().locals[program::LocalId{.value = list.placeLocal.value_or(list.id)}].name;
    const auto found = std::ranges::find(info->parameterNames, parameter);
    if (found == info->parameterNames.end()) {
        return context.reportError(
            diagnostics::Kind::notBuiltYet, list.span,
            std::format("`{}` is the caller's, and keeping it, with `keep`, isn't built yet", name), {help});
    }
    // Storing it, the function keeps it, which its first line must say (the user's rule, docs/design/parameters.md).
    const auto index = static_cast<std::size_t>(found - info->parameterNames.begin());
    const std::string_view parameterName = context.names.text(parameter);
    const std::string type =
        context.program.types.name(body().locals[program::LocalId{.value = static_cast<std::uint32_t>(index)}].type,
                                   context.names, static_cast<std::size_t>(context.checkOptions.maxTypeDepth));
    // An unnamed function keeps only what the type taking it says (the user's choice, docs/design/function-values.md).
    if (info->isUnnamed) {
        const std::string sayKeep = "hand it over: say `keep` in the type of the parameter taking the function";
        const std::string example = std::format(", as in `f: keep {} -> ...`, or give a function with a name", type);
        return context.reportError(
            diagnostics::Kind::needsKeep, list.span,
            std::format("`{}` stores `{}`, which is only lent to it", context.nameOf(*info), name),
            {{.text = sayKeep + example}, copyInstead(std::format("or store a copy: `{}.copy()`", name), list.span)});
    }
    const lex::TokenIndex token = info->parameterTokens[index];
    const bool typed = context.tokens.tokens[{.value = token.value + 1}].kind() == lex::TokenKind::colon;
    const base::Span at = {.start = info->parameterSpans[index].start, .length = 0};
    // Without a written type, only the word is added.
    const std::string written =
        typed ? std::format("keep {}: {}", parameterName, type) : std::format("keep {}", parameterName);
    return context.reportError(diagnostics::Kind::needsKeep, list.span,
                               std::format("`{}` stores `{}`, so write `{}`", context.nameOf(*info), name, written),
                               {{.text = std::format("hand it over: `{}`", written),
                                 .fix = diagnostics::Fix{.edits = {{.span = at, .text = "keep "}}}},
                                copyInstead(std::format("or store a copy: `{}.copy()`", name), list.span)});
}

// Whether a value may be kept by what takes it: a variable's, or a part of one, is moved, a fresh one given over, one
// inside a list neither. Why not, told; a value holding no list may.
std::optional<ErrorCause> BodyChecker::mayOwn(Operand& value, const std::string& target, std::optional<Type> wanted) {
    if (!holdsList(value)) {
        return std::nullopt;
    }
    if (wanted) {
        settleMeeting(*wanted, value, value.span);
    }
    // `(xs, grow(xs))` would keep the changed list, not the one the line read (the user's rule, parameters.md).
    if (const std::optional<ErrorCause> told = refuseChangedUnread(value)) {
        return told;
    }
    if (isListVariable(value) || isListPart(value)) {
        return mayMove(value, target, wanted);
    }
    // A written one's parts are asked for as it is written.
    return elementPlace(value) ? std::optional<ErrorCause>(reportMovedOut(value)) : std::nullopt;
}

// The value for what keeps it, which it may (mayOwn) and whose type it meets; `to` is what a move goes into, as
// written.
program::InstructionId BodyChecker::own(const Operand& value, Type type, MovedInto into, const std::string& to) {
    if (!holdsList(value) || isWritten(value)) {
        return widened(value, type, value.span);
    }
    if (isListVariable(value) || isListPart(value)) {
        const program::InstructionId taken = takeList(value);
        if (const UnnamedChoice* choice = lookedChoice(value)) {
            noteSidesMoved(*choice, into, to);
        } else {
            noteMoved(value, into, to);
        }
        return widened(valueOperand(taken, value.type, value.span), type, value.span);
    }
    if (body().instructions[program::InstructionId{.value = value.id}].op == Op::tuplePart) {
        return widened(valueOperand(takePart(value), value.type, value.span), type, value.span);
    }
    return widened(value, type, value.span);
}

// A use of its own, as in `a, b := xs, xs` both names are read before the first is moved.
program::InstructionId BodyChecker::takeList(const Operand& list) {
    if (!list.placeLocal) {
        noteNamed(list.id, list.span);
        return emit({.op = Op::takeLocal, .type = list.type, .first = list.id});
    }
    flowEvents.push_back({.at = nextInstruction(),
                          .kind = FlowEvent::Kind::uses,
                          .item = *list.placeLocal,
                          .span = list.span,
                          .path = list.placePath});
    return emit({.op = Op::takePlace, .type = list.type, .first = *list.placeLocal, .second = addPath(list.placePath)});
}

// A part of a value with no name, as in `xs, n := ([1, 2], 3)`: the whole goes into a nameless variable, once, and the
// part is moved out of that, so what nobody takes is freed with it.
program::InstructionId BodyChecker::takePart(const Operand& value) {
    std::vector<std::uint32_t> path;
    program::InstructionId whole = {.value = value.id};
    while (body().instructions[whole].op == Op::tuplePart) {
        path.insert(path.begin(), body().instructions[whole].second);
        whole = {.value = body().instructions[whole].first};
    }
    auto found = takenApart.find(whole.value);
    if (found == takenApart.end()) {
        const program::LocalId local = addLocal({}, body().instructions[whole].type, LocalRole::variable);
        emit({.op = Op::writeLocal, .first = local.value, .second = whole.value});
        found = takenApart.emplace(whole.value, local.value).first;
    }
    return emit({.op = Op::takePlace, .type = value.type, .first = found->second, .second = addPath(path)});
}

// From here on the variable, or that part of it, holds a list, also in a loop's next round, where one moved in the last
// is made anew.
void BodyChecker::noteListMade(const Place& place, base::Span span) {
    flowEvents.push_back({.at = nextInstruction(),
                          .kind = FlowEvent::Kind::starts,
                          .item = place.local,
                          .span = span,
                          .path = place.path});
    notePartInLooks(placeOfPart(place), FlowEvent::Kind::starts, span);
}

void BodyChecker::noteMoved(const Operand& list, MovedInto into, const std::string& to) {
    cutLooksInto(placeOfList(list).value(), FlowEvent::By::holderMoved, list.span);
    flowEvents.push_back({.at = nextInstruction(),
                          .kind = FlowEvent::Kind::changes,
                          .item = list.placeLocal.value_or(list.id),
                          .span = list.span,
                          .by = FlowEvent::By::moved,
                          .name = to,
                          .isList = context.program.types.isList(list.type),
                          .into = into,
                          .path = list.placePath});
    notePartInLooks(placeOfList(list).value(), FlowEvent::Kind::changes, list.span);
    noteStillRead(placeOfList(list).value());
}

// A look at what holds the part, `s` at `ship` for `ship.points`, shows it empty once moved, so it may not be used
// until the part has a new list.
void BodyChecker::notePartInLooks(const ListPlace& part, FlowEvent::Kind kind, base::Span span) {
    for (const std::uint32_t look : openLooks) {
        for (const ListPlace& whole : everyPlace(placeOfPart(looks.at(look)))) {
            if (!whole.holds(part) || whole == part) {
                continue;
            }
            flowEvents.push_back(
                {.at = nextInstruction(),
                 .kind = kind,
                 .item = look,
                 .span = span,
                 .by = FlowEvent::By::holderMoved,
                 .name = nameOfPlace(part),
                 .path = {part.path.begin() + static_cast<std::ptrdiff_t>(whole.path.size()), part.path.end()},
                 .part = part});
            break;
        }
    }
}

// What the line has named and not used yet, as `xs` in `print(xs, [xs])`, is used after the move. A number in it was
// read as it was named, so only changing it is, `bump(y[1], keptLength(y))`: noted on it for that.
void BodyChecker::noteStillRead(const ListPlace& moved) {
    for (Operand& waiting : operands) {
        if (!holdsList(waiting)) {
            const std::optional<ListPlace> small = placeOfList(waiting);
            if (small && mayHold(moved, *small)) {
                waiting.movedAwayIn = moved.variable;
            }
            continue;
        }
        // An element too, `grid[0]`, which goes with its list.
        const std::optional<ListPlace> found = placeOfList(waiting);
        if (!found) {
            continue;
        }
        const ListPlace& place = *found;
        if (mayHold(place, moved) || mayHold(moved, place)) {
            flowEvents.push_back({.at = nextInstruction(),
                                  .kind = FlowEvent::Kind::uses,
                                  .item = moved.variable,
                                  .span = waiting.span,
                                  .sameLine = true,
                                  .path = place.path});
        }
    }
}

// The list `a = value` gives the variable or part `target` at `place`, checked to fit and not yet stored; none when it
// can't be, told. A waiting list takes the type it is given, and waits on if that says too little.
std::optional<BodyChecker::GivenList> BodyChecker::givenList(const Place& place, const Operand& given, Operand value) {
    Operand target = given;
    settleMeeting(target.type, value, value.span);
    takeSettledTypes(target);
    const std::string_view name = context.textOf(target.span);
    const std::uint32_t local = place.local;
    if (refuseIfReplacedInLoop(placeOfPart(place), target.span)) {
        return std::nullopt;
    }
    if (isWaiting(target) && value.kind == OperandKind::writtenList && !value.clashes && !holdsEmptyStruct(value)) {
        const std::expected<bool, ErrorCause> waits = waitsAfter({.local = local}, writtenKind(value), value);
        if (!waits) {
            return std::nullopt;
        }
        if (*waits) {
            return GivenList{.value = emitGiven({.local = local}, value)};
        }
    }
    if (isWaiting(target) || !mayBecome(value, target.type)) {
        if (const std::expected<void, ErrorCause> isOne = isValue(value); !isOne) {
            noteGivenBroken(target, isOne.error());
            return std::nullopt;
        }
    }
    const auto typeNow = [&] { return place.path.empty() ? typeOfLocal(local) : target.type; };
    if (const std::optional<ErrorCause> told =
            mayOwn(value, std::format("{} =", name), isWaiting(target) ? std::nullopt : std::optional(typeNow()))) {
        noteGivenBroken(target, *told);
        return std::nullopt;
    }
    if (isWaiting(target)) {
        const Type valueType = defaultType(value);
        if (!context.program.types.isList(valueType)) {
            noteGivenBroken(target, context.reportError(
                                        diagnostics::Kind::mismatchedTypes, value.span,
                                        std::format("`{}` is a list, but this is {}", name, describeOperand(value))));
            return std::nullopt;
        }
        if (!waitsAfter({.local = local}, {.known = WaitingKind::Known::type, .type = valueType}, value)) {
            return std::nullopt;
        }
    }
    const Type type = typeNow();
    if (!meets(value, type)) {
        reportMisfit(value, type, target.span,
                     place.path.empty() && settledLists.contains(local)
                         ? becameText(local, value)
                         : std::format("`{}` is {}, but this is {}", name, describe(type), describeOperand(value)));
        return std::nullopt;
    }
    return GivenList{.value = own(value, type, MovedInto::assignment, std::string(name)),
                     .movedFrom = isListVariable(value) ? std::optional(value.id) : std::nullopt};
}

// The variable or part holds its new list. A look into the old one may be used no more, told once where its line moved
// that away, as a swap does.
void BodyChecker::noteListGiven(const Place& place, base::Span span, bool movedAway) {
    if (!movedAway) {
        cutLooksInto(placeOfPart(place), FlowEvent::By::replaced, span);
    }
    // A look stays the look it was, its place now holding another list.
    if (!body().locals[program::LocalId{.value = place.local}].isLook) {
        noteListMade(place, span);
    }
}

// The caller's list was moved out of a `mut` parameter, and the function may end at `leftAt`, a `return` or the body's
// end, without giving it a new one (the user's rule, docs/design/parameters.md).
void BodyChecker::reportNotRefilled(const FlowEvent& move, std::uint32_t leftAt) {
    const std::string_view name = context.textOf(move.span);
    std::string end = std::format("`{}` ends", context.nameOf(*info));
    if (leftAt < body().instructions.size()) {
        const base::Position word = body().instructions[program::InstructionId{.value = leftAt}].at;
        if (word != base::Position{}) {
            end = std::format("the `return` on line {}", context.lineOf(word));
        }
    }
    context.report(diagnostics::Kind::notRefilled, move.span,
                   std::format("`{}` is the caller's, so once moved it needs a new {} before {}", name,
                               move.isList ? "list" : "value", end),
                   {{.text = move.isList ? std::format("give it one, such as an empty one: `{} = []`", name)
                                         : std::format("give it one: `{} = ...`", name)},
                    copyInstead(std::format("or keep it, and move a copy: `{}.copy()`", name), move.span)});
}

void BodyChecker::reportUsedAfterMove(const FlowEvent& move, const FlowEvent& use) {
    const std::string_view name = context.textOf(move.span);
    const std::uint32_t line = context.lineOf(move.span.start);
    // Used above the move, or by the move itself: in the loop's next round.
    const bool nextRound = use.span.start.value <= move.span.start.value;
    std::string moved;
    std::string copied = std::format("{}.copy()", name);
    switch (move.into) {
    case MovedInto::definition:
        moved = std::format("moved to `{}`", move.name);
        copied = std::format("{} := {}", move.name, copied);
        break;
    case MovedInto::assignment:
        moved = std::format("moved to `{}`", move.name);
        copied = std::format("{} = {}", move.name, copied);
        break;
    case MovedInto::namedList:
        moved = std::format("moved into `{}`", move.name);
        break;
    case MovedInto::writtenList:
        moved = "moved into a list";
        break;
    case MovedInto::writtenTuple:
        moved = "moved into a tuple";
        break;
    case MovedInto::structure:
        moved = std::format("moved into a `{}`", move.name);
        break;
    case MovedInto::unpacking:
        moved = "taken apart";
        break;
    case MovedInto::kept:
        moved = std::format("kept by `{}`", move.name);
        break;
    }
    if (use.sameLine) {
        context.report(diagnostics::Kind::usedAfterMove, use.span,
                       std::format("this reads `{}` after `{}` was {}, later on the same line",
                                   context.textOf(use.span), name, moved),
                       {copyInstead(std::format("to keep both, copy it: `{}.copy()`", name), move.span)});
        return;
    }
    const std::string when = nextRound ? "in an earlier round of the loop" : "so it can't be used any more";
    std::vector<diagnostics::Help> help = {
        copyInstead(std::format("to keep both, copy it on line {}: `{}`", line, copied), move.span)};
    if (use.path.size() >= move.path.size()) {
        context.report(diagnostics::Kind::usedAfterMove, use.span,
                       std::format("`{}` was {} on line {}, {}", name, moved, line, when), std::move(help));
        return;
    }
    // The whole, or a part holding the one moved out.
    help.push_back({.text = std::format("or give it a new one first: `{} = ...`", name)});
    context.report(diagnostics::Kind::usedAfterMove, use.span,
                   std::format("`{}` is incomplete: `{}` was {} on line {}{}",
                               nameOfPlace({.variable = use.item, .path = use.path}), name, moved, line,
                               nextRound ? ", " + when : ""),
                   std::move(help));
}

} // namespace check
