// `look` before a name's written type, `row: look List[f64] = grid[0]`: said where the name only looks, and nowhere
// else (the user's rule, docs/design/plain-names.md). The name itself is defined as with no type written (looks.cpp).

#include "check/checker.h"

#include <algorithm>
#include <format>

namespace check {

using program::Type;

// Whether a name given this value without `mut` looks at a place, rather than having a value of its own.
bool BodyChecker::onlyLooks(const Operand& value) {
    const bool isGiven = givenLook(value) != nullptr && unnamedChoices.contains(value.id);
    return holdsList(value) && (isGiven || value.placeLocal || elementPlace(value));
}

// Whether the type written after `look` names a blank, so that only a call tells whether it is big, as for `-> look T`.
bool BodyChecker::writesBlank(lex::TokenIndex look) {
    // The script's own lines are in no function.
    if (info == nullptr) {
        return false;
    }
    for (lex::TokenIndex token = look; context.tokens.tokens[token].kind() != lex::TokenKind::equal; ++token.value) {
        const std::string_view text = context.textOf(context.spanOf(token));
        if (std::ranges::any_of(info->blanks,
                                [&](const Blank& blank) { return context.names.text(blank.name) == text; })) {
            return true;
        }
    }
    return false;
}

// The `look` and the space up to the type.
base::Span BodyChecker::lookWordOf(const Operand& declared) {
    const base::Position start = context.spanOf(*declared.look).start;
    return {.start = start, .length = declared.span.start.value - start.value};
}

ErrorCause BodyChecker::reportLookUnneeded(const Operand& declared, const std::string& message) {
    return context.reportError(diagnostics::Kind::misplacedLook, context.spanOf(*declared.look), message,
                               {{.text = "take out the `look`",
                                 .fix = diagnostics::Fix{.edits = {{.span = lookWordOf(declared), .text = ""}}}}});
}

// `row: List[f64] = grid[0]`: the type says a value of its own.
ErrorCause BodyChecker::reportLookUnsaid(const Operand& binding, const Operand& value, const Operand& declared) {
    const std::string_view name = context.names.text({.value = binding.id});
    const std::string_view type = context.textOf(declared.span);
    const std::string_view written = context.textOf(value.span);
    const base::Span beforeType = {.start = declared.span.start, .length = 0};
    std::vector<diagnostics::Help> help = {{.text = std::format("say so in its type: `{}: look {}`", name, type),
                                            .fix = diagnostics::Fix{.edits = {{.span = beforeType, .text = "look "}}}}};
    const GivenLook* given = givenLook(value);
    const bool mayChange =
        given != nullptr ? lookedParts.at(value.id).holder.has_value() : changeableHolder(value).has_value();
    if (mayChange) {
        const std::string word = windowAmong(value) != nullptr ? "slice " : "";
        diagnostics::Fix fix = {.edits = {{.span = {.start = value.span.start, .length = 0}, .text = "mut "}}};
        if (!word.empty()) {
            fix.edits.insert(fix.edits.begin(), {.span = beforeType, .text = word});
        }
        help.push_back(
            {.text = std::format("to change `{0}` itself, write `{1}: {2}{3} = mut {0}`", written, name, word, type),
             .fix = std::move(fix)});
    }
    help.push_back(copyInstead(std::format("for one of its own, copy it: `{}.copy()`", written), value.span));
    return context.reportError(
        diagnostics::Kind::mismatchedTypes, value.span,
        std::format("`{0}: {1}` says `{0}` is a value of its own, but it only looks at `{2}`", name, type, written),
        std::move(help));
}

// Why `look` before this type is wrong, or missing, told; none if it is right, or the line has another mistake, which
// its definition tells.
std::optional<ErrorCause> BodyChecker::refuseLookWord(const Operand& binding, Operand value, bool hasMut,
                                                      const Operand& declared) {
    if (value.kind == OperandKind::error || declared.slice) {
        return std::nullopt;
    }
    settleMeeting(declared.type, value, value.span);
    const bool looks = onlyLooks(value);
    if (looks && !meets(value, declared.type)) {
        return std::nullopt;
    }
    if (!declared.look) {
        return looks && !hasMut ? std::optional(reportLookUnsaid(binding, value, declared)) : std::nullopt;
    }
    if (hasMut) {
        return reportLookChanges(binding, declared, windowAmong(value) != nullptr);
    }
    const std::string_view written = context.textOf(value.span);
    if (!context.program.types.holdsList(declared.type)) {
        return refuseSmallLook(declared);
    }
    if (value.kind == OperandKind::local && !value.placeLocal && !unnamedChoices.contains(value.id)) {
        return context.reportError(
            diagnostics::Kind::misplacedLook, value.span,
            std::format("`look` names an element, a field or a slice, but `{}` has a name already", written));
    }
    return looks ? std::nullopt : std::optional(reportLookAtOwn(binding, declared));
}

ErrorCause BodyChecker::reportLookAtOwn(const Operand& binding, const Operand& declared) {
    return reportLookUnneeded(declared, std::format("there is nothing to look at: `{}` is a value of its own",
                                                    context.names.text({.value = binding.id})));
}

// `row: look List[f64] = mut grid[0]`; `isSlice` where `mut` then needs a `slice` in its place.
ErrorCause BodyChecker::reportLookChanges(const Operand& binding, const Operand& declared, bool isSlice) {
    return context.reportError(
        diagnostics::Kind::misplacedLook, context.spanOf(*declared.look),
        std::format("`mut` says `{}` may change what it names, but `look` that it only looks",
                    context.names.text({.value = binding.id})),
        {{.text = isSlice ? "to change it, write `slice` instead of `look`" : "to change it, take out the `look`",
          .fix = diagnostics::Fix{.edits = {{.span = lookWordOf(declared), .text = isSlice ? "slice " : ""}}}},
         {.text = "to only read it, take out the `mut`"}});
}

std::optional<ErrorCause> BodyChecker::refuseSmallLook(const Operand& declared) {
    if (writesBlank(*declared.look)) {
        return std::nullopt;
    }
    return reportLookUnneeded(declared, std::format("there is nothing to look at: `{}` is small, so it is copied",
                                                    context.textOf(declared.span)));
}

// The same for a name an `if` on one line picked, defined already: it only looks if one side does (branch_looks.cpp).
std::optional<ErrorCause> BodyChecker::refusePickedLookWord(const Operand& binding, const Operand& declared) {
    const Binding& picked = context.scopes.find({.value = binding.id});
    if (picked.kind != BindingKind::local || brokenLocals.contains(picked.id) || declared.slice) {
        return std::nullopt;
    }
    const std::uint32_t local = picked.id;
    const bool isBig = context.program.types.holdsList(typeOfLocal(local));
    const bool onlyReads = isBig && pickedLooks.contains(local) && roles[local] == LocalRole::look;
    if (declared.look) {
        if (!isBig) {
            return refuseSmallLook(declared);
        }
        if (onlyReads) {
            return std::nullopt;
        }
        return pickedLooks.contains(local) ? reportLookChanges(binding, declared, anySlice(pickedFrom(local)))
                                           : reportLookAtOwn(binding, declared);
    }
    if (!onlyReads) {
        return std::nullopt;
    }
    const std::vector<std::uint32_t> sides = pickedFrom(local);
    const auto reads = std::ranges::find_if(
        sides, [&](std::uint32_t side) { return roles[side] == LocalRole::look && !windowChanging(side, {}); });
    const auto looked = reads != sides.end()
                            ? reads
                            : std::ranges::find_if(sides, [&](std::uint32_t side) { return looks.contains(side); });
    const base::Span at = lookedParts.at(*looked).value;
    const std::string_view name = context.names.text({.value = binding.id});
    const std::string_view type = context.textOf(declared.span);
    return context.reportError(
        diagnostics::Kind::mismatchedTypes, at,
        std::format("`{0}: {1}` says `{0}` is a value of its own, but on one side it {2} `{3}`", name, type,
                    reads != sides.end() ? "only looks at" : "is", context.textOf(at)),
        {{.text = std::format("say so in its type: `{}: look {}`", name, type),
          .fix = diagnostics::Fix{.edits = {{.span = {.start = declared.span.start, .length = 0}, .text = "look "}}}}});
}

// The `look` written for a name, kept where a message about a later line finds it: a fix writing `mut` or `.copy()`
// must take it out.
void BodyChecker::keepLookWord(const Operand& binding, const Operand& declared) {
    const Binding& named = context.scopes.find({.value = binding.id});
    if (!declared.look || named.kind != BindingKind::local) {
        return;
    }
    for (const std::uint32_t side : pickedFrom(named.id)) {
        if (const auto looked = lookedParts.find(side); looked != lookedParts.end()) {
            looked->second.lookWord = lookWordOf(declared);
        }
    }
}

bool BodyChecker::anySlice(const std::vector<std::uint32_t>& sides) {
    return std::ranges::any_of(sides, [&](std::uint32_t side) {
        return windowAmong({.kind = OperandKind::local, .span = {}, .id = side}) != nullptr;
    });
}

// Takes the `look` out of the lines defining these sides; where the fix writes `mut`, a slice's becomes `slice`.
void BodyChecker::takeOutLook(diagnostics::Fix& fix, const std::vector<std::uint32_t>& sides, bool changes) {
    for (const std::uint32_t side : sides) {
        const auto looked = lookedParts.find(side);
        if (looked == lookedParts.end() || !looked->second.lookWord) {
            continue;
        }
        const base::Span word = *looked->second.lookWord;
        // Both sides of an `if` on one line share it.
        const bool isOut =
            std::ranges::any_of(fix.edits, [&](const auto& edit) { return edit.span.start.value == word.start.value; });
        if (!isOut) {
            fix.edits.push_back({.span = word, .text = changes && anySlice(sides) ? "slice " : ""});
        }
    }
    std::ranges::stable_sort(fix.edits, {}, [](const auto& edit) { return edit.span.start.value; });
}

} // namespace check
