#include "check/checker.h"

#include <algorithm>
#include <format>
#include <vector>

// Functions with blanks, `sum[T: Adds](a: T, b: T)` (docs/design/functions.md). A parameter that is a `T` is one with
// its type left out, so a call makes a copy per type; here every `T` of a call is given its one type
// (docs/architecture/generics.md).

namespace check {

using program::Type;

bool Context::holdsBlank(const FunctionInfo& info, Type type) const {
    if (std::ranges::contains(info.blanks, type, &Blank::placeholder)) {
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
    for (std::size_t index = 0; index < info.parameterBlanks.size(); ++index) {
        if (!given.empty() && !given[index]) {
            continue;
        }
        const Type type = parameterTypes[next++];
        if (info.parameterBlanks[index]) {
            types[*info.parameterBlanks[index]] = type;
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
    std::vector<Type> placeholdersHere;
    for (const Blank& blank : info.blanks) {
        placeholdersHere.push_back(blank.placeholder);
    }
    return replaced(*info.writtenReturnType, placeholdersHere, blankTypes(info, parameterTypes, given));
}

// The return type this body's returns must meet; none when unknown, as a `T` is in a body nothing called.
std::optional<Type> BodyChecker::writtenReturn() const {
    if (copy) {
        return context.copies[*copy].returnType;
    }
    const std::optional<Type> written = info->writtenReturnType;
    return written && context.holdsBlank(*info, *written) ? std::nullopt : written;
}

// Each blank's name a type while its function's body or defaults are checked; with no types, as in a body nothing
// called, taken as already reported.
void BodyChecker::defineBlanks(const std::vector<Type>& types) {
    const std::vector<Blank>& blanks = info->oneKindOf ? context.functions[*info->oneKindOf].blanks : info->blanks;
    for (std::size_t index = 0; index < blanks.size(); ++index) {
        const Blank& blank = blanks[index];
        // A name taken was told at the first line.
        if (context.scopes.find(blank.name).kind != BindingKind::none) {
            continue;
        }
        const Type type = types.empty() ? Type::nothing : types[index];
        context.scopes.define(blank.name, {.kind = type == Type::nothing ? BindingKind::broken : BindingKind::type,
                                           .id = static_cast<std::uint32_t>(type),
                                           .definedAt = blank.span.start});
    }
}

// The given arguments whose parameters are this blank, with their parameters' places.
std::vector<BodyChecker::BlankArgument>
BodyChecker::argumentsOf(const FunctionInfo& called, const OrderedArguments& arguments, std::size_t blank) const {
    std::vector<BlankArgument> found;
    std::size_t next = 0;
    for (std::size_t index = 0; index < arguments.given.size(); ++index) {
        if (!arguments.given[index]) {
            continue;
        }
        const Operand& value = arguments.values[next++];
        if (called.parameterBlanks[index] == blank) {
            found.push_back({.parameter = index, .value = &value});
        }
    }
    return found;
}

// The one type all these arguments take, as the sides of a sum do (the user's rule, docs/design/numbers.md): the first
// one's that every argument meets, a written number's the one it has alone. A `mut` one keeps its own. None when they
// clash, or one is no value.
std::optional<Type> BodyChecker::sharedType(const FunctionInfo& called,
                                            const std::vector<BlankArgument>& arguments) const {
    for (const BlankArgument& candidate : arguments) {
        if (!typeOf(*candidate.value) && !isConstant(*candidate.value)) {
            return std::nullopt;
        }
        const Type type = defaultType(*candidate.value);
        const bool meetsAll = std::ranges::all_of(arguments, [&](const BlankArgument& argument) {
            return called.parameterMuts[argument.parameter] ? fits(*argument.value, type)
                                                            : meets(*argument.value, type);
        });
        if (meetsAll) {
            return type;
        }
    }
    return std::nullopt;
}

// The first argument that can't share a type with those before it, and the one it clashes with.
void BodyChecker::reportBlankClash(const FunctionInfo& called, const Blank& blank,
                                   const std::vector<BlankArgument>& arguments) {
    for (std::size_t last = 1; last < arguments.size(); ++last) {
        if (sharedType(called, {arguments.begin(), arguments.begin() + static_cast<std::ptrdiff_t>(last) + 1})) {
            continue;
        }
        const BlankArgument& clashing = arguments[last];
        const auto before = std::ranges::find_if(
            arguments.begin(), arguments.begin() + static_cast<std::ptrdiff_t>(last),
            [&](const BlankArgument& earlier) { return !sharedType(called, {earlier, clashing}); });
        const BlankArgument& other = before->parameter == clashing.parameter ? arguments.front() : *before;
        const std::string_view otherName = context.names.text(called.parameterNames[other.parameter]);
        const std::string_view name = context.names.text(called.parameterNames[clashing.parameter]);
        context.report(diagnostics::Kind::mismatchedTypes, clashing.value->span,
                       std::format("`{}` and `{}` are both `{}`, one type, but `{}` is {} and `{}` is {}", otherName,
                                   name, context.names.text(blank.name), otherName, describeOperand(*other.value), name,
                                   describeOperand(*clashing.value)));
        return;
    }
}

// Whether each blank's arguments share a type that fits its conditions; told if not.
bool BodyChecker::blanksFine(const FunctionInfo& called, const OrderedArguments& arguments) {
    bool fine = true;
    for (std::size_t index = 0; index < called.blanks.size(); ++index) {
        const std::vector<BlankArgument> found = argumentsOf(called, arguments, index);
        const std::optional<Type> type = sharedType(called, found);
        if (!type) {
            reportBlankClash(called, called.blanks[index], found);
            fine = false;
            continue;
        }
        const Operand value = {.kind = OperandKind::value, .span = found.front().value->span, .type = *type};
        for (const std::uint32_t interface : called.blanks[index].interfaces) {
            fine = takenByInterface(value, interface) && fine;
        }
    }
    return fine;
}

// The first blank whose type doesn't fit a condition, or may not yet; a fit when all do, a clash left to blanksFine.
Fit BodyChecker::blanksFit(const FunctionInfo& called, const OrderedArguments& arguments) {
    for (std::size_t index = 0; index < called.blanks.size(); ++index) {
        const std::vector<BlankArgument> found = argumentsOf(called, arguments, index);
        const std::optional<Type> type = sharedType(called, found);
        if (!type) {
            return {.unknown = true};
        }
        for (const std::uint32_t interface : called.blanks[index].interfaces) {
            Fit fit = fitOf(*type, interface, found.front().value->span);
            if (!fit.fits()) {
                return fit;
            }
        }
    }
    return {};
}

} // namespace check
