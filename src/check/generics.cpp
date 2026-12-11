#include "check/checker.h"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <vector>

// Functions with blanks, `sum[T: Adds](a: T, b: T)` (docs/design/functions.md). A parameter with a `T` in it is one
// with its type left out, so a call makes a copy per type; here every `T` of a call is given its one type
// (docs/architecture/generics.md).

namespace check {

using program::Type;

std::optional<std::size_t> Context::blankOf(const FunctionInfo& info, Type type) {
    const auto found = std::ranges::find(info.blanks, type, &Blank::placeholder);
    return found == info.blanks.end() ? std::nullopt : std::optional<std::size_t>(found - info.blanks.begin());
}

std::vector<Type> Context::placeholdersOf(const FunctionInfo& info) {
    std::vector<Type> placeholders;
    for (const Blank& blank : info.blanks) {
        placeholders.push_back(blank.placeholder);
    }
    return placeholders;
}

// Whether a parameter's type was written as just `Pair`.
bool Context::isBareStruct(const FunctionInfo& info, Type pattern) const {
    if (!program.types.isStruct(pattern) || program.types.shape(pattern).blankTypes.empty()) {
        return false;
    }
    const std::optional<std::size_t> blank = blankOf(info, program.types.shape(pattern).blankTypes.front());
    return blank && info.blanks[*blank].unnamedOf;
}

// `Pair[T]` laid beside `Pair[f64]`, a type made from it: what each blank in it is.
void Context::matchBlanks(const FunctionInfo& info, Type pattern, Type type, std::vector<Type>& found) const {
    if (const std::optional<std::size_t> blank = blankOf(info, pattern)) {
        found[*blank] = type;
        return;
    }
    if (!holdsBlank(info, pattern) || !program::isBuilt(type)) {
        return;
    }
    const bool isTuple = program.types.isTuple(pattern);
    const program::BuiltType& inPattern = program.types.shape(pattern);
    const program::BuiltType& inType = program.types.shape(type);
    const std::vector<Type>& patterns = isTuple ? inPattern.parts : inPattern.blankTypes;
    const std::vector<Type>& types = isTuple ? inType.parts : inType.blankTypes;
    for (std::size_t part = 0; part < std::min(patterns.size(), types.size()); ++part) {
        matchBlanks(info, patterns[part], types[part], found);
    }
}

bool Context::holdsBlank(const FunctionInfo& info, Type type) const {
    if (blankOf(info, type)) {
        return true;
    }
    if (!program.types.isTuple(type) && !program.types.isStruct(type)) {
        return false;
    }
    const program::BuiltType& shape = program.types.shape(type);
    return std::ranges::any_of(shape.kind == program::BuiltKind::tuple ? shape.parts : shape.blankTypes,
                               [&](Type part) { return holdsBlank(info, part); });
}

// What each blank is in a copy with these parameter types; `given` as a filler's, else empty. A struct's are its
// type's.
std::vector<Type> Context::blankTypes(const FunctionInfo& info, const std::vector<Type>& parameterTypes,
                                      const std::vector<bool>& given) const {
    if (info.builds) {
        return program.types.shape(*info.builds).blankTypes;
    }
    std::vector<Type> types(info.blanks.size(), Type::nothing);
    std::size_t next = 0;
    for (std::size_t index = 0; index < info.parameterPatterns.size(); ++index) {
        if (!given.empty() && !given[index]) {
            continue;
        }
        const Type type = parameterTypes[next++];
        if (info.parameterPatterns[index]) {
            matchBlanks(info, *info.parameterPatterns[index], type, types);
        }
    }
    return types;
}

// The return type as written, each blank in it made the copy's type.
std::optional<Type> Context::writtenReturn(const FunctionInfo& info, const std::vector<Type>& parameterTypes,
                                           const std::vector<bool>& given) {
    if (!info.writtenReturnType || info.blanks.empty()) {
        return info.writtenReturnType;
    }
    return replaced(*info.writtenReturnType, placeholdersOf(info), blankTypes(info, parameterTypes, given));
}

// The return type this body's returns must meet; none when unknown, as a `T` is in a body nothing called.
std::optional<Type> BodyChecker::writtenReturn() const {
    const std::optional<Type> written = copy ? context.copies[*copy].returnType : info->writtenReturnType;
    if (!written || isBroken(*written) || (!copy && context.holdsBlank(*info, *written))) {
        return std::nullopt;
    }
    return written;
}

// Each blank's name a type while its function's body or defaults are checked; with no types, as in a body nothing
// called, taken as already reported.
void BodyChecker::defineBlanks(const std::vector<Type>& types) {
    const std::vector<Blank>& blanks = info->oneKindOf ? context.functions[*info->oneKindOf].blanks : info->blanks;
    for (std::size_t index = 0; index < blanks.size(); ++index) {
        const Blank& blank = blanks[index];
        // A name taken was told at the first line.
        if (blank.unnamedOf || context.scopes.find(blank.name).kind != BindingKind::none) {
            continue;
        }
        if (types.empty()) {
            context.scopes.define(blank.name, Binding::broken(unknown(), blank.span.start));
            continue;
        }
        // One no parameter holds was told at the first line.
        if (types[index] == Type::nothing && info->brokenSignature) {
            context.scopes.define(blank.name, Binding::broken(*info->brokenSignature, blank.span.start));
            continue;
        }
        // Else only a filler leaves one out, held by left-out defaults alone: it binds it once worked out
        // (bindBlanksBefore).
        if (types[index] == Type::nothing) {
            if (!copy || context.copies[*copy].given.empty()) {
                throw std::logic_error("a copy's blank not worked out");
            }
            continue;
        }
        context.scopes.define(
            blank.name,
            {.kind = BindingKind::type, .id = static_cast<std::uint32_t>(types[index]), .definedAt = blank.span.start});
    }
}

/*
 * The parts of an argument that stand where a blank does in its parameter's type: all of it for `T`, two for `(T, T)`.
 * A pair written in place gives its fields, as it isn't any kind yet. False when it hasn't the pattern's shape; the
 * types in it that are no blank's are left to untakenAs.
 */
bool BodyChecker::addBlankArguments(const FunctionInfo& called, Type pattern, const BlankArgument& argument,
                                    BlankArguments& found) const {
    if (const std::optional<std::size_t> blank = Context::blankOf(called, pattern)) {
        found[*blank].push_back(argument);
        return true;
    }
    if (!context.holdsBlank(called, pattern)) {
        return true;
    }
    BlankArgument part = argument;
    part.whole = false;
    if (argument.value && argument.value->kind == OperandKind::writtenTuple) {
        const std::optional<std::vector<Type>> patterns = partTypesAs(*argument.value, pattern);
        for (std::size_t index = 0; patterns && index < patterns->size(); ++index) {
            part.value = &argument.value->writtenParts[index];
            part.type = defaultType(*part.value);
            part.span = part.value->span;
            if (!addBlankArguments(called, (*patterns)[index], part, found)) {
                return false;
            }
        }
        return patterns.has_value();
    }
    const program::TypeTable& types = context.program.types;
    const bool isTuple = types.isTuple(pattern);
    const bool hasType = !argument.value || typeOf(*argument.value);
    if (!hasType || (isTuple ? !types.isTuple(argument.type) : !types.isStruct(argument.type))) {
        return false;
    }
    const program::BuiltType& inPattern = types.shape(pattern);
    const program::BuiltType& inType = types.shape(argument.type);
    if (isTuple ? inPattern.parts.size() != inType.parts.size() : inPattern.definition != inType.definition) {
        return false;
    }
    part.value = nullptr;
    part.rule = isTuple ? argument.rule : BlankRule::same;
    const std::vector<Type>& patterns = isTuple ? inPattern.parts : inPattern.blankTypes;
    const std::vector<Type>& partTypes = isTuple ? inType.parts : inType.blankTypes;
    for (std::size_t index = 0; index < patterns.size(); ++index) {
        part.type = partTypes[index];
        if (!addBlankArguments(called, patterns[index], part, found)) {
            return false;
        }
    }
    return true;
}

bool BodyChecker::addBlankArguments(const FunctionInfo& called, std::size_t parameter, const Operand& value,
                                    BlankArguments& found) const {
    const std::optional<Type> pattern = called.parameterPatterns[parameter];
    const BlankArgument argument = {.parameter = parameter,
                                    .value = &value,
                                    .type = defaultType(value),
                                    .span = value.span,
                                    .rule = called.parameterMuts[parameter] ? BlankRule::fits : BlankRule::meets,
                                    .whole = true};
    return !pattern || addBlankArguments(called, *pattern, argument, found);
}

// Each blank's arguments among the given ones; or the first that hasn't its parameter's shape.
std::optional<BodyChecker::UntakenArgument>
BodyChecker::matchPatterns(const FunctionInfo& called, const OrderedArguments& arguments, BlankArguments& found) const {
    found.resize(called.blanks.size());
    std::size_t next = 0;
    for (std::size_t index = 0; index < arguments.given.size(); ++index) {
        if (!arguments.given[index]) {
            continue;
        }
        const Operand& value = arguments.values[next++];
        if (!addBlankArguments(called, index, value, found)) {
            return UntakenArgument{.parameter = index, .value = &value};
        }
    }
    return std::nullopt;
}

// The first argument its parameter doesn't take once each blank is its type: `(1, true)` for a `(T, f64)`.
std::optional<BodyChecker::UntakenArgument>
BodyChecker::untakenAs(const FunctionInfo& called, const OrderedArguments& arguments, const std::vector<Type>& types) {
    std::size_t next = 0;
    for (std::size_t index = 0; index < arguments.given.size(); ++index) {
        if (!arguments.given[index]) {
            continue;
        }
        const Operand& value = arguments.values[next++];
        const std::optional<Type> pattern = called.parameterPatterns[index];
        if (!pattern || Context::blankOf(called, *pattern)) {
            continue;
        }
        if (!takes(called, index, value, context.replaced(*pattern, Context::placeholdersOf(called), types))) {
            return UntakenArgument{.parameter = index, .value = &value};
        }
    }
    return std::nullopt;
}

bool BodyChecker::takesBlank(const BlankArgument& argument, Type type) const {
    if (argument.rule == BlankRule::same) {
        return argument.type == type;
    }
    const Operand part = {.kind = OperandKind::value, .type = argument.type};
    const Operand& value = argument.value ? *argument.value : part;
    return argument.rule == BlankRule::fits ? fits(value, type) : meets(value, type);
}

// The one type all these arguments take, as the sides of a sum do (the user's rule, docs/design/numbers.md): the first
// one's that every argument takes, a written number's the one it has alone. None when they clash, or one is no value.
std::optional<Type> BodyChecker::sharedType(std::span<const BlankArgument> arguments) const {
    for (const BlankArgument& candidate : arguments) {
        if (candidate.value && !typeOf(*candidate.value) && !isConstant(*candidate.value)) {
            return std::nullopt;
        }
        if (std::ranges::all_of(arguments,
                                [&](const BlankArgument& argument) { return takesBlank(argument, candidate.type); })) {
            return candidate.type;
        }
    }
    return std::nullopt;
}

// With `called`, a blank only left-out defaults hold stays its placeholder: the call's filler works it out from them.
std::optional<std::vector<Type>> BodyChecker::sharedTypes(const BlankArguments& found,
                                                          const FunctionInfo* called) const {
    std::vector<Type> types;
    for (std::size_t index = 0; index < found.size(); ++index) {
        const std::vector<BlankArgument>& arguments = found[index];
        if (called && arguments.empty()) {
            types.push_back(called->blanks[index].placeholder);
            continue;
        }
        const std::optional<Type> type = sharedType(arguments);
        if (!type) {
            return std::nullopt;
        }
        types.push_back(*type);
    }
    return types;
}

// What each blank is in this call; none if the arguments can't say, left to blanksFine to tell.
std::optional<std::vector<Type>> BodyChecker::solvedBlanks(const FunctionInfo& called,
                                                           const OrderedArguments& arguments) {
    if (called.blanks.empty()) {
        return std::vector<Type>{};
    }
    BlankArguments found;
    if (matchPatterns(called, arguments, found)) {
        return std::nullopt;
    }
    std::optional<std::vector<Type>> types = sharedTypes(found, &called);
    return types && !untakenAs(called, arguments, *types) ? types : std::nullopt;
}

std::string BodyChecker::describeBlankArgument(const BlankArgument& argument) const {
    return argument.value ? describeOperand(*argument.value) : describe(argument.type);
}

// The first argument that can't share a type with those before it, and the one it clashes with.
diagnostics::Reported BodyChecker::reportBlankClash(const FunctionInfo& called, const Blank& blank,
                                                    std::span<const BlankArgument> arguments) {
    for (std::size_t last = 1; last < arguments.size(); ++last) {
        if (sharedType(arguments.first(last + 1))) {
            continue;
        }
        const BlankArgument& clashing = arguments[last];
        const auto before = std::ranges::find_if(arguments.first(last), [&](const BlankArgument& earlier) {
            return !sharedType(std::vector{earlier, clashing});
        });
        const BlankArgument& other = before == arguments.first(last).end() ? arguments.front() : *before;
        const std::string_view blankName = context.names.text(blank.name);
        const std::string_view otherName = context.names.text(called.parameterNames[other.parameter]);
        const std::string_view name = context.names.text(called.parameterNames[clashing.parameter]);
        const std::string otherType = describeBlankArgument(other);
        const std::string type = describeBlankArgument(clashing);
        std::string message;
        if (otherType == type) {
            // Two blanks of one name, as two `p: Pair` parameters have: each a pair of its own type.
            message = std::format("`{}` is one type, but `{}` and `{}` may hold two different types", blankName,
                                  context.textOf(other.span), context.textOf(clashing.span));
        } else if (other.whole && clashing.whole) {
            message = std::format("`{}` and `{}` are both `{}`, one type, but `{}` is {} and `{}` is {}", otherName,
                                  name, blankName, otherName, otherType, name, type);
        } else if (other.parameter == clashing.parameter) {
            message =
                std::format("`{}` is one type, but in `{}` it is both {} and {}", blankName, name, otherType, type);
        } else {
            message = std::format("`{}` is one type, but it is {} in `{}` and {} in `{}`", blankName, otherType,
                                  otherName, type, name);
        }
        return context.reportError(diagnostics::Kind::mismatchedTypes, clashing.span, std::move(message));
    }
    throw std::logic_error("blanks whose arguments share a type told as clashing");
}

// Whether each blank's arguments share a type that fits its conditions; told if not, the first mistake's cause.
std::expected<void, ErrorCause> BodyChecker::blanksFine(const FunctionInfo& called, const OrderedArguments& arguments) {
    BlankArguments found;
    if (const std::optional<UntakenArgument> untaken = matchPatterns(called, arguments, found)) {
        return std::unexpected(reportWrongArgument(called, untaken->parameter, *untaken->value,
                                                   *called.parameterPatterns[untaken->parameter]));
    }
    std::optional<ErrorCause> broken;
    for (std::size_t index = 0; index < called.blanks.size(); ++index) {
        const Blank& blank = called.blanks[index];
        if (found[index].empty()) {
            continue;
        }
        const std::optional<Type> type = sharedType(found[index]);
        if (!type) {
            const diagnostics::Reported told = reportBlankClash(called, blank, found[index]);
            broken = broken.value_or(told);
            continue;
        }
        const Operand value = {.kind = OperandKind::value, .span = found[index].front().span, .type = *type};
        for (const std::uint32_t interface : blank.interfaces) {
            // A `s: Sum` asks what its struct does: a mistake told where the argument's kind was written.
            if (blank.unnamedOf) {
                const Fit fit = fitOf(*type, interface, value.span);
                if (fit.unknown) {
                    broken = broken.value_or(*fit.unknown);
                } else if (!fit.misfits.empty()) {
                    broken = broken.value_or(context.writtenConditionReceipt(*type, interface));
                } else if (fit.needs) {
                    throw std::logic_error("a bare struct's kind waiting on a body where none may wait");
                }
            } else if (const std::expected<void, ErrorCause> taken = takenByInterface(value, interface); !taken) {
                broken = broken.value_or(taken.error());
            }
        }
    }
    if (broken) {
        return std::unexpected(*broken);
    }
    if (const std::optional<UntakenArgument> untaken =
            untakenAs(called, arguments, sharedTypes(found, &called).value())) {
        return std::unexpected(reportWrongArgument(called, untaken->parameter, *untaken->value,
                                                   *called.parameterPatterns[untaken->parameter]));
    }
    return {};
}

// The first blank whose type doesn't fit a condition, or may not yet; a fit when all do. Blanks the arguments can't
// work out are a misfit, which only blanksFine tells.
// `missed`, if given, names the blank, its type and the condition.
Fit BodyChecker::blanksFit(const FunctionInfo& called, const OrderedArguments& arguments,
                           std::optional<MissedCondition>* missed) {
    BlankArguments found;
    const std::optional<std::vector<Type>> types =
        matchPatterns(called, arguments, found) ? std::nullopt : sharedTypes(found, &called);
    if (!types) {
        return {.misfits = {{.asked = nullptr, .why = "its blanks can't be worked out from these"}}};
    }
    for (std::size_t index = 0; index < called.blanks.size(); ++index) {
        if (found[index].empty()) {
            continue;
        }
        for (const std::uint32_t interface : called.blanks[index].interfaces) {
            Fit fit = fitOf((*types)[index], interface, found[index].front().span);
            if (!fit.fits()) {
                if (missed) {
                    *missed = MissedCondition{.blank = index, .type = (*types)[index], .interface = interface};
                }
                return fit;
            }
        }
    }
    return {};
}

} // namespace check
