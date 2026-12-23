// A choice on one line of lists, or of places with `mut`, is the long `if` it stands for (docs/design/memory.md). A
// name it is given to is defined on each side and joined after it, as an `if`'s branches do. With no name, each side is
// looked at by a nameless local, or owned by one if it is a new list, and only what keeps the choice moves the picked
// one (docs/architecture/looks.md).

#include "check/checker.h"

#include <algorithm>
#include <format>

namespace check {

using program::Op;
using program::Type;

// The `mut` before the side whose nodes begin at `begin`, if any: only signs, which are nodes after it, stand between.
std::optional<base::Position> BodyChecker::sideMut(std::uint32_t begin) const {
    lex::TokenIndex before = context.node(begin).token;
    while (true) {
        --before.value;
        const lex::TokenKind kind = context.tokens.tokens[before].kind();
        if (kind == lex::TokenKind::mutKeyword) {
            return context.spanOf(before).start;
        }
        if (kind == lex::TokenKind::thenKeyword || kind == lex::TokenKind::elseKeyword) {
            return std::nullopt;
        }
    }
}

// Where a definition's whole value is a choice, that choice names what it picks, and so does one that is a whole side
// of it.
void BodyChecker::noteNamedChoice(std::uint32_t definition) {
    const lex::TokenIndex next = {.value = context.node(definition).token.value + 1};
    if (context.tokens.tokens[next].kind() == lex::TokenKind::mutKeyword) {
        return;
    }
    std::vector<std::size_t> named;
    std::vector<std::uint32_t> sides = {definition - 1};
    bool anyMut = false;
    while (!sides.empty()) {
        std::uint32_t side = sides.back();
        sides.pop_back();
        while (context.node(side).kind == parse::NodeKind::paren) {
            --side;
        }
        if (context.node(side).kind != parse::NodeKind::choice) {
            continue;
        }
        const auto found = std::ranges::find(choices.rbegin(), choices.rend(), side, &ChoiceNodes::node);
        named.push_back(static_cast<std::size_t>(choices.rend() - found) - 1);
        anyMut = anyMut || found->firstMut || found->secondMut;
        if (!found->secondMut) {
            sides.push_back(side - 1);
        }
        if (!found->firstMut) {
            sides.push_back(found->second - 1);
        }
    }
    for (const std::size_t choice : named) {
        choices[choice].isNamed = true;
        choices[choice].anyMut = anyMut;
    }
}

// How the innermost choice goes on, its first value known: lists and places with `mut` as branches, named where the
// choices around it are and the name is free.
BodyChecker::ChoiceForm BodyChecker::formOfChoice(const Operand& first) {
    const OpenChoice& open = openChoices.back();
    if (open.form != ChoiceForm::value) {
        return open.form;
    }
    const bool isList = holdsList(first) || first.kind == OperandKind::writtenList;
    if (open.nodes.picksPlace) {
        return ChoiceForm::looked;
    }
    if (!isList && !(open.nodes.isNamed && open.nodes.anyMut)) {
        return ChoiceForm::value;
    }
    const bool mayName = std::ranges::all_of(openChoices, [](const OpenChoice& around) {
        return !around.nodes.isNamed || around.form == ChoiceForm::named || around.part == ChoicePart::first;
    });
    if (!open.nodes.isNamed || !mayName) {
        return isList ? ChoiceForm::looked : ChoiceForm::value;
    }
    const BindingKind taken = context.scopes.find({.value = choiceBinding().id}).kind;
    const bool isFree = taken == BindingKind::none || taken == BindingKind::partial;
    const Operand* declared = choiceType();
    if (!isFree || (declared && declared->kind == OperandKind::error)) {
        return isList ? ChoiceForm::looked : ChoiceForm::value;
    }
    return ChoiceForm::named;
}

// The name the open definition gives.
const Operand& BodyChecker::choiceBinding() const {
    return *std::ranges::find(operands.rbegin(), operands.rend(), OperandKind::binding, &Operand::kind);
}

// The type written for it, `x: List[f64] = ...`, right after it on the stack: a mistake if read wrong, none if left
// out.
const Operand* BodyChecker::choiceType() const {
    const auto after =
        std::ranges::find(operands.rbegin(), operands.rend(), OperandKind::binding, &Operand::kind).base();
    const bool isType =
        after != operands.end() && (after->kind == OperandKind::annotation || after->kind == OperandKind::error);
    return isType ? &*after : nullptr;
}

// The choice becomes an `if`. After a mistake in its condition nothing is built, but what follows still reads an `if`.
void BodyChecker::startBranches(OpenChoice& open, ChoiceForm form) {
    open.form = form;
    if (open.brokenCondition) {
        emit({.op = Op::ifStart, .first = 0});
    } else {
        body().instructions[open.start].op = Op::ifStart;
    }
    if (form == ChoiceForm::named) {
        frames.push_back({.kind = FrameKind::ifChain, .at = context.nodeSpan(open.nodes.node).start, .hasElse = true});
        openSide();
    }
}

void BodyChecker::openSide() {
    context.scopes.open();
    blocks.push_back({.owner = BlockOwner::branch});
}

// The name's line on this side, `x := value`, unless a choice inside gave it already.
void BodyChecker::nameSide(const Operand& value, std::optional<base::Position> mutAt) {
    if (value.kind != OperandKind::namedChoice) {
        const Operand binding = choiceBinding();
        const Operand* declared = choiceType();
        if (mutAt) {
            defineLook(binding, value, *mutAt, declared);
        } else {
            define(binding, value, declared ? std::optional(declared->type) : std::nullopt);
        }
    }
    endBlock();
}

// The name after both sides, as after an `if`, but told here where their types differ.
Operand BodyChecker::endNamedChoice(const OpenChoice& open, const Operand& second, base::Span span) {
    nameSide(second, open.nodes.secondMut);
    emit({.op = Op::ifEnd});
    const Frame frame = std::move(frames.back());
    frames.pop_back();
    const Operand binding = choiceBinding();
    const base::NameId name = {.value = binding.id};
    std::vector<Binding> sides;
    for (const auto& branch : frame.branches) {
        sides.push_back(std::ranges::find(branch, name, &std::pair<base::NameId, Binding>::first)->second);
    }
    Operand result = {.kind = OperandKind::namedChoice, .span = span, .type = Type::nothing};
    const bool wrong = std::ranges::any_of(
        sides, [&](const Binding& side) { return side.kind == BindingKind::broken || brokenLocals.contains(side.id); });
    if (wrong) {
        leaveAfterIf(name, frame);
        return result;
    }
    if (!kindOfBranches(sides)) {
        const ErrorCause told = reportSidesDiffer(open.first.value(), second, open.nodes.node);
        breakEmptyLists(sides, told);
        newBrokenLocal(name, Type::nothing, binding.span.start, told);
        return result;
    }
    const Binding joinedSides = joinBranches(name, frame.at, sides);
    if (const auto picked = pickedLooks.find(joinedSides.id); picked != pickedLooks.end()) {
        picked->second.oneLine = true;
    }
    context.scopes.define(name, joinedSides);
    result.type = typeOfLocal(joinedSides.id);
    return result;
}

ErrorCause BodyChecker::reportSidesDiffer(const Operand& first, const Operand& second, std::uint32_t node) {
    return context.reportError(diagnostics::Kind::mismatchedTypes, context.nodeSpan(node),
                               std::format("the values after `then` and `else` have one type, but these are {} and {}",
                                           describeOperand(first), describeOperand(second)));
}

// One side of a choice with no name, as a local: a look at a place, or the owner of a new list. `value` is then
// that local for a new list, and stays the place as written for a look.
Binding BodyChecker::lookAtSide(Operand& value) {
    const auto bindingOf = [&](program::LocalId local) {
        return Binding{.kind = BindingKind::local, .id = local.value, .definedAt = value.span.start};
    };
    // One inside this choice has its local already, as an `if` inside a branch.
    if (value.kind == OperandKind::local && unnamedChoices.contains(value.id)) {
        return bindingOf({.value = value.id});
    }
    if (leavesWaiting(value)) {
        const program::LocalId local = addWaitingList({}, value.span, value);
        value = {.kind = OperandKind::local, .span = value.span, .type = typeOfLocal(local.value), .id = local.value};
        return bindingOf(local);
    }
    const bool isVariable = value.kind == OperandKind::local;
    if (!isVariable && !value.placeLocal && !elementPlace(value)) {
        const Type type = defaultType(value);
        const program::InstructionId stored = own(value, type, MovedInto::definition);
        const program::LocalId local = addLocal({}, type, LocalRole::variable);
        emit({.op = Op::writeLocal, .first = local.value, .second = stored.value});
        noteListMade({.local = local.value}, value.span);
        value = {.kind = OperandKind::local, .span = value.span, .type = type, .id = local.value};
        return bindingOf(local);
    }
    program::LocalId local;
    if (isVariable) {
        local = addLocal({}, value.type, LocalRole::look);
        body().locals[local].isLook = true;
        lookPlaces.emplace(local.value, placeOfVariable(value.id));
        lookHolders.emplace(local.value, value);
        emit({.op = Op::lookAtPart, .first = local.value, .second = value.id, .third = addPath({})});
    } else {
        local = {.value = lookAt(value)};
    }
    looks[local.value] = {.local = local.value};
    return bindingOf(local);
}

// Either side of a choice with no name; a list variable still waiting for its type is read, which settles it.
void BodyChecker::lookAtChosen(OpenChoice& open, Operand& value) {
    if (open.broken) {
        return;
    }
    const bool isEmpty = value.kind == OperandKind::writtenList;
    if (const std::expected<void, ErrorCause> isOne = isEmpty ? std::expected<void, ErrorCause>{} : isValue(value);
        !isOne) {
        open.broken = isOne.error();
        return;
    }
    if (!holdsList(value) && !isEmpty && !open.nodes.picksPlace) {
        open.broken = reportSidesDiffer(open.first.value(), value, open.nodes.node);
        return;
    }
    // A choice inside keeps waiting with this one.
    const bool isChosen = value.kind == OperandKind::local && unnamedChoices.contains(value.id);
    if (!isChosen) {
        if (const std::optional<ErrorCause> told = settleWhole(value)) {
            open.broken = *told;
            return;
        }
    }
    open.sides.push_back(lookAtSide(value));
    // A new list is nobody else's, so moving the choice takes it from no one.
    const bool isPlace = value.kind != OperandKind::local || value.id != open.sides.back().id;
    if (isPlace || lookedChoice(value) || givenLook(value)) {
        open.places.push_back(value);
    }
}

Operand BodyChecker::endLookedChoice(OpenChoice& open, Operand second, base::Span span) {
    lookAtChosen(open, second);
    emit({.op = Op::ifEnd});
    open.broken = open.broken ? open.broken : open.brokenCondition;
    if (open.broken) {
        breakEmptyLists(open.sides, *open.broken);
        return Operand::broken(*open.broken, span);
    }
    if (!kindOfBranches(open.sides)) {
        const ErrorCause told = reportSidesDiffer(open.first.value(), second, open.nodes.node);
        breakEmptyLists(open.sides, told);
        return Operand::broken(told, span);
    }
    const Binding picked = joinBranches({}, context.nodeSpan(open.nodes.node).start, open.sides);
    // With no name, no later line uses it.
    openLooks.erase(picked.id);
    unnamedChoices[picked.id] = {.span = span, .places = std::move(open.places)};
    return {.kind = OperandKind::local, .span = span, .type = typeOfLocal(picked.id), .id = picked.id};
}

// A choice with no name that looks at places, moved into what keeps it: each side may go.
const BodyChecker::UnnamedChoice* BodyChecker::lookedChoice(const Operand& value) const {
    if (value.kind != OperandKind::local || !pickedLooks.contains(value.id)) {
        return nullptr;
    }
    const auto found = unnamedChoices.find(value.id);
    return found == unnamedChoices.end() ? nullptr : &found->second;
}

std::optional<ErrorCause> BodyChecker::maySidesMove(const UnnamedChoice& choice, std::optional<Type> wanted) {
    std::vector<Operand> places = choice.places;
    for (Operand& place : places) {
        if (const std::optional<ErrorCause> told = mayOwn(place, "", wanted)) {
            return told;
        }
    }
    return std::nullopt;
}

// Which side it was is known only when the program runs, so both count as moved from here on.
void BodyChecker::noteSidesMoved(const UnnamedChoice& choice, MovedInto into, const std::string& to) {
    for (const Operand& place : choice.places) {
        if (const UnnamedChoice* inside = lookedChoice(place)) {
            noteSidesMoved(*inside, into, to);
        } else {
            noteMoved(place, into, to);
        }
    }
}

// What messages call a local: its name, or for a choice with none, the choice as written.
std::string_view BodyChecker::nameOfLocal(std::uint32_t local) {
    const auto choice = unnamedChoices.find(local);
    return choice != unnamedChoices.end() ? context.textOf(choice->second.span)
                                          : context.names.text(body().locals[program::LocalId{.value = local}].name);
}

} // namespace check
