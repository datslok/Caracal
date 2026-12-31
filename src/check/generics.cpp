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
    if (program.types.isSignature(pattern)) {
        // A function value given with a written type is laid beside it; one without says nothing here.
        const Type signature = program.types.isFunction(type) ? program.types.shape(type).element : type;
        if (!program.types.isSignature(signature) ||
            program.types.shape(signature).parts.size() != program.types.shape(pattern).parts.size()) {
            return;
        }
        const program::BuiltType& inPattern = program.types.shape(pattern);
        const program::BuiltType& inType = program.types.shape(signature);
        for (std::size_t input = 0; input < inPattern.parts.size(); ++input) {
            matchBlanks(info, inPattern.parts[input], inType.parts[input], found);
        }
        matchBlanks(info, inPattern.element, inType.element, found);
        return;
    }
    const bool isTuple = program.types.isTuple(pattern);
    const program::BuiltType& inPattern = program.types.shape(pattern);
    const program::BuiltType& inType = program.types.shape(type);
    if (program.types.isList(pattern)) {
        matchBlanks(info, inPattern.element, inType.element, found);
        return;
    }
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
    if (program.types.isSignature(type)) {
        const program::BuiltType& signature = program.types.shape(type);
        return holdsBlank(info, signature.element) ||
               std::ranges::any_of(signature.parts, [&](Type input) { return holdsBlank(info, input); });
    }
    if (program.types.isList(type)) {
        return holdsBlank(info, program.types.shape(type).element);
    }
    if (!program.types.isTuple(type) && !program.types.isStruct(type)) {
        return false;
    }
    const program::BuiltType& shape = program.types.shape(type);
    return std::ranges::any_of(shape.kind == program::BuiltKind::tuple ? shape.parts : shape.blankTypes,
                               [&](Type part) { return holdsBlank(info, part); });
}

// Whether a `List[T]` is the type, or a part of it.
bool Context::listsBlank(const FunctionInfo& info, Type type) const {
    if (program.types.isList(type)) {
        return holdsBlank(info, type);
    }
    return program.types.isTuple(type) &&
           std::ranges::any_of(program.types.shape(type).parts, [&](Type part) { return listsBlank(info, part); });
}

// Why a list in this type, its blanks now types, can't hold its elements yet; none when each can.
std::optional<std::string> Context::whyUnlisted(Type type) {
    if (program.types.isList(type)) {
        const Type element = program.types.shape(type).element;
        const std::optional<std::string> why = notListedYet(program.types, element);
        return why ? why : whyUnlisted(element);
    }
    // A struct without blanks was asked where its fields are written.
    const bool isKind = program.types.isStruct(type) && !program.types.shape(type).blankTypes.empty();
    if (!program.types.isTuple(type) && !isKind) {
        return std::nullopt;
    }
    // Asked once each, as a `Pair[Pair[Pair[f64]]]` doubles its parts at every level.
    if (const auto known = unlisted.find(type); known != unlisted.end()) {
        return known->second;
    }
    std::optional<std::string> why;
    const std::vector<Type> parts = program.types.shape(type).parts;
    for (std::size_t part = 0; part < parts.size() && !why; ++part) {
        why = whyUnlisted(parts[part]);
    }
    return unlisted.emplace(type, std::move(why)).first->second;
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
        } else if (info.parameterSignatures[index]) {
            matchBlanks(info, *info.parameterSignatures[index], type, types);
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
        if (blank.unnamedOf || context.scopes.findTaken(blank.name).kind != BindingKind::none) {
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
    if (context.program.types.isList(pattern)) {
        return addListArgument(called, pattern, argument, found);
    }
    BlankArgument part = argument;
    part.whole = false;
    // A struct where `(x: T, y: T)` is expected says each blank by its field of that name; one that may not
    // pass there, given to a `mut` parameter or in a list, untakenAs refuses.
    if (const auto fields = context.fieldsAsTuple(argument.type, pattern)) {
        part.value = nullptr;
        for (std::size_t index = 0; index < fields->size(); ++index) {
            part.type = context.program.types.shape(argument.type).parts[(*fields)[index]];
            if (!addBlankArguments(called, context.program.types.shape(pattern).parts[index], part, found)) {
                return false;
            }
        }
        return true;
    }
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

// An argument for a `List[T]`: a list with a type says what its elements are, and never changes it; one written in
// place takes the type its elements meet.
bool BodyChecker::addListArgument(const FunctionInfo& called, Type list, const BlankArgument& argument,
                                  BlankArguments& found) const {
    const program::TypeTable& types = context.program.types;
    const Type pattern = types.shape(list).element;
    BlankArgument inside = argument;
    inside.whole = false;
    if (argument.value && argument.value->kind == OperandKind::writtenList) {
        for (const Operand& element : argument.value->writtenParts) {
            inside.elements.push_back(&element);
        }
        inside.type = isEmptyList(*argument.value) ? Type::nothing : types.shape(argument.value->type).element;
        return addElements(called, pattern, inside, found);
    }
    if ((argument.value && !typeOf(*argument.value)) || !types.isList(argument.type)) {
        return false;
    }
    inside.value = nullptr;
    inside.type = types.shape(argument.type).element;
    inside.rule = BlankRule::same;
    return addBlankArguments(called, pattern, inside, found);
}

// Written elements for a `T` are one argument, as they share one type: `(0, 1.5)` and `(1.5, 0)` two pairs of decimals.
// Those of rows are the elements of them all; empty lists say nothing.
bool BodyChecker::addElements(const FunctionInfo& called, Type pattern, const BlankArgument& elements,
                              BlankArguments& found) const {
    const program::TypeTable& types = context.program.types;
    const auto first = std::ranges::find_if(elements.elements, [&](const Operand* one) { return !hasNoType(*one); });
    if (first == elements.elements.end()) {
        return true;
    }
    BlankArgument inside = elements;
    inside.value = *first;
    if (const std::optional<std::size_t> blank = Context::blankOf(called, pattern)) {
        // A `T` alone says no type for elements that share none.
        if (elements.type == Type::nothing) {
            return false;
        }
        found[*blank].push_back(inside);
        return true;
    }
    const bool areRows = std::ranges::all_of(elements.elements,
                                             [](const Operand* one) { return one->kind == OperandKind::writtenList; });
    inside.elements.clear();
    if (areRows && types.isList(pattern)) {
        for (const Operand* row : elements.elements) {
            for (const Operand& element : row->writtenParts) {
                inside.elements.push_back(&element);
            }
        }
        inside.type = types.isList(elements.type) ? types.shape(elements.type).element : Type::nothing;
        return addElements(called, types.shape(pattern).element, inside, found);
    }
    inside.rule = BlankRule::fits;
    for (const Operand* element : elements.elements) {
        inside.value = element;
        inside.type = defaultType(*element);
        inside.span = element->span;
        if (!addBlankArguments(called, pattern, inside, found)) {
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
    if (pattern) {
        return addBlankArguments(called, *pattern, argument, found);
    }
    // A function value whose type is written, `g: f64 -> f64` passed on, says its blanks with the other arguments; one
    // without waits for them (settledByFunctions), and a misfit is told by functionsFine.
    const std::optional<Type> written = called.parameterSignatures[parameter];
    const program::TypeTable& types = context.program.types;
    if (!written || !context.holdsBlank(called, *written) || !typeOf(value) || !types.isFunction(value.type) ||
        types.shape(value.type).element == Type::nothing) {
        return true;
    }
    const program::BuiltType& wanted = types.shape(*written);
    const program::BuiltType& has = types.shape(types.shape(value.type).element);
    if (wanted.parts.size() != has.parts.size()) {
        return true;
    }
    BlankArgument part = argument;
    part.value = nullptr;
    part.rule = BlankRule::same;
    part.whole = false;
    // A part of another shape says nothing; functionsFine tells it.
    for (std::size_t index = 0; index <= wanted.parts.size(); ++index) {
        const bool isAnswer = index == wanted.parts.size();
        part.type = isAnswer ? has.element : has.parts[index];
        addBlankArguments(called, isAnswer ? wanted.element : wanted.parts[index], part, found);
    }
    return true;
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
        const Type asked = context.replaced(*pattern, Context::placeholdersOf(called), types);
        // `[[]]` for a `List[T]`: nothing says the `T` it may be.
        if (hasNoType(value) && context.holdsBlank(called, asked)) {
            continue;
        }
        if (!takes(called, index, value, asked)) {
            return UntakenArgument{.parameter = index, .value = &value};
        }
    }
    return std::nullopt;
}

bool BodyChecker::takesBlank(const BlankArgument& argument, Type type) const {
    if (!argument.elements.empty()) {
        return argument.type == type || std::ranges::all_of(argument.elements, [&](const Operand* element) {
                   return meets(*element, type, StructAs::itself);
               });
    }
    if (argument.rule == BlankRule::same) {
        return argument.type == type;
    }
    const Operand part = {.kind = OperandKind::value, .type = argument.type};
    const Operand& value = argument.value ? *argument.value : part;
    return argument.rule == BlankRule::fits ? fits(value, type) : meets(value, type, StructAs::itself);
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

std::optional<BodyChecker::UnsaidBlank> BodyChecker::unsaidBlank(const FunctionInfo& called,
                                                                 const OrderedArguments& arguments,
                                                                 const std::vector<Type>& types,
                                                                 const BlankArguments& found) {
    for (std::size_t blank = 0; blank < types.size(); ++blank) {
        const Type placeholder = called.blanks[blank].placeholder;
        if (!found[blank].empty() || types[blank] != placeholder) {
            continue;
        }
        std::size_t next = 0;
        for (std::size_t index = 0; index < arguments.given.size(); ++index) {
            if (!arguments.given[index]) {
                continue;
            }
            const Operand& value = arguments.values[next++];
            const std::optional<Type> pattern = called.parameterPatterns[index];
            if (pattern && context.replaced(*pattern, {placeholder}, {Type::boolean}) != *pattern) {
                return UnsaidBlank{.blank = blank, .value = &value};
            }
        }
    }
    return std::nullopt;
}

// A blank only an empty list stands for, `fill([])`, takes what the defaults left out say, as if the caller had written
// them (the user's rule, docs/design/functions.md).
void BodyChecker::settledByDefaults(const FunctionInfo& called, const OrderedArguments& arguments,
                                    std::vector<Type>& types, const BlankArguments& found,
                                    std::vector<base::Span>* settledAt) {
    const std::optional<UnsaidBlank> unsaid = unsaidBlank(called, arguments, types, found);
    if (!unsaid || called.defaultsAlone.empty()) {
        return;
    }
    // Reserved, as each blank argument points at its value.
    std::vector<Operand> defaults;
    defaults.reserve(arguments.given.size());
    BlankArguments said(called.blanks.size());
    for (std::size_t index = 0; index < arguments.given.size(); ++index) {
        if (!arguments.given[index] && called.defaultsAlone[index]) {
            defaults.push_back(
                {.kind = OperandKind::value, .span = unsaid->value->span, .type = *called.defaultsAlone[index]});
            addBlankArguments(called, index, defaults.back(), said);
        }
    }
    for (std::size_t blank = 0; blank < types.size(); ++blank) {
        if (types[blank] != called.blanks[blank].placeholder || !found[blank].empty() || said[blank].empty()) {
            continue;
        }
        if (const std::optional<Type> shared = sharedType(said[blank])) {
            types[blank] = *shared;
            if (settledAt) {
                (*settledAt)[blank] = unsaid->value->span;
            }
        }
    }
}

std::optional<BodyChecker::UnlistedArgument> BodyChecker::unlistedArgument(const FunctionInfo& called,
                                                                           const OrderedArguments& arguments,
                                                                           const std::vector<Type>& types) {
    if (called.builds) {
        // A field left out may be the list, `Queue(1 .. 2)` with `rest: List[T] = []`: told at the first one given.
        for (const std::optional<Type>& pattern : called.parameterPatterns) {
            std::optional<std::string> why =
                pattern ? context.whyUnlisted(context.replaced(*pattern, Context::placeholdersOf(called), types))
                        : std::nullopt;
            if (why) {
                return UnlistedArgument{.value = &arguments.values.front(), .why = std::move(*why)};
            }
        }
        return std::nullopt;
    }
    std::size_t next = 0;
    for (std::size_t index = 0; index < arguments.given.size(); ++index) {
        if (!arguments.given[index]) {
            continue;
        }
        const Operand& value = arguments.values[next++];
        const std::optional<Type> pattern = called.parameterPatterns[index];
        if (!pattern || !context.listsBlank(called, *pattern)) {
            continue;
        }
        if (std::optional<std::string> why =
                context.whyUnlisted(context.replaced(*pattern, Context::placeholdersOf(called), types))) {
            return UnlistedArgument{.value = &value, .why = std::move(*why)};
        }
    }
    return std::nullopt;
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
    if (!types || untakenAs(called, arguments, *types) || !settledByFunctions(called, arguments, *types).fits()) {
        return std::nullopt;
    }
    // What a struct's fields leave unsaid waits for the type it meets (buildKind).
    if (!called.builds) {
        settledByDefaults(called, arguments, *types, found);
        if (unsaidBlank(called, arguments, *types, found)) {
            return std::nullopt;
        }
    }
    if (unlistedArgument(called, arguments, *types)) {
        return std::nullopt;
    }
    return types;
}

/*
 * What a function given for `parameter`, written without a type, gives once called with the inputs its written type
 * asks for, each blank in them settled: nothing given as a `T` is nothing held. None while an input's blank isn't, or
 * when it can't take them; `fit` says when its body must be checked first, or what it gives can't be known.
 */
std::optional<Type> BodyChecker::givenWith(const FunctionInfo& called, std::size_t parameter, const Operand& value,
                                           const std::vector<Type>& types, Fit& fit) {
    const program::TypeTable& table = context.program.types;
    const Type signature =
        context.replaced(*called.parameterSignatures[parameter], Context::placeholdersOf(called), types);
    const std::vector<Type> inputs = table.shape(signature).parts;
    if (std::ranges::any_of(inputs, [&](Type input) { return context.holdsBlank(called, input); }) || !typeOf(value) ||
        !table.isFunction(value.type) || table.shape(value.type).element != Type::nothing) {
        return std::nullopt;
    }
    Given given;
    fit = calledWith(value, signature, given);
    if (!fit.fits()) {
        fit = fit.misfits.empty() ? fit : Fit{};
        return std::nullopt;
    }
    if (given.needs || !given.type) {
        fit = given.needs ? Fit{.needs = given.needs} : Fit{.unknown = given.unknown.value()};
        return std::nullopt;
    }
    const Type gives = *given.type == Type::nothing ? context.program.types.nothingValue() : *given.type;
    const bool isOne = table.shape(signature).givesSeveral && isOneThing({.kind = OperandKind::value, .type = gives});
    return isOne ? context.program.types.intern({.kind = program::BuiltKind::list, .element = gives}) : gives;
}

/*
 * The blanks only a function says (the user's choice P, docs/design/function-values.md): after the other arguments,
 * each function given without a type is called with its inputs once they are known, left to right, and what it gives
 * settles the blanks still open in its answer, `U` in `f: T -> U`; again while one settles more. A blank already
 * settled stays, the function's answer checked against it later (functionsFine). The cost grows with the call's
 * functions times its blanks.
 */
BodyChecker::Fit BodyChecker::settledByFunctions(const FunctionInfo& called, const OrderedArguments& arguments,
                                                 std::vector<Type>& types, std::vector<base::Span>* settledAt) {
    const std::vector<Type> placeholders = Context::placeholdersOf(called);
    for (bool settledMore = true; settledMore;) {
        settledMore = false;
        std::size_t next = 0;
        for (std::size_t index = 0; index < arguments.given.size(); ++index) {
            if (!arguments.given[index]) {
                continue;
            }
            const Operand& value = arguments.values[next++];
            const std::optional<Type> written = called.parameterSignatures[index];
            if (!written ||
                !context.holdsBlank(
                    called, context.program.types.shape(context.replaced(*written, placeholders, types)).element)) {
                continue;
            }
            Fit fit;
            const std::optional<Type> gives = givenWith(called, index, value, types, fit);
            if (fit.needs || fit.unknown) {
                return fit;
            }
            if (!gives) {
                continue;
            }
            std::vector<Type> found(types.size(), Type::nothing);
            context.matchBlanks(called, context.program.types.shape(*written).element, *gives, found);
            for (std::size_t blank = 0; blank < types.size(); ++blank) {
                if (types[blank] == placeholders[blank] && found[blank] != Type::nothing) {
                    types[blank] = found[blank];
                    settledMore = true;
                    if (settledAt) {
                        (*settledAt)[blank] = value.span;
                    }
                }
            }
        }
    }
    return {};
}

// Each function given takes what its written type asks, each blank settled; told if not, the first mistake's cause.
std::expected<void, ErrorCause> BodyChecker::functionsFine(const FunctionInfo& called,
                                                           const OrderedArguments& arguments,
                                                           const std::vector<Type>& types) {
    const std::vector<Type> placeholders = Context::placeholdersOf(called);
    std::optional<ErrorCause> broken;
    std::size_t next = 0;
    for (std::size_t index = 0; index < arguments.given.size(); ++index) {
        if (!arguments.given[index]) {
            continue;
        }
        const Operand& value = arguments.values[next++];
        const std::optional<Type> written = called.parameterSignatures[index];
        if (!written || !context.holdsBlank(called, *written)) {
            continue;
        }
        const Type signature = context.replaced(*written, placeholders, types);
        const std::vector<Type>& inputs = context.program.types.shape(signature).parts;
        const auto open = std::ranges::find_if(inputs, [&](Type input) { return context.holdsBlank(called, input); });
        if (open == inputs.end()) {
            if (const std::expected<void, ErrorCause> taken =
                    takenBySignature(value, signature, called, index, written);
                !taken) {
                broken = broken.value_or(taken.error());
            }
            continue;
        }
        // The blank whose placeholder, made another type, changes the input.
        const auto blank = std::ranges::find_if(called.blanks, [&](const Blank& candidate) {
            return context.replaced(*open, {candidate.placeholder}, {Type::boolean}) != *open;
        });
        const std::string_view blankName = context.names.text(blank->name);
        const diagnostics::Reported told = context.reportError(
            diagnostics::Kind::blankInputUnknown, value.span,
            std::format("`{}` needs to know what `{}` is, but nothing else in the call says",
                        context.textOf(value.span), blankName),
            {{.text = std::format(
                  R"(give an argument that says what `{}` is, or a function whose input has its type written, as in `double(x: f64) := 2 * x`)",
                  blankName)}});
        broken = broken.value_or(told);
    }
    if (broken) {
        return std::unexpected(*broken);
    }
    return {};
}

std::string BodyChecker::describeBlankArgument(const BlankArgument& argument) const {
    if (!argument.elements.empty()) {
        const bool areNumbers =
            std::ranges::all_of(argument.elements, [](const Operand* element) { return isConstant(*element); });
        return !areNumbers ? describe(argument.type) : program::isWhole(argument.type) ? "a whole number" : "a decimal";
    }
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
        // A stack given to itself, or one settled by an earlier line.
        for (const BlankArgument* each : {&other, &clashing}) {
            if (standInOf(each->type)) {
                return reportUnknownStruct(each->type, each->span);
            }
        }
        if (const std::optional<diagnostics::Reported> told = reportedBecame(other, clashing)) {
            return *told;
        }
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
            } else if (standIns.contains(*type) && !fitOf(*type, interface, value.span).fits()) {
                // Whether it meets the condition isn't known yet.
                broken = broken.value_or(reportUnknownStruct(*type, value.span));
            } else if (const std::expected<void, ErrorCause> taken = takenByInterface(value, interface); !taken) {
                broken = broken.value_or(taken.error());
            }
        }
    }
    if (broken) {
        return std::unexpected(*broken);
    }
    std::vector<Type> types = sharedTypes(found, &called).value();
    if (const std::optional<UntakenArgument> untaken = untakenAs(called, arguments, types)) {
        return std::unexpected(reportWrongArgument(called, untaken->parameter, *untaken->value,
                                                   *called.parameterPatterns[untaken->parameter]));
    }
    std::vector<base::Span> settledAt(types.size());
    const Fit settled = settledByFunctions(called, arguments, types, &settledAt);
    if (settled.unknown) {
        return std::unexpected(*settled.unknown);
    }
    if (settled.needs) {
        throw std::logic_error("a function given waiting on a body where none may wait");
    }
    if (!called.builds) {
        settledByDefaults(called, arguments, types, found, &settledAt);
    }
    const std::optional<UnsaidBlank> unsaid =
        called.builds ? std::nullopt : unsaidBlank(called, arguments, types, found);
    if (unsaid && unsaid->value->kind == OperandKind::writtenTuple) {
        return std::unexpected(reportUnsaidStruct(*unsaid->value));
    }
    if (unsaid) {
        return std::unexpected(
            context.reportError(diagnostics::Kind::listTypeUnknown, unsaid->value->span,
                                std::format("this list is empty, and nothing else in the call says what `{}` is",
                                            context.names.text(called.blanks[unsaid->blank].name)),
                                {{.text = "give the list a name and a type first, as in `xs: List[f64] = []`"}}));
    }
    if (const std::optional<UnlistedArgument> unlisted = unlistedArgument(called, arguments, types)) {
        return std::unexpected(
            context.reportError(diagnostics::Kind::notBuiltYet, unlisted->value->span, unlisted->why));
    }
    // A blank only a function settled meets its conditions where that function is given.
    for (std::size_t index = 0; index < called.blanks.size(); ++index) {
        if (!found[index].empty() || types[index] == called.blanks[index].placeholder) {
            continue;
        }
        const Operand value = {.kind = OperandKind::value, .span = settledAt[index], .type = types[index]};
        const std::vector<std::uint32_t>& interfaces = called.blanks[index].interfaces;
        // Nothing does nothing an interface asks, so the first is told, plainly.
        if (context.program.types.isNothing(types[index]) && !interfaces.empty()) {
            const diagnostics::Reported told = context.reportError(
                diagnostics::Kind::doesntImplement, value.span,
                std::format("`{}` gives nothing, so `{}` is nothing, which doesn't implement `{}`",
                            context.textOf(value.span), context.names.text(called.blanks[index].name),
                            context.names.text(context.interfaces[interfaces.front()].name)));
            broken = broken.value_or(told);
            continue;
        }
        for (const std::uint32_t interface : interfaces) {
            if (const std::expected<void, ErrorCause> taken = takenByInterface(value, interface); !taken) {
                broken = broken.value_or(taken.error());
            }
        }
    }
    if (broken) {
        return std::unexpected(*broken);
    }
    return functionsFine(called, arguments, types);
}

static Fit unsolvedBlanks() {
    return {.misfits = {{.asked = nullptr, .why = "its blanks can't be worked out from these"}}};
}

// The first blank whose type doesn't fit a condition; a fit when all do. One that may not be known yet goes first: it
// asks what blanksFine tells, in the same order, and stops where that does. Blanks the arguments can't work out are a
// misfit, which only blanksFine tells.
// `missed`, if given, names the blank, its type and the condition.
Fit BodyChecker::blanksFit(const FunctionInfo& called, const OrderedArguments& arguments,
                           std::optional<MissedCondition>* missed) {
    BlankArguments found;
    if (matchPatterns(called, arguments, found)) {
        return unsolvedBlanks();
    }
    FirstMisfit first;
    const auto conditionsWait = [&](std::size_t blank, Type type, base::Span at) {
        for (const std::uint32_t interface : called.blanks[blank].interfaces) {
            const bool fitted = first.fit.fits();
            if (first.mustWait(fitOf(type, interface, at))) {
                return true;
            }
            if (missed && fitted && !first.fit.fits()) {
                *missed = MissedCondition{.blank = blank, .type = type, .interface = interface};
            }
        }
        return false;
    };
    for (std::size_t index = 0; index < called.blanks.size(); ++index) {
        if (found[index].empty()) {
            continue;
        }
        const std::optional<Type> type = sharedType(found[index]);
        if (type ? conditionsWait(index, *type, found[index].front().span) : first.mustWait(unsolvedBlanks())) {
            return first.fit;
        }
    }
    if (!first.fit.fits()) {
        return first.fit;
    }
    std::vector<Type> types = sharedTypes(found, &called).value();
    std::vector<base::Span> settledAt(types.size());
    if (Fit fit = settledByFunctions(called, arguments, types, &settledAt); !fit.fits()) {
        return fit;
    }
    settledByDefaults(called, arguments, types, found, &settledAt);
    if (unsaidBlank(called, arguments, types, found) || unlistedArgument(called, arguments, types)) {
        return unsolvedBlanks();
    }
    for (std::size_t index = 0; index < called.blanks.size(); ++index) {
        const bool isSettledHere = found[index].empty() && types[index] != called.blanks[index].placeholder;
        if (isSettledHere && conditionsWait(index, types[index], settledAt[index])) {
            return first.fit;
        }
    }
    return first.fit.fits() ? functionsFit(called, arguments, types) : first.fit;
}

// The first function given that doesn't fit its written type, each blank settled: functionsFine's question, in silence.
Fit BodyChecker::functionsFit(const FunctionInfo& called, const OrderedArguments& arguments,
                              const std::vector<Type>& types) {
    FirstMisfit first;
    std::size_t next = 0;
    for (std::size_t index = 0; index < arguments.given.size(); ++index) {
        if (!arguments.given[index]) {
            continue;
        }
        const Operand& value = arguments.values[next++];
        const std::optional<Type> written = called.parameterSignatures[index];
        if (!written || !context.holdsBlank(called, *written)) {
            continue;
        }
        const Type signature = context.replaced(*written, Context::placeholdersOf(called), types);
        if (first.mustWait(context.holdsBlank(called, signature) ? unsolvedBlanks() : signatureFit(value, signature))) {
            break;
        }
    }
    return first.fit;
}

} // namespace check
