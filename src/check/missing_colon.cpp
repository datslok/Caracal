// `a = 5` where no `a` was ever made: the `:` of `a := 5` was forgotten. Told once, with the line meant, and the names
// then count as made there, so their later uses are silent (docs/design/syntax.md).

#include "check/checker.h"

#include <algorithm>
#include <format>

namespace check {

namespace {

// Whether these nodes read the name, which a line making it can't: `count = count + 1`.
bool reads(const Context& context, std::uint32_t begin, std::uint32_t end, base::NameId name) {
    for (std::uint32_t node = begin; node < end; ++node) {
        if (context.node(node).kind == parse::NodeKind::name && context.nameAt(node) == name) {
            return true;
        }
    }
    return false;
}

} // namespace

// The `=` whose whole target is this node, a name; none for any other.
std::optional<std::uint32_t> BodyChecker::assignmentOf(std::uint32_t target) const {
    if (context.node(target).kind != parse::NodeKind::name || context.tokenAfter(target) != lex::TokenKind::equal) {
        return std::nullopt;
    }
    // The first later node whose subtree reaches back to the name is its parent.
    std::uint32_t parent = target + 1;
    while (shape->subtreeBegin(parent) > target) {
        ++parent;
    }
    return context.node(parent).kind == parse::NodeKind::assignment ? std::optional(parent) : std::nullopt;
}

// `assignment` is the line's `=`; the values' last node lies between `firstNode` and it.
diagnostics::Reported BodyChecker::reportMissingColon(const std::vector<base::NameId>& names, base::Span targets,
                                                      std::uint32_t firstNode, std::uint32_t assignment) {
    const base::Position equal = context.nodeSpan(assignment).start;
    const std::string_view line = context.textOf(context.spanUpTo(targets.start, firstNode, assignment));
    const std::size_t before = equal.value - targets.start.value;
    const std::string_view after = line.contains('\n') ? "= ..." : line.substr(before);
    std::vector<std::string_view> texts;
    for (const base::NameId name : names) {
        texts.push_back(context.names.text(name));
    }
    const bool one = names.size() == 1;
    const diagnostics::Reported told = context.reportError(
        diagnostics::Kind::unknownName, targets, std::format("{} {} defined", listed(texts), one ? "isn't" : "aren't"),
        {{.text = std::format("to make {}, write `{}:{}`", one ? "it" : "them", line.substr(0, before), after),
          .fix = diagnostics::Fix{.edits = {{.span = {.start = equal, .length = 0}, .text = ":"}}}}});
    for (const base::NameId name : names) {
        context.scopes.define(name, Binding::broken(told, targets.start));
    }
    return told;
}

// The name at the cursor, `a` in `a = 5`, when nothing in reach is like it.
std::optional<diagnostics::Reported> BodyChecker::reportedMissingColon(base::NameId name, base::Span span) {
    const std::optional<std::uint32_t> assignment = assignmentOf(cursor);
    if (!assignment || reads(context, cursor + 1, *assignment, name)) {
        return std::nullopt;
    }
    return reportMissingColon({name}, span, cursor + 1, *assignment);
}

// `a, b = 1, 2`, when a `:` would make every name on it.
void BodyChecker::reportMissingColons(std::uint32_t assignment, const std::vector<std::uint32_t>& targets) {
    std::vector<base::NameId> names;
    for (const std::uint32_t target : targets) {
        if (!addUnmadeNames(target, names)) {
            return;
        }
    }
    const std::uint32_t firstNode = shape->subtreeBegin(assignment);
    const bool meantOther = std::ranges::any_of(names, [&](base::NameId name) {
        return reads(context, firstNode, assignment, name) || meantInstead(name, {});
    });
    if (names.empty() || meantOther) {
        return;
    }
    reportMissingColon(names, spanOfTargets(targets), firstNode, assignment);
}

// Adds a target's names; false at a place, or at a name made before, given twice, or the script's.
bool BodyChecker::addUnmadeNames(std::uint32_t target, std::vector<base::NameId>& names) const {
    const parse::NodeKind kind = context.node(target).kind;
    if (kind == parse::NodeKind::targetPlace) {
        return false;
    }
    if (kind == parse::NodeKind::ignoredPart) {
        return true;
    }
    if (kind == parse::NodeKind::targetName) {
        const base::NameId name = context.nameAt(target);
        const bool isScripts = info != nullptr && context.scriptVariables[name.value];
        if (context.scopes.findTaken(name).kind != BindingKind::none || isScripts ||
            std::ranges::contains(names, name)) {
            return false;
        }
        names.push_back(name);
        return true;
    }
    return std::ranges::all_of(subtreeRoots(shape->subtreeBegin(target) + 1, target),
                               [&](std::uint32_t inside) { return addUnmadeNames(inside, names); });
}

} // namespace check
