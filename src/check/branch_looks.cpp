// A look named in every branch of an `if` lives on after it (the user's rule, docs/design/memory.md): the name is then
// a look of its own, lying where the branch that ran looked, or at that branch's own value. It changes only if every
// branch said `mut`. What it may lie in is every branch's place, so each is protected until its last use
// (docs/architecture/looks.md).

#include "check/checker.h"

#include <algorithm>
#include <format>
#include <utility>

namespace check {

using program::Op;
using program::Type;

// The name after the `if`, `branches` being each branch's.
Binding BodyChecker::pickLook(base::NameId name, base::Position ifAt, const std::vector<Binding>& branches) {
    // A `mut` window changes its list as a `mut` element or field does.
    const bool changes = std::ranges::all_of(branches, [&](const Binding& branch) {
        const bool changesItsList = windowChanging(branch.id, {}).has_value();
        return looks.contains(branch.id) && (roles[branch.id] == LocalRole::variable || changesItsList);
    });
    const Binding& first = branches.front();
    const program::LocalId picked =
        addLocal(name, typeOfLocal(first.id), changes ? LocalRole::variable : LocalRole::look);
    body().locals[picked].isLook = true;
    PickedLook look = {.ifAt = ifAt, .branches = {}};
    for (const Binding& branch : branches) {
        body().locals[program::LocalId{.value = branch.id}].pickedAs = picked;
        openLooks.erase(branch.id);
        look.branches.push_back(branch.id);
    }
    pickedLooks.emplace(picked.value, std::move(look));
    // No start noted: what changed in a branch since its look still counts.
    looks[picked.value] = {.local = picked.value};
    openLooks.insert(picked.value);
    return {.kind = BindingKind::local, .id = picked.value, .definedAt = first.definedAt};
}

// The branches' own locals, those of an `if` inside a branch too; the local itself if no `if` picked it.
std::vector<std::uint32_t> BodyChecker::pickedFrom(std::uint32_t local) const {
    const auto picked = pickedLooks.find(local);
    if (picked == pickedLooks.end()) {
        return {local};
    }
    std::vector<std::uint32_t> all;
    for (const std::uint32_t branch : picked->second.branches) {
        all.append_range(pickedFrom(branch));
    }
    return all;
}

// The place, or for a part of a look an `if` picked, that part of each place it may be.
std::vector<Place> BodyChecker::everyPlace(const Place& place) {
    if (!pickedLooks.contains(place.local)) {
        return {place};
    }
    std::vector<Place> all;
    for (const std::uint32_t branch : pickedFrom(place.local)) {
        const auto look = looks.find(branch);
        Place whole = look == looks.end() ? Place{.local = branch} : look->second;
        whole.path.append_range(place.path);
        // A branch may have looked into what an earlier `if` picked.
        all.append_range(everyPlace(whole));
    }
    return all;
}

std::vector<ListPlace> BodyChecker::everyPlace(const ListPlace& place) {
    if (const auto given = givenLooks.find(place.variable); given != givenLooks.end()) {
        // A new list, or an argument of the call.
        std::vector<ListPlace> all = {place};
        for (ListPlace argument : given->second.places) {
            argument.path.append_range(place.path);
            all.append_range(everyPlace(argument));
        }
        return all;
    }
    if (!pickedLooks.contains(place.variable)) {
        return {place};
    }
    std::vector<ListPlace> all;
    for (const Place& one : everyPlace(Place{.local = place.variable, .path = place.path})) {
        all.append_range(everyPlace(placeOfPart(one)));
    }
    return all;
}

// Whether the one holds the other, or may, as an `if` picked one of them.
bool BodyChecker::mayHold(const ListPlace& outer, const ListPlace& inner) {
    return std::ranges::any_of(everyPlace(outer), [&](const ListPlace& whole) {
        return std::ranges::any_of(everyPlace(inner), [&](const ListPlace& part) { return whole.holds(part); });
    });
}

// The name only reads, as one branch at least didn't say `mut`: that one is told, a look before a copy before a value
// of the branch's own.
diagnostics::Reported BodyChecker::reportPickedLook(std::uint32_t local, base::Span span, std::string_view changer) {
    const std::string_view name = context.names.text(body().locals[program::LocalId{.value = local}].name);
    const std::vector<std::uint32_t> branches = pickedFrom(local);
    const auto find = [&](auto matches) {
        const auto found = std::ranges::find_if(branches, matches);
        return found == branches.end() ? std::nullopt : std::optional(*found);
    };
    // A `mut` window is a look that changes its list.
    const auto changesList = [&](std::uint32_t branch) { return windowChanging(branch, {}).has_value(); };
    const auto reads =
        find([&](std::uint32_t branch) { return roles[branch] == LocalRole::look && !changesList(branch); });
    const auto copied = find([&](std::uint32_t branch) { return copies.contains(branch); });
    const auto changes = find([&](std::uint32_t branch) {
        return looks.contains(branch) && (roles[branch] == LocalRole::variable || changesList(branch));
    });
    const bool allLook = std::ranges::all_of(branches, [&](std::uint32_t branch) { return looks.contains(branch); });
    const auto before = [](base::Position at) { return base::Span{.start = at, .length = 0}; };
    const PickedLook& picked = pickedLooks.at(local);
    // On one line the name stands once, before the `if`, so a fix shows its side alone.
    const std::string defined = picked.oneLine ? "" : std::format("{} := ", name);
    const std::string_view everywhere = picked.oneLine ? "on each side" : "in every branch";
    const auto mutEverywhere = [&](const CopiedPart& part) {
        return diagnostics::Help{.text = std::format("to change the one picked, write `mut` {}: `{}mut {}`", everywhere,
                                                     defined, context.textOf(part.value)),
                                 .fix =
                                     diagnostics::Fix{.edits = {{.span = before(part.value.start), .text = "mut "}}}};
    };
    std::string why = "it is a value of its own";
    std::vector<diagnostics::Help> help;
    if (reads) {
        const CopiedPart& part = lookedParts.at(*reads);
        const std::string_view at = context.textOf(part.value);
        why = std::format("it only looks at `{}`", at);
        if (allLook && part.holder) {
            help.push_back(mutEverywhere(part));
            takeOutLook(*help.back().fix, picked.oneLine ? branches : std::vector{*reads}, true);
        } else {
            const bool isList = context.program.types.isList(typeOfLocal(local));
            const base::Position end = {.value = part.value.start.value + part.value.length};
            help.push_back({.text = std::format("for {} of your own, copy it there: `{}{}.copy()`",
                                                isList ? "a list" : "one", defined, at),
                            .fix = diagnostics::Fix{.edits = {{.span = before(end), .text = ".copy()"}}}});
            // Another side that looks still needs the word.
            if (!picked.oneLine ||
                std::ranges::count_if(branches, [&](std::uint32_t branch) { return looks.contains(branch); }) == 1) {
                takeOutLook(*help.back().fix, {*reads}, false);
            }
        }
    } else if (copied) {
        const CopiedPart& part = copies.at(*copied);
        why = std::format("it is a copy of `{}`", context.textOf(part.value));
        if (part.holder) {
            help.push_back(mutEverywhere(part));
        }
    }
    if (help.empty() && changes) {
        const CopiedPart& part = lookedParts.at(*changes);
        const base::Span mut = {.start = *part.mutAt, .length = part.value.start.value - part.mutAt->value};
        help.push_back({.text = std::format("for a value of your own {}, leave out `mut`: `{}{}`", everywhere, defined,
                                            context.textOf(part.value)),
                        .fix = diagnostics::Fix{.edits = {{.span = mut, .text = ""}}}});
    }
    const std::string where = std::format("can't change after the `if` on line {}: {} {}", context.lineOf(picked.ifAt),
                                          picked.oneLine ? "on one side" : "in one branch", why);
    return context.reportError(diagnostics::Kind::lookCantChange, span,
                               changer.empty() ? std::format("`{}` {}", name, where)
                                               : std::format("`{}` changes `{}`, which {}", changer, name, where),
                               std::move(help));
}

// `list` is the look an `if` picked, or a part of it, and would be moved.
diagnostics::Reported BodyChecker::reportPickedMoved(std::uint32_t local, const Operand& list) {
    const std::string_view name = context.names.text(body().locals[program::LocalId{.value = local}].name);
    const std::string_view moved = context.textOf(list.span);
    const std::vector<std::uint32_t> branches = pickedFrom(local);
    const auto look =
        std::ranges::find_if(branches, [&](std::uint32_t branch) { return lookedParts.contains(branch); });
    const base::Span after = {.start = {.value = list.span.start.value + list.span.length}, .length = 0};
    return context.reportError(diagnostics::Kind::movedOutOfList, list.span,
                               std::format("`{}` only looks at `{}` {} of the `if` on line {}, so {} can't be moved",
                                           name, context.textOf(lookedParts.at(*look).value),
                                           pickedLooks.at(local).oneLine ? "on one side" : "in one branch",
                                           context.lineOf(pickedLooks.at(local).ifAt),
                                           moved == name ? "it" : std::format("`{}`", moved)),
                               {{.text = std::format("copy it: `{}.copy()`", moved),
                                 .fix = diagnostics::Fix{.edits = {{.span = after, .text = ".copy()"}}}}});
}

// What the look an `if` picked lies in is checked, as after any change in it (checkChanged): of each branch's place,
// only where that branch ran. Emits nothing for a branch whose place no struct with checks holds.
void BodyChecker::checkPicked(std::uint32_t local, base::Span at) {
    if (!pickedLooks.contains(local)) {
        return;
    }
    for (const std::uint32_t branch : pickedFrom(local)) {
        // A window lies where its list does. What is worked out to reach it comes after the question which branch ran:
        // in the other, a position may be out of range.
        const std::optional<Operand> windowed = windowChanging(branch, at);
        const ListPlace lies = windowed ? placeOfList(*windowed).value() : placeOfPart(looks.at(branch));
        if (!tellsHolders && !liesInChecked(lies, at)) {
            continue;
        }
        const program::InstructionId ran =
            emit({.op = Op::isPicked, .type = Type::boolean, .first = local, .second = branch});
        emit({.op = Op::ifStart, .first = ran.value});
        if (windowed) {
            checkHolder(*windowed, at);
        } else {
            const Place place = looks.at(branch);
            checkChanged(place.local, place.path, false, at);
        }
        emit({.op = Op::ifEnd});
    }
}

// Whether a struct with checks holds the place, or may. A `mut` parameter itself is its caller's to check; a struct
// inside it is checked here, or noted for the caller (checkChanged).
bool BodyChecker::liesInChecked(const ListPlace& place, base::Span at) {
    return std::ranges::any_of(everyPlace(place), [&](const ListPlace& one) {
        const program::Local root = body().locals[program::LocalId{.value = one.variable}];
        Type type = root.type;
        bool isCallers = root.byAddress;
        return std::ranges::any_of(one.path, [&](std::uint32_t step) {
            const Type whole = type;
            const program::BuiltType& shape = context.program.types.shape(whole);
            if (step != ListPlace::anElement) {
                type = shape.parts[step];
            } else if (context.program.types.isList(whole)) {
                type = shape.element;
            }
            return !std::exchange(isCallers, false) && hasChecks(whole, at);
        });
    });
}

// Why a name from an `if`'s branches isn't there after it.
diagnostics::Reported BodyChecker::reportNotAfterIf(const Partial& partial, std::string_view name, base::Span span) {
    const std::uint32_t line = context.lineOf(partial.ifAt);
    const std::string where =
        partial.typesDiffer ? std::format("`{}` has a different type in each branch of the `if` on line {}", name, line)
                            : std::format("`{}` is defined only in some branches of the `if` on line {}", name, line);
    return context.reportError(diagnostics::Kind::definedInSomeBranches, span,
                               where + ", so it doesn't live on after it");
}

} // namespace check
