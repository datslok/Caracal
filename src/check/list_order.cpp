#include "check/checker.h"

#include <algorithm>
#include <format>
#include <optional>
#include <utility>

// Which lists `<`, `<=`, `>` and `>=` compare (the user's rules, docs/design/comparisons.md, "Every part"). What they
// look at before any element: list_lengths.cpp.

namespace check {

using program::Type;

// Whether a value of the type has no order whatever it is compared with: true or an interval, or a list or tuple
// holding one. A struct may have its own `<`.
bool BodyChecker::neverOrdered(Type type) const {
    const program::TypeTable& types = context.program.types;
    if (types.isList(type)) {
        return neverOrdered(types.shape(type).element);
    }
    if (types.isTuple(type)) {
        return std::ranges::any_of(types.shape(type).parts, [&](Type part) { return neverOrdered(part); });
    }
    return type == Type::boolean || (program::isBuilt(type) && !types.isStruct(type));
}

std::optional<ErrorCause> BodyChecker::refuseUnorderedLists(base::Span opSpan, const Operand& left, Type leftType,
                                                            const Operand& right, Type rightType) {
    for (const auto& [side, type] : {std::pair(&left, leftType), std::pair(&right, rightType)}) {
        if (neverOrdered(type)) {
            return context.reportError(
                diagnostics::Kind::mismatchedTypes, side->span,
                std::format("`{}` takes lists of numbers, but this is {}", context.textOf(opSpan), describe(type)));
        }
    }
    return std::nullopt;
}

} // namespace check
