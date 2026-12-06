#include "check/checker.h"

#include <algorithm>
#include <format>

namespace check {

using program::Type;

BodyChecker::BodyChecker(Context& context, DefinitionDefaults defaults)
    : context(context), info(&context.functions[defaults.definition]), uncalledBody(true) {
    scratch.emplace();
    context.scopes.open();
    blocks.push_back({.owner = BlockOwner::body});
}

/*
 * Each default checked once, where it is written, with the parameters to its left in reach; an untyped one is taken
 * as already reported, as in an uncalled body, so only mistakes that hold for every call are told here. A default
 * whose check told a mistake is marked, so the calls leaving it out stay silent (docs/design/functions.md).
 */
void BodyChecker::checkDefaults() {
    for (std::size_t index = 0; index < info->parameterNames.size(); ++index) {
        const base::NameId name = info->parameterNames[index];
        const Type type = info->parameterTypes[index].value_or(Type::nothing);
        if (info->defaults[index]) {
            const std::size_t errorsBefore = context.collector.errorCount();
            defaultOf = index;
            checkNodes(*info->defaults[index]);
            defaultOf.reset();
            const Operand value = pop();
            if (type != Type::nothing && value.kind != OperandKind::error && isValue(value) && !fits(value, type)) {
                reportMisfit(value, type, info->parameterSpans[index],
                             std::format("`{}` is {}, but this is {}", context.names.text(name), describe(type),
                                         describeOperand(value)));
            }
            info->brokenDefaults[index] = context.collector.errorCount() > errorsBefore;
        }
        // A name taken twice is the body's to report; its uses here stay silent.
        const BindingKind existing = context.scopes.find(name).kind;
        if (existing != BindingKind::none && existing != BindingKind::partial) {
            clashingParameters.push_back(name);
            continue;
        }
        newLocal(name, type, info->parameterSpans[index].start,
                 type == Type::nothing ? LocalRole::broken : LocalRole::parameter);
    }
    context.scopes.close();
}

// A default naming its own parameter or one after it: out of reach, since only those to its left are known when it
// is worked out. Reported here, so the name isn't called unknown.
bool BodyChecker::reportedLaterParameter(base::NameId name, base::Span span) {
    if (!defaultOf) {
        return false;
    }
    const auto found = std::ranges::find_if(info->parameterNames,
                                            [&](base::NameId parameter) { return parameter.value == name.value; });
    if (found == info->parameterNames.end()) {
        return false;
    }
    const std::string_view owner = context.names.text(info->parameterNames[*defaultOf]);
    const std::string_view used = context.names.text(name);
    const std::string message = static_cast<std::size_t>(found - info->parameterNames.begin()) == *defaultOf
                                    ? std::format("`{}`'s default can't use `{}` itself", owner, used)
                                    : std::format("`{}`'s default can't use `{}`, which comes after it", owner, used);
    context.report(diagnostics::Kind::defaultUsesLaterParameter, span, message,
                   {{.text = "a default may use only the parameters to its left"}});
    return true;
}

} // namespace check
