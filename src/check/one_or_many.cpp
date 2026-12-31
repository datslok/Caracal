// `f64*`, none, one or a list (docs/design/one-or-many.md): its type is the list, and one thing given where it stands
// is made a list of one, so nothing below the checker knows of it.

#include "check/checker.h"

#include <format>

namespace check {

using program::Type;

diagnostics::Reported Context::reportMisplacedStar(base::Span type, base::Span star) {
    return reportError(diagnostics::Kind::misplacedStar, star, "a type here can't be one or a list, as `*` says",
                       {{.text = std::format("write `List[{}]`", textOf(type)),
                         .fix = diagnostics::Fix{.sureness = diagnostics::Sureness::maybe,
                                                 .edits = {{.span = {.start = type.start}, .text = "List["},
                                                           {.span = star, .text = "]"}}}}});
}

// Whether the value is one thing, not a list or a mistake.
bool BodyChecker::isOneThing(const Operand& value) const {
    if (isWritten(value)) {
        return value.kind != OperandKind::writtenList;
    }
    const std::optional<Type> type = typeOf(value);
    return type && !isBroken(*type) && !isWaiting(value) && !context.program.types.isList(*type) &&
           !context.program.types.isNothing(*type) && !context.program.types.isFunction(*type);
}

// The list of one it counts as, made when it meets its type; nothing is read or moved yet.
Operand BodyChecker::asSeveral(const Operand& value) const {
    Operand list = {.kind = OperandKind::writtenList, .span = value.span, .writtenParts = {value}, .isAlone = true};
    if (!hasNoType(value)) {
        list.type = context.program.types.intern({.kind = program::BuiltKind::list, .element = defaultType(value)});
    }
    return list;
}

void BodyChecker::takeOneAsSeveral(const FunctionInfo& called, OrderedArguments& arguments) const {
    std::size_t next = 0;
    for (std::size_t index = 0; index < arguments.given.size(); ++index) {
        if (!arguments.given[index]) {
            continue;
        }
        Operand& value = arguments.values[next++];
        if (called.takesSeveral(index) && isOneThing(value)) {
            value = asSeveral(value);
        }
    }
}

// One thing holding a list, only lent: a list of it would need its own copy, or take it over.
std::optional<ErrorCause> BodyChecker::refuseLentAlone(const Operand& value, std::string_view name) {
    if (!holdsList(value) || (!placeOfList(value) && !elementPlace(value))) {
        return std::nullopt;
    }
    const std::string_view text = context.textOf(value.span);
    return context.reportError(
        diagnostics::Kind::notBuiltYet, value.span,
        std::format("`{}` holds a list, and lending it alone to `{}` isn't built yet", text, name),
        {{.text = std::format("give a copy, `{}.copy()`", text),
          .fix = diagnostics::Fix{.edits = {{.span = {.start = {.value = value.span.start.value + value.span.length}},
                                             .text = ".copy()"}}}}});
}

// "an f64 or a list of them", what `f64*` takes, from its list.
std::string BodyChecker::describeSeveral(Type list) const {
    return describe(context.program.types.shape(list).element) + " or a list of them";
}

// A function giving one thing on one `return` and a list on another may mean both: what its first line then says.
std::vector<diagnostics::Help> BodyChecker::sayGivesSeveral(Type gives, const Operand& other) const {
    program::TypeTable& types = context.program.types;
    if (info->isUnnamed || info->returnWritten || isBroken(gives)) {
        return {};
    }
    std::optional<Type> one;
    if (types.isList(gives)) {
        const Type element = types.shape(gives).element;
        one = isOneThing(other) && meets(other, element) ? std::optional(element) : std::nullopt;
    } else if (other.kind == OperandKind::writtenList || (typeOf(other) && types.isList(other.type))) {
        const Type list = types.intern({.kind = program::BuiltKind::list, .element = gives});
        one = meets(other, list) ? std::optional(gives) : std::nullopt;
    }
    if (!one) {
        return {};
    }
    const std::string type =
        types.name(*one, context.names, static_cast<std::size_t>(context.checkOptions.maxTypeDepth));
    return {{.text = std::format("if one and a list are both meant, write `-> {}*`", type),
             .fix = diagnostics::Fix{
                 .sureness = diagnostics::Sureness::maybe,
                 .edits = {{.span = {.start = info->bodyStart}, .text = std::format("-> {}* ", type)}}}}};
}

} // namespace check
