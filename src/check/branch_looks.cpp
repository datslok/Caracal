// A look named in every branch of an `if` lives on after it (the user's rule, docs/design/memory.md): the name is then
// a look of its own, lying where the branch that ran looked, or at that branch's own value. It changes only if every
// branch said `mut`. What it may lie in is every branch's place, so each is protected until its last use
// (docs/architecture/looks.md).

#include "check/checker.h"

#include <algorithm>
#include <format>

namespace check {

using program::Type;

// The name after the `if`, `locals` being each branch's; false if one is, or lies in, a list made there, which isn't
// built yet.
bool BodyChecker::pickLook(base::NameId name, const Frame& ended, const std::vector<program::LocalId>& locals,
                           const Binding& first) {
    if (std::ranges::any_of(
            locals, [&](program::LocalId local) { return liesInListMadeSince(local.value, ended.localsBefore); })) {
        return false;
    }
    const bool changes = std::ranges::all_of(locals, [&](program::LocalId local) {
        return looks.contains(local.value) && roles[local.value] == LocalRole::variable;
    });
    const program::LocalId picked =
        addLocal(name, typeOfLocal(first.id), changes ? LocalRole::variable : LocalRole::look);
    body().locals[picked].isLook = true;
    PickedLook look = {.ifAt = ended.at, .branches = {}};
    for (const program::LocalId local : locals) {
        body().locals[local].pickedAs = picked;
        look.branches.push_back(local.value);
    }
    pickedLooks.emplace(picked.value, std::move(look));
    // No start noted: what changed in a branch since its look still counts.
    looks[picked.value] = {.local = picked.value};
    openLooks.insert(picked.value);
    context.scopes.define(name, {.kind = BindingKind::local, .id = picked.value, .definedAt = first.definedAt});
    return true;
}

// Whether a branch's local is a list of its own, or looks into one made since the `if` began, or with no name.
bool BodyChecker::liesInListMadeSince(std::uint32_t local, std::uint32_t localsBefore) {
    if (!looks.contains(local)) {
        return context.program.types.holdsList(typeOfLocal(local));
    }
    return std::ranges::any_of(everyPlace(placeOfPart(looks.at(local))), [&](const ListPlace& place) {
        const program::Local& root = body().locals[program::LocalId{.value = place.variable}];
        return place.variable >= localsBefore && (root.isLook || context.program.types.holdsList(root.type));
    });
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
    const auto reads = find([&](std::uint32_t branch) { return roles[branch] == LocalRole::look; });
    const auto copied = find([&](std::uint32_t branch) { return copies.contains(branch); });
    const auto changes =
        find([&](std::uint32_t branch) { return looks.contains(branch) && roles[branch] == LocalRole::variable; });
    const bool allLook = std::ranges::all_of(branches, [&](std::uint32_t branch) { return looks.contains(branch); });
    const auto before = [](base::Position at) { return base::Span{.start = at, .length = 0}; };
    const auto mutEverywhere = [&](const CopiedPart& part) {
        return diagnostics::Help{
            .text = std::format("to change the one picked, write `mut` in every branch: `{} := mut {}`", name,
                                context.textOf(part.value)),
            .fix = diagnostics::Fix{.edits = {{.span = before(part.value.start), .text = "mut "}}}};
    };
    std::string why = "it is a value of its own";
    std::vector<diagnostics::Help> help;
    if (reads) {
        const CopiedPart& part = lookedParts.at(*reads);
        const std::string_view at = context.textOf(part.value);
        why = std::format("it only looks at `{}`", at);
        if (allLook && part.holder) {
            help.push_back(mutEverywhere(part));
        } else {
            const bool isList = context.program.types.isList(typeOfLocal(local));
            const base::Position end = {.value = part.value.start.value + part.value.length};
            help.push_back({.text = std::format("for {} of your own, copy it there: `{} := {}.copy()`",
                                                isList ? "a list" : "one", name, at),
                            .fix = diagnostics::Fix{.edits = {{.span = before(end), .text = ".copy()"}}}});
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
        help.push_back({.text = std::format("for a value of your own in every branch, leave out `mut`: `{} := {}`",
                                            name, context.textOf(part.value)),
                        .fix = diagnostics::Fix{.edits = {{.span = mut, .text = ""}}}});
    }
    const std::string where = std::format("can't change after the `if` on line {}: in one branch {}",
                                          context.lineOf(pickedLooks.at(local).ifAt), why);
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
    return context.reportError(
        diagnostics::Kind::movedOutOfList, list.span,
        std::format("`{}` only looks at `{}` in one branch of the `if` on line {}, so {} can't be moved", name,
                    context.textOf(lookedParts.at(*look).value), context.lineOf(pickedLooks.at(local).ifAt),
                    moved == name ? "it" : std::format("`{}`", moved)),
        {{.text = std::format("copy it: `{}.copy()`", moved),
          .fix = diagnostics::Fix{.edits = {{.span = after, .text = ".copy()"}}}}});
}

// A struct's checks run after each change inside it, but which struct the `if` picked from is known only as the program
// runs.
std::expected<void, ErrorCause> BodyChecker::refuseIfCheckUnknown(std::uint32_t local, base::Span span) {
    if (!pickedLooks.contains(local)) {
        return {};
    }
    for (const ListPlace& place : everyPlace(ListPlace{.variable = local})) {
        const program::Local root = body().locals[program::LocalId{.value = place.variable}];
        if (root.byAddress) {
            continue;
        }
        Type type = root.type;
        for (const std::uint32_t step : place.path) {
            if (checksOf(type, span)) {
                const base::NameId name = body().locals[program::LocalId{.value = local}].name;
                const std::string changing =
                    std::format("changing `{}` after the `if` on line {} isn't built yet", context.names.text(name),
                                context.lineOf(pickedLooks.at(local).ifAt));
                const std::string why = std::format(", as it may lie in a `{}`, whose checks must run",
                                                    context.names.text(context.program.types.shape(type).structName));
                return std::unexpected(context.reportError(diagnostics::Kind::notBuiltYet, span, changing + why,
                                                           {{.text = "change it inside each branch"}}));
            }
            const program::BuiltType& shape = context.program.types.shape(type);
            type = step == ListPlace::anElement ? shape.element : shape.parts[step];
        }
    }
    return {};
}

// Why a name from an `if`'s branches isn't there after it.
diagnostics::Reported BodyChecker::reportNotAfterIf(const Partial& partial, std::string_view name, base::Span span) {
    const std::uint32_t line = context.lineOf(partial.ifAt);
    if (partial.ownList) {
        const std::string what = std::format("using `{}` after the `if` on line {} isn't built yet", name, line);
        return context.reportError(diagnostics::Kind::notBuiltYet, span,
                                   what + ", as a list made in one branch must last as long",
                                   {{.text = "make that list before the `if`"}});
    }
    const std::string where =
        partial.typesDiffer ? std::format("`{}` has a different type in each branch of the `if` on line {}", name, line)
                            : std::format("`{}` is defined only in some branches of the `if` on line {}", name, line);
    return context.reportError(diagnostics::Kind::definedInSomeBranches, span,
                               where + ", so it doesn't live on after it");
}

} // namespace check
