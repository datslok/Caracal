#include "check/checker.h"
#include "check/suggest.h"

#include <algorithm>
#include <format>
#include <vector>

// Interfaces (docs/design/interfaces.md): whether a type fits one, and what it lacks. A parameter taking an interface
// is one with its type left out, its argument checked here first (docs/architecture/interfaces.md).

namespace check {

using program::Type;

namespace {

std::string reasons(const std::vector<Misfit>& misfits) {
    std::string text;
    for (const Misfit& misfit : misfits) {
        text += (text.empty() ? "" : ", and ") + misfit.why;
    }
    return text;
}

// "T: Adds, U: Adds", as a `where` holds them.
std::string commaJoined(const std::vector<std::string>& parts) {
    std::string text;
    for (const std::string& part : parts) {
        text += (text.empty() ? "" : ", ") + part;
    }
    return text;
}

} // namespace

// The type with `ThisType` made the type that should fit.
Type Context::withThisType(Type type, Type actual) {
    return replaced(type, {thisType()}, {actual});
}

// The type with each of `from` made its `to`, all at once, inside tuples, lists, function values and structs' blanks
// too.
Type Context::replaced(Type type, const std::vector<Type>& from, const std::vector<Type>& to) {
    if (const auto found = std::ranges::find(from, type); found != from.end()) {
        return to[static_cast<std::size_t>(found - from.begin())];
    }
    if (program.types.isFunction(type)) {
        return replacedInFunction(type, from, to);
    }
    if (!program.types.isTuple(type) && !program.types.isStruct(type) && !program.types.isSignature(type) &&
        !program.types.isList(type)) {
        return type;
    }
    program::BuiltType built = program.types.shape(type);
    if (built.kind == program::BuiltKind::signature || built.kind == program::BuiltKind::list) {
        built.element = replaced(built.element, from, to);
    }
    if (built.kind == program::BuiltKind::structure) {
        if (built.blankTypes.empty()) {
            return type;
        }
        for (Type& blankType : built.blankTypes) {
            blankType = replaced(blankType, from, to);
        }
        return kindOf(built.definition, std::move(built.blankTypes));
    }
    for (Type& part : built.parts) {
        part = replaced(part, from, to);
    }
    return program.types.intern(std::move(built));
}

// A type no value has, standing for `ThisType` in an interface's lines: a struct with no definition.
Type Context::thisType() {
    return program.types.intern({.kind = program::BuiltKind::structure,
                                 .structName = names.find("ThisType").value(),
                                 .definition = noDefinition});
}

diagnostics::Reported Context::reportInterfaceAsType(base::Span span) {
    return reportError(
        diagnostics::Kind::notBuiltYet, span,
        std::format("`{0}` is an interface: so far it goes only after a parameter's name, as in `x: {0}`",
                    textOf(span)));
}

// What a function gives by its first line, or its type, alone.
BodyChecker::Given BodyChecker::givenAs(Type type, program::GivenBack said) const {
    const bool isPart = said != program::GivenBack::own;
    return {.type = type,
            .isLook = isPart && context.mayHoldLists(type),
            .saysLook = isPart,
            .changes = program::isToChange(said),
            .isSlice = said == program::GivenBack::sliceToChange,
            .onlyLooks = said == program::GivenBack::look};
}

// What a call of the definition with these types gives, its body checked first if its return type is left out.
// `toChange`: also whether a number or a small struct can be changed where it lies, which its second copy tells
// (numbers_given_back.cpp).
BodyChecker::Given BodyChecker::givenBy(std::uint32_t definition, const std::vector<Type>& types, base::Span at,
                                        bool toChange) {
    const FunctionInfo& called = context.functions[definition];
    if (called.brokenSignature) {
        return {.unknown = called.brokenSignature};
    }
    if (called.returnWritten) {
        const Type written = context.writtenReturn(called, types).value();
        if (isBroken(written)) {
            return {.unknown = context.brokenTypes.causeOf(written)};
        }
        return givenAs(written, called.givenBack());
    }
    const bool everyTypeWritten = std::ranges::all_of(called.parameterTypes, &std::optional<Type>::has_value);
    // An uncalled body makes no copy, as at its calls.
    if (uncalledBody && !everyTypeWritten) {
        return {.unknown = unknown()};
    }
    const std::optional<std::uint32_t> made = context.copyFor(definition, types, at, copy);
    if (!made) {
        return {.tooDeep = true};
    }
    if (context.copies[*made].state == BodyState::unchecked) {
        return {.needs = made};
    }
    const TypeRead returns = returnTypeOf(*made, types);
    if (!returns) {
        return {.unknown = returns.error()};
    }
    // One still open, in a function calling itself, may turn out to give one: a call of it is told then (EarlyCall).
    const bool isOpen = context.copies[*made].state == BodyState::open;
    const bool isLook = !context.copies[*made].looksInto.empty();
    std::uint32_t giving = *made;
    if (toChange && !isOpen && mayGivePlace(*made) && !context.program.types.isList(*returns)) {
        if (const std::optional<diagnostics::Reported> failed = context.copies[*made].failed) {
            return {.unknown = *failed};
        }
        if (uncalledBody) {
            return {.unknown = unknown()};
        }
        giving = placeCopyOf(*made, at);
        if (context.copies[giving].state == BodyState::unchecked) {
            return {.needs = giving};
        }
    }
    const CopyInfo& gives = context.copies[giving];
    return {.type = *returns,
            .isLook = isLook,
            .changes = isOpen || givesWayBack(gives),
            .isSlice = gives.givesWindows,
            .onlyLooks = !gives.looksInto.empty() && !gives.givesNew};
}

// Whether `==` compares the two: what `comparison` would accept.
bool BodyChecker::comparesEqual(Type left, Type right) {
    if (program::isNumber(left) || left == Type::boolean) {
        return program::isNumber(left) ? program::isNumber(right) : right == Type::boolean;
    }
    const program::TypeTable& types = context.program.types;
    if (types.isList(left)) {
        return types.isList(right) && comparesEqual(types.shape(left).element, types.shape(right).element);
    }
    if (types.isStruct(left) && left == right) {
        const Operand side = {.kind = OperandKind::value, .type = left};
        if (!fittingVersions(lex::TokenKind::equalEqual, {side, side}).empty()) {
            return true;
        }
        if (context.isPlaceholder(left)) {
            return false;
        }
    } else if (!types.isTuple(left) || !types.isTuple(right) || context.namesClash(left, right) ||
               types.shape(left).parts.size() != types.shape(right).parts.size()) {
        return false;
    }
    return std::ranges::equal(types.shape(left).parts, types.shape(right).parts,
                              [&](Type one, Type other) { return comparesEqual(one, other); });
}

// What an operator built in gives for values of these types; none when it refuses them (numbers.md, powers.md).
std::optional<Type> BodyChecker::builtInResult(lex::TokenKind symbol, const std::vector<Operand>& sides) {
    if (symbol == lex::TokenKind::equalEqual) {
        return comparesEqual(sides[0].type, sides[1].type) ? std::optional(Type::boolean) : std::nullopt;
    }
    if (symbol == lex::TokenKind::less || symbol == lex::TokenKind::lessEqual) {
        return comparesInOrder(symbol, sides[0].type, sides[1].type) ? std::optional(Type::boolean) : std::nullopt;
    }
    if (!std::ranges::all_of(sides, [](const Operand& side) { return program::isNumber(side.type); })) {
        return std::nullopt;
    }
    if (sides.size() == 1) {
        return program::isUnsigned(sides[0].type) ? std::nullopt : std::optional(sides[0].type);
    }
    if (symbol == lex::TokenKind::caret && program::isWhole(sides[1].type)) {
        return sides[0].type;
    }
    const Type type = arithmeticType(sides[0], sides[1]);
    if (!meets(sides[0], type) || !meets(sides[1], type)) {
        return std::nullopt;
    }
    return symbol == lex::TokenKind::slash && program::isWhole(type) ? Type::f64 : type;
}

// Compares what an operator or a method gives with what the interface asks; `what` is it in a message, "its `area`".
void BodyChecker::checkGiven(const Given& given, const FunctionInfo& asked, Type actual, const std::string& what,
                             Fit& fit) {
    fit.needs = given.needs;
    if (given.tooDeep) {
        fit.misfits.push_back({.asked = &asked,
                               .why = std::format("{} keeps asking for a bigger copy of itself: {} deep", what,
                                                  context.checkOptions.maxCopyDepth)});
        return;
    }
    if (!given.type) {
        fit.unknown = given.needs ? std::nullopt : std::optional(given.unknown.value());
        return;
    }
    // Left out in an interface, it gives nothing.
    const Type wanted = context.withThisType(asked.writtenReturnType.value_or(Type::nothing), actual);
    if (!fits({.kind = OperandKind::value, .type = *given.type}, wanted)) {
        fit.misfits.push_back(
            {.asked = &asked,
             .why = std::format("{} gives {}, not {}", what, describe(*given.type), describe(wanted))});
        return;
    }
    if (const std::optional<GivenMisfit> wrong = givenMisfit(given, asked.givenBack(), what)) {
        const std::string type = context.program.types.name(
            *asked.writtenReturnType, context.names, static_cast<std::size_t>(context.checkOptions.maxTypeDepth));
        fit.misfits.push_back(
            {.asked = &asked,
             .why = wrong->why,
             .hint = std::format("{}, ask for `-> {}{}`", wrong->whenEnough, program::wordsOf(wrong->instead), type),
             .isOfKind = !asked.returnsMut && !given.saysLook && bigOnlyForKind(*asked.writtenReturnType, actual)});
    }
}

// What is asked for by an interface's line, or by a function's type, against what a function gives: the caller goes by
// what is asked alone, so one asked for with `-> mut` may be changed where it lies, and grow but for a slice.
std::optional<BodyChecker::GivenMisfit> BodyChecker::givenMisfit(const Given& given, program::GivenBack asked,
                                                                 const std::string& what) const {
    using program::GivenBack;
    if (asked == GivenBack::look) {
        return std::nullopt;
    }
    const std::string gives = describe(*given.type);
    if (asked == GivenBack::own) {
        if (!given.isLook) {
            return std::nullopt;
        }
        if (!given.changes) {
            return GivenMisfit{.why = std::format("{} gives {} only to look at, not the caller's own", what, gives),
                               .whenEnough = "if looking is enough",
                               .instead = GivenBack::look};
        }
        return GivenMisfit{.why = std::format("{} gives {} to change where it lies, not the caller's own", what, gives),
                           .whenEnough = "if changing it there is what you want",
                           .instead = given.isSlice ? GivenBack::sliceToChange : GivenBack::toChange};
    }
    if (given.changes) {
        if (asked == GivenBack::sliceToChange || !given.isSlice) {
            return std::nullopt;
        }
        return GivenMisfit{.why = std::format("{} gives a slice, which can't grow, not a whole list", what),
                           .whenEnough = "if it needn't grow",
                           .instead = GivenBack::sliceToChange};
    }
    if (given.onlyLooks) {
        const bool isBig = context.mayHoldLists(*given.type);
        return GivenMisfit{.why = std::format("{} only looks at what it gives, so it can't be changed", what),
                           .whenEnough = isBig ? "if looking is enough" : "if a copy is enough",
                           .instead = isBig ? GivenBack::look : GivenBack::own};
    }
    return GivenMisfit{.why = std::format("{} {} {} of the caller's own, not one to change where it lies", what,
                                          given.isLook ? "may give" : "gives", gives),
                       .whenEnough = "if one of the caller's own is enough",
                       .instead = GivenBack::own};
}

// Whether a value of the type asked for holds a list only for some of the struct's blanks: `twin(self) := self` copies
// a `Pair[f64]`, but only looks at a `Pair[List[f64]]`; a kept `ThisType` is copied or handed over alike.
bool BodyChecker::bigOnlyForKind(Type asked, Type actual) {
    if (!context.program.types.isStruct(actual) || context.program.types.shape(actual).blankTypes.empty()) {
        return false;
    }
    const Type anyKind = context.functions[context.program.types.shape(actual).definition].builds.value();
    return !context.program.types.holdsList(context.withThisType(asked, anyKind));
}

// A struct's field, or a tuple's named part, of exactly the type asked for, as a function may also write it.
void BodyChecker::checkFieldAsked(const FunctionInfo& asked, Type actual, Fit& fit) {
    const std::string_view name = context.names.text(asked.name);
    const Type wanted = context.withThisType(*asked.writtenReturnType, actual);
    // A field a part lends counts as the struct's own (the user's rule, docs/design/embedding.md).
    const Type holder = holderOf(actual, asked.name);
    std::vector<base::NameId> fields;
    if (context.program.types.hasParts(holder)) {
        fields = context.program.types.shape(holder).names;
    }
    const auto found = std::ranges::find(fields, asked.name);
    if (found != fields.end()) {
        const Type type = context.program.types.shape(holder).parts[static_cast<std::size_t>(found - fields.begin())];
        if (type != wanted) {
            fit.misfits.push_back(
                {.asked = &asked,
                 .why = std::format("its `{}` is {}, not {}", name, describe(type), describe(wanted))});
        }
        return;
    }
    if (context.program.types.isStruct(holder) && methodNamed(holder, asked.name)) {
        fit.misfits.push_back({.asked = &asked, .why = std::format("its `{}` is a method, not a field", name)});
        return;
    }
    if (lentByTwo(actual, asked, fit)) {
        return;
    }
    std::vector<std::string_view> candidates;
    for (const base::NameId field : fields) {
        candidates.push_back(context.names.text(field));
    }
    const std::optional<std::size_t> closest = closestName(name, candidates);
    fit.misfits.push_back(
        {.asked = &asked,
         .why = std::format("it has no field `{}`", name),
         .hint = closest ? std::format("is `{}` meant to be `{}`?", candidates[*closest], name) : ""});
}

// A written number can be a number of any type, a decimal only a decimal.
void BodyChecker::checkWrittenAsked(const FunctionInfo& asked, Type actual, Fit& fit) {
    if (!context.takesWritten(actual, *asked.asksWritten)) {
        const bool whole = *asked.asksWritten == OperandKind::wholeNumber;
        fit.misfits.push_back(
            {.asked = &asked,
             .why = std::format("a written {} can't be {}", whole ? "whole number" : "decimal", describe(actual))});
    }
}

void BodyChecker::checkOperatorAsked(const FunctionInfo& asked, Type actual, base::Span at, Fit& fit) {
    const lex::TokenKind symbol = *asked.symbol;
    std::vector<Operand> sides;
    for (const std::optional<Type>& side : asked.parameterTypes) {
        sides.push_back({.kind = OperandKind::value, .type = context.withThisType(*side, actual)});
    }
    const std::string text = std::format("`{}`", lex::spelling(symbol));
    if (structAmong(sides)) {
        const std::vector<std::uint32_t> versions = fittingVersions(symbol, sides);
        if (versions.size() == 1) {
            const FunctionInfo& version = context.functions[versions.front()];
            std::vector<Type> types;
            for (std::size_t side = 0; side < sides.size(); ++side) {
                types.push_back(version.parameterTypes[side].value_or(sides[side].type));
            }
            // One with blanks, `Pair[T] + Pair[T]`: its copy for these sides, as a call's.
            if (!version.blanks.empty()) {
                const OrderedArguments arguments = {.values = sides, .given = std::vector<bool>(sides.size(), true)};
                const Fit blanks = blanksFit(version, arguments);
                fit.needs = blanks.needs;
                fit.unknown = blanks.unknown;
                if (!blanks.fits()) {
                    return;
                }
                // fittingVersions takes only a version whose blanks the sides work out.
                types = copyKey(version, arguments).value();
            }
            checkGiven(givenBy(versions.front(), types, at, asked.returnsMut), asked, actual, text, fit);
            return;
        }
        if (const std::optional<ErrorCause> unread = context.mayBeUnread(symbol)) {
            fit.unknown = unread;
            return;
        }
    }
    if (const std::optional<Type> type = builtInResult(symbol, sides)) {
        checkGiven({.type = type}, asked, actual, text, fit);
        return;
    }
    const bool isOrder = symbol == lex::TokenKind::less || symbol == lex::TokenKind::lessEqual;
    const bool isList = context.program.types.isList(actual);
    if (isOrder && (isList || context.program.types.isTuple(actual))) {
        fit.misfits.push_back({.asked = &asked,
                               .why = isList ? "two lists may have no order, like [1, 5] and [2, 0]"
                                             : "two tuples may have no order, like (1, 5) and (2, 0)"});
        return;
    }
    const std::string between = sides.size() == 1 ? "" : " and " + describe(sides.back().type);
    fit.misfits.push_back(
        {.asked = &asked,
         .why = std::format("{} isn't defined for {}{}", text, describe(sides.front().type), between)});
}

void BodyChecker::checkMethodAsked(const FunctionInfo& asked, Type actual, base::Span at, FitsAsked& open, Fit& fit) {
    const std::string_view name = context.names.text(asked.name);
    const auto misfit = [&](std::string why, std::string hint = "") {
        fit.misfits.push_back({.asked = &asked, .why = std::move(why), .hint = std::move(hint)});
    };
    const bool isStruct = context.program.types.isStruct(actual);
    // A method a part lends counts as the struct's own; it takes the part as its `self` (docs/design/embedding.md).
    const Type holder = holderOf(actual, asked.name);
    const std::optional<std::uint32_t> found = isStruct ? methodNamed(holder, asked.name) : std::nullopt;
    if (!found) {
        if (isStruct && std::ranges::contains(context.program.types.shape(holder).names, asked.name)) {
            misfit(std::format("its `{}` is a field, not a method", name));
            return;
        }
        if (lentByTwo(actual, asked, fit)) {
            return;
        }
        std::vector<std::string_view> methods;
        if (isStruct) {
            for (const std::uint32_t method : structInfo(actual).methods) {
                methods.push_back(context.names.text(context.functions[method].name));
            }
        }
        const std::optional<std::size_t> closest = closestName(name, methods);
        misfit(std::format("it has no `{}`", name),
               closest ? std::format("is `{}` meant to be `{}`?", methods[*closest], name) : "");
        return;
    }
    const FunctionInfo& method = context.functions[*found];
    if (method.brokenSignature) {
        fit.unknown = method.brokenSignature;
        return;
    }
    const std::size_t count = asked.parameterTypes.size();
    if (method.parameterTypes.size() != count) {
        misfit(std::format("its `{}` takes {} argument{}, not {}", name, method.parameterTypes.size() - 1,
                           method.parameterTypes.size() == 2 ? "" : "s", count - 1));
        return;
    }
    std::vector<Type> types;
    std::vector<SliceToldByBody> toldByBody;
    for (std::size_t index = 0; index < count; ++index) {
        const std::string_view parameter = context.names.text(method.parameterNames[index]);
        if (method.parameterMuts[index] && !asked.parameterMuts[index]) {
            misfit(std::format("its `{}` changes `{}`, which the interface only looks at", name, parameter));
            return;
        }
        const Type wanted = index == 0 ? holder : context.withThisType(*asked.parameterTypes[index], actual);
        // It would take what the caller still has; a small value is copied (the user's choice,
        // docs/design/parameters.md).
        if (keptBy(method, index) && !keptBy(asked, index) && context.program.types.holdsList(wanted)) {
            const Type lent = *asked.parameterTypes[index];
            const std::string asking =
                index == 0 ? "keep self"
                           : std::format(
                                 "keep {}: {}", context.names.text(asked.parameterNames[index]),
                                 context.program.types.name(
                                     lent, context.names, static_cast<std::size_t>(context.checkOptions.maxTypeDepth)));
            fit.misfits.push_back({.asked = &asked,
                                   .why = std::format("its `{}` keeps `{}`, which is only lent to it", name, parameter),
                                   .hint = std::format("to hand it over, ask for `{}`", asking),
                                   .isOfKind = bigOnlyForKind(lent, actual)});
            return;
        }
        const std::optional<Type> taken = method.parameterTypes[index];
        if (taken && !takes(method, index, {.kind = OperandKind::value, .type = wanted}, *taken)) {
            misfit(
                std::format("its `{}` takes {} for `{}`, not {}", name, describe(*taken), parameter, describe(wanted)));
            return;
        }
        if (method.parameterSignatures[index]) {
            misfit(std::format("its `{}` takes a function for `{}`, not {}", name, parameter, describe(wanted)));
            return;
        }
        if (method.parameterInterfaces[index]) {
            const Fit inner = fitOf(wanted, *method.parameterInterfaces[index], at, open);
            if (inner.needs || inner.unknown) {
                fit.needs = inner.needs;
                fit.unknown = inner.unknown;
                return;
            }
            if (!inner.misfits.empty()) {
                misfit(std::format("its `{}` takes a `{}` for `{}`, which {} doesn't implement", name,
                                   context.names.text(context.interfaces[*method.parameterInterfaces[index]].name),
                                   parameter, describe(wanted)));
                return;
            }
        }
        types.push_back(taken.value_or(wanted));
        if (!asked.sliceOf(index) || !method.parameterMuts[index]) {
            continue;
        }
        const std::string whole =
            std::format("mut {}: {}", context.names.text(asked.parameterNames[index]),
                        context.program.types.name(*asked.parameterTypes[index], context.names,
                                                   static_cast<std::size_t>(context.checkOptions.maxTypeDepth)));
        if (method.takesOnlyWhole(index)) {
            fit.misfits.push_back({.asked = &asked,
                                   .why = std::format("its `{}` takes only a whole list for `{}`", name, parameter),
                                   .hint = std::format("to give it only whole lists, ask for `{}`", whole),
                                   .saySlice = saySliceHelp(context, method, index)});
            return;
        }
        if (!method.typeIsWritten(index)) {
            toldByBody.push_back(
                {.definition = *found, .types = {}, .parameter = static_cast<std::uint32_t>(index), .whole = whole});
        }
    }
    if (!method.blanks.empty()) {
        OrderedArguments arguments = {.values = {}, .given = std::vector<bool>(types.size(), true)};
        for (const Type type : types) {
            arguments.values.push_back({.kind = OperandKind::value, .span = at, .type = type});
        }
        const std::optional<std::vector<Type>> key = copyKey(method, arguments);
        std::optional<MissedCondition> missed;
        const Fit blanks = key ? blanksFit(method, arguments, &missed) : Fit{};
        fit.needs = blanks.needs;
        fit.unknown = blanks.unknown;
        if (missed && !blanks.misfits.empty()) {
            // "its `total` asks that `T` implements `Adds`, but a bool doesn't: `+` isn't defined for ..."
            misfit(std::format("its `{}` asks that `{}` implements `{}`, but {} doesn't: {}", name,
                               context.names.text(method.blanks[missed->blank].name),
                               context.names.text(context.interfaces[missed->interface].name), describe(missed->type),
                               reasons(blanks.misfits)));
        } else if (!key || !blanks.misfits.empty()) {
            misfit(std::format("its `{}` can't take what is asked as its blanks", name));
        }
        if (!key || !blanks.fits()) {
            return;
        }
        types = *key;
    }
    for (SliceToldByBody& told : toldByBody) {
        told.types = types;
        fit.toldByBody.push_back(std::move(told));
    }
    checkGiven(givenBy(*found, types, at, asked.returnsMut), asked, actual, std::format("its `{}`", name), fit);
}

/*
 * Whether a type fits an interface: each thing asked for, in order. Worked out once for each type and interface, then
 * remembered, so a call costs a lookup. A method may take an interface itself, so the question can come back to one
 * still open (`open`): it is then taken as fitting, and what rests on that is remembered only as part of the outermost.
 */
BodyChecker::Fit BodyChecker::fitOf(Type type, std::uint32_t interface, base::Span at, FitsAsked& open) {
    const std::pair<std::uint32_t, Type> question = {interface, type};
    if (const auto known = context.fits.find(question); known != context.fits.end()) {
        return known->second;
    }
    const InterfaceInfo& info = context.interfaces[interface];
    if (info.brokenBy) {
        return {.unknown = info.brokenBy};
    }
    if (context.program.types.isStruct(type) && structInfo(type).brokenSignature) {
        return {.unknown = structInfo(type).brokenSignature};
    }
    if (type == Type::nothing) {
        return {.unknown = toldLater("an interface's fit asked of nothing")};
    }
    if (std::ranges::contains(open, question)) {
        return {};
    }
    open.push_back(question);
    Fit fit;
    for (const FunctionInfo& asked : info.asked) {
        if (asked.asksWritten) {
            checkWrittenAsked(asked, type, fit);
        } else if (asked.asksField) {
            checkFieldAsked(asked, type, fit);
        } else if (asked.symbol) {
            checkOperatorAsked(asked, type, at, fit);
        } else {
            checkMethodAsked(asked, type, at, open, fit);
        }
        if (fit.needs) {
            break;
        }
    }
    open.pop_back();
    if (!fit.needs && !fit.unknown && (open.empty() || !fit.misfits.empty())) {
        context.fits.emplace(question, fit);
    }
    return fit;
}

BodyChecker::Fit BodyChecker::fitOf(Type type, std::uint32_t interface, base::Span at) {
    FitsAsked open;
    return fitOf(type, interface, at, open);
}

// The first argument that doesn't fit its parameter's interface or function type; a fit when all do. One that may not
// be known yet goes first, wherever it stands: it asks about each argument callFunction tells about.
BodyChecker::Fit BodyChecker::argumentsFit(const FunctionInfo& called, const OrderedArguments& arguments) {
    FirstMisfit first;
    std::size_t next = 0;
    for (std::size_t index = 0; index < arguments.given.size(); ++index) {
        if (!arguments.given[index]) {
            continue;
        }
        const Operand& argument = arguments.values[next++];
        // One with a blank is fitted once the blanks are settled (blanksFit).
        if (called.parameterSignatures[index] && !context.holdsBlank(called, *called.parameterSignatures[index]) &&
            first.mustWait(signatureFit(argument, *called.parameterSignatures[index]))) {
            return first.fit;
        }
        if (called.parameterInterfaces[index] &&
            first.mustWait(interfaceFit(argument, *called.parameterInterfaces[index]))) {
            return first.fit;
        }
    }
    return first.fit.fits() ? blanksFit(called, arguments) : first.fit;
}

// Whether an argument fits the interface its parameter takes.
BodyChecker::Fit BodyChecker::interfaceFit(const Operand& argument, std::uint32_t interface) {
    if (argument.kind == OperandKind::error) {
        return {.unknown = causeOf(argument)};
    }
    if (!typeOf(argument) && !isConstant(argument)) {
        return {.misfits = {{.asked = nullptr, .why = "this isn't a value"}}};
    }
    return fitOf(defaultType(argument), interface, argument.span);
}

// What the interface asks for, each line as it is written, and a misspelt method.
std::vector<diagnostics::Help> BodyChecker::misfitHelp(std::uint32_t interface,
                                                       const std::vector<Misfit>& misfits) const {
    std::vector<diagnostics::Help> helps;
    for (const Misfit& misfit : misfits) {
        if (misfit.saySlice) {
            helps.push_back(*misfit.saySlice);
        }
        if (!misfit.hint.empty()) {
            helps.push_back({.text = misfit.hint});
        }
        std::string_view line = misfit.asked->builtInLine;
        if (line.empty()) {
            const parse::NodeRange nodes = misfit.asked->nodes;
            // A field's line ends with its type's root, before the annotation's node and its own, both at the `:`.
            const std::size_t last = nodes.end - (misfit.asked->asksField ? 3 : 1);
            line = context.textOf(joined(context.nodeSpan(static_cast<std::uint32_t>(nodes.begin)),
                                         context.nodeSpan(static_cast<std::uint32_t>(last))));
        }
        if (!line.contains('\n')) {
            helps.push_back({.text = std::format("`{}` asks for `{}`",
                                                 context.names.text(context.interfaces[interface].name), line)});
        }
    }
    return helps;
}

// The line on which the type's struct says it implements the interface, if any: one naming it, whose `where` the type
// meets.
std::optional<ImplementsLine> BodyChecker::promised(Type type, std::uint32_t interface, base::Span at) {
    if (!context.program.types.isStruct(type) || context.isPlaceholder(type)) {
        return std::nullopt;
    }
    // A kind, `Sum[bool]`, has its struct's lines.
    const program::BuiltType shape = context.program.types.shape(type);
    const std::vector<Implemented> lines = context.functions[shape.definition].implemented;
    const std::vector<Type> blankTypes = shape.blankTypes;
    const auto meetsWhere = [&](const Implemented& line) {
        for (std::size_t index = 0; index < line.blanks.size(); ++index) {
            for (const std::uint32_t condition : line.blanks[index].interfaces) {
                if (!fitOf(blankTypes[index], condition, at).fits()) {
                    return false;
                }
            }
        }
        return true;
    };
    for (std::size_t line = 0; line < lines.size(); ++line) {
        if (lines[line].interface == interface && meetsWhere(lines[line])) {
            return ImplementsLine{.definition = shape.definition, .line = line};
        }
    }
    return std::nullopt;
}

// The receipt of an `implements` line's message: the one told, or a promise that its check will tell it.
diagnostics::Reported Context::implementsReceipt(ImplementsLine line) {
    if (const auto found = implementsMessages.find(line); found != implementsMessages.end()) {
        return found->second.receipt;
    }
    const diagnostics::Held held = collector.hold();
    implementsMessages.emplace(line, OwedMessage{.promise = held.promise, .receipt = held.receipt});
    return held.receipt;
}

// A type that fits if some of its methods keep the size of a list they are given: their bodies tell, once all are
// checked, as for a slice given to one (settleWindowCalls); `at` is where the struct says it fits, or is given.
void BodyChecker::noteToldByBody(const Fit& fit, std::uint32_t interface, base::Span at) {
    // An uncalled body makes no copy.
    if (uncalledBody) {
        return;
    }
    for (const SliceToldByBody& told : fit.toldByBody) {
        // One too deep is told where it is called.
        if (const std::optional<std::uint32_t> made = context.copyFor(told.definition, told.types, at, copy)) {
            context.windowCalls.given.push_back(
                {.to = {.copy = *made, .parameter = told.parameter},
                 .argument = at,
                 .asked = std::string(context.names.text(context.interfaces[interface].name)),
                 .wholeHelp = std::format("to give it only whole lists, ask for `{}`", told.whole),
                 .isByInterface = true});
        }
    }
}

// Whether the value fits the interface its parameter takes; told if not, but for a struct that says it does, which is
// told at its `implements`.
std::expected<void, ErrorCause> BodyChecker::takenByInterface(const Operand& value, std::uint32_t interface) {
    const Type type = defaultType(value);
    const Fit fit = fitOf(type, interface, value.span);
    if (fit.misfits.empty()) {
        if (fit.unknown) {
            return std::unexpected(*fit.unknown);
        }
        if (fit.needs) {
            throw std::logic_error("a fit waiting on a body where none may wait");
        }
        if (!fit.toldByBody.empty() && !promised(type, interface, value.span)) {
            noteToldByBody(fit, interface, value.span);
        }
        return {};
    }
    const bool isOfKind = std::ranges::all_of(fit.misfits, &Misfit::isOfKind);
    if (const std::optional<ImplementsLine> line = isOfKind ? std::nullopt : promised(type, interface, value.span)) {
        return std::unexpected(context.implementsReceipt(*line));
    }
    std::vector<diagnostics::Help> helps = misfitHelp(interface, fit.misfits);
    if (const std::optional<std::string> limit = promiseLimit(type, interface)) {
        helps.push_back({.text = *limit});
    }
    return std::unexpected(
        context.reportError(diagnostics::Kind::doesntImplement, value.span,
                            std::format("{} doesn't implement `{}`: {}", describe(type),
                                        context.names.text(context.interfaces[interface].name), reasons(fit.misfits)),
                            std::move(helps)));
}

// "`Sum` implements `Adds` only where `T: Adds`", for a kind its struct's `where` leaves out; nothing for another type.
std::optional<std::string> BodyChecker::promiseLimit(Type type, std::uint32_t interface) const {
    if (!context.program.types.isStruct(type) || context.isPlaceholder(type)) {
        return std::nullopt;
    }
    const std::uint32_t definition = context.program.types.shape(type).definition;
    const FunctionInfo& structure = context.functions[definition];
    for (const Implemented& line : structure.implemented) {
        if (line.interface != interface || line.blanks.empty()) {
            continue;
        }
        // Only what the `where` adds to the struct's own conditions.
        std::vector<std::string> conditions;
        for (std::size_t index = 0; index < line.blanks.size(); ++index) {
            for (const std::uint32_t condition : line.blanks[index].interfaces) {
                if (!std::ranges::contains(structure.blanks[index].interfaces, condition)) {
                    conditions.push_back(std::format("{}: {}", context.names.text(line.blanks[index].name),
                                                     context.names.text(context.interfaces[condition].name)));
                }
            }
        }
        return std::format("`{}` implements `{}` only where `{}`", context.names.text(structure.name),
                           context.names.text(context.interfaces[interface].name), commaJoined(conditions));
    }
    return std::nullopt;
}

// For a broken promise in a struct with blanks and no `where`: the `where` that would make it true, giving each blank
// the interface itself, as "pairs add where their parts add"; nothing if that wouldn't do. The kind tried is made once
// (Context::whereTrials), as its fit may first need a body checked: `needs`, for checkImplements to check and ask
// again.
std::optional<std::string> BodyChecker::whereHelp(std::uint32_t definition, std::uint32_t interface, base::Span at,
                                                  std::optional<std::uint32_t>& needs) {
    // Copies: making placeholders adds to `functions`.
    const std::vector<Blank> blanks = context.functions[definition].blanks;
    std::vector<Type> trial;
    std::vector<std::string_view> names;
    std::vector<std::string> conditions;
    const std::string_view interfaceName = context.names.text(context.interfaces[interface].name);
    const auto [made, isNew] = context.whereTrials.try_emplace({definition, interface}, Type::nothing);
    for (const Blank& blank : blanks) {
        std::vector<std::uint32_t> fitted = blank.interfaces;
        if (!std::ranges::contains(fitted, interface)) {
            fitted.push_back(interface);
        }
        if (isNew) {
            trial.push_back(context.placeholderFitting(blank.name, std::move(fitted)));
        }
        names.push_back(context.names.text(blank.name));
        conditions.push_back(std::format("{}: {}", names.back(), interfaceName));
    }
    if (isNew) {
        made->second = context.kindOf(definition, std::move(trial));
    }
    const Fit fit = fitOf(made->second, interface, at);
    needs = fit.needs;
    if (!fit.fits()) {
        return std::nullopt;
    }
    return std::format("to promise it only where {} {} `{}`, write `implements {} where {}`", listed(names),
                       names.size() == 1 ? "implements" : "implement", interfaceName, interfaceName,
                       commaJoined(conditions));
}

std::optional<std::uint32_t> BodyChecker::checkImplemented(ImplementsLine line) {
    const std::uint32_t definition = line.definition;
    // A copy: checking adds to `functions`.
    const Implemented implemented = context.functions[definition].implemented[line.line];
    // With a `where`, the kind standing for those meeting it; a mistake in one of its interfaces is already told.
    Type kind = *context.functions[definition].builds;
    if (!implemented.blanks.empty()) {
        std::vector<Type> placeholders;
        for (const Blank& blank : implemented.blanks) {
            if (std::ranges::any_of(blank.interfaces,
                                    [&](std::uint32_t one) { return context.interfaces[one].brokenBy.has_value(); })) {
                return std::nullopt;
            }
            placeholders.push_back(blank.placeholder);
        }
        kind = context.kindOf(definition, std::move(placeholders));
    }
    const Fit fit = fitOf(kind, implemented.interface, implemented.span);
    if (!fit.needs && !fit.misfits.empty()) {
        std::vector<diagnostics::Help> helps = misfitHelp(implemented.interface, fit.misfits);
        if (implemented.blanks.empty() && !context.functions[definition].blanks.empty()) {
            std::optional<std::uint32_t> needs;
            const std::optional<std::string> where =
                whereHelp(definition, implemented.interface, implemented.span, needs);
            if (needs) {
                return needs;
            }
            if (where) {
                helps.push_back({.text = *where});
            }
        }
        context.tellImplements(
            line, {.kind = diagnostics::Kind::doesntImplement,
                   .span = implemented.span,
                   .message = std::format(
                       "`{}` implements `{}`, but {}", context.names.text(context.functions[definition].name),
                       context.names.text(context.interfaces[implemented.interface].name), reasons(fit.misfits)),
                   .help = std::move(helps)});
    }
    if (fit.fits()) {
        noteToldByBody(fit, implemented.interface, implemented.span);
    }
    return fit.needs;
}

// Told once: keeping the promise a call took for it, if one did, so the call's error holds this message's receipt.
void Context::tellImplements(ImplementsLine line, diagnostics::Diagnostic diagnostic) {
    const auto found = implementsMessages.find(line);
    if (found == implementsMessages.end()) {
        const diagnostics::Reported receipt = reportError(diagnostic.kind, diagnostic.span.value(),
                                                          std::move(diagnostic.message), std::move(diagnostic.help));
        implementsMessages.emplace(line, OwedMessage{.promise = std::nullopt, .receipt = receipt});
        return;
    }
    if (!found->second.promise) {
        throw std::logic_error("an `implements` line told twice");
    }
    collector.keep(*found->second.promise, std::move(diagnostic));
    found->second.promise.reset();
}

} // namespace check
