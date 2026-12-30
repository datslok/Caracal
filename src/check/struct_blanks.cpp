#include "check/checker.h"

#include <algorithm>
#include <format>
#include <vector>

// Structs with blanks, `Pair[T] := struct` (docs/design/structs.md). `Pair[f64]` is one kind of it: a type of its own,
// and a definition as any struct's, its `T`s made f64 (docs/architecture/struct-blanks.md).

namespace check {

using program::Type;

// The definition a struct's value is built and read by: its own, or its kind's.
std::uint32_t Context::structDefinition(Type type) const {
    const auto kind = kinds.find(type);
    return kind == kinds.end() ? program.types.shape(type).definition : kind->second;
}

// `Pair[f64]`, made the first time it is asked for, so the cost grows with the kinds a program uses. One named before
// every struct's fields are read waits for them.
Type Context::kindOf(std::uint32_t definition, std::vector<Type> blankTypes) {
    const FunctionInfo& origin = functions[definition];
    const Type type = program.types.intern({.kind = program::BuiltKind::structure,
                                            .structName = origin.name,
                                            .definition = definition,
                                            .blankTypes = std::move(blankTypes)});
    const auto [kind, isNew] = kinds.try_emplace(type, static_cast<std::uint32_t>(functions.size()));
    if (!isNew) {
        return type;
    }
    functions.push_back({.builds = type,
                         .oneKindOf = definition,
                         .nodes = origin.nodes,
                         .name = origin.name,
                         .nameSpan = origin.nameSpan,
                         .returnWritten = true,
                         .writtenReturnType = type,
                         .bound = true});
    if (fieldsRead) {
        giveFields(type);
    } else {
        waitingKinds.push_back(type);
    }
    return type;
}

// The struct's fields, each blank made what this kind holds. Ends, as no struct holds itself.
void Context::giveFields(Type kind) {
    const program::BuiltType shape = program.types.shape(kind);
    const FunctionInfo& origin = functions[shape.definition];
    const std::vector<Type> blanks = placeholdersOf(origin);
    std::vector<Type> fields = program.types.shape(*origin.builds).parts;
    for (Type& field : fields) {
        field = replaced(field, blanks, shape.blankTypes);
    }
    FunctionInfo& info = functions[kinds.at(kind)];
    info.parameterNames = origin.parameterNames;
    info.parameterSpans = origin.parameterSpans;
    info.parameterTokens = origin.parameterTokens;
    info.parameterMuts = origin.parameterMuts;
    info.parameterKeeps = origin.parameterKeeps;
    info.parameterTypes.assign(fields.begin(), fields.end());
    info.parameterInterfaces = origin.parameterInterfaces;
    info.parameterSignatures = origin.parameterSignatures;
    info.parameterPatterns.assign(fields.size(), std::nullopt);
    info.defaults = origin.defaults;
    info.brokenDefaults = origin.brokenDefaults;
    info.parameterClashes = origin.parameterClashes;
    info.brokenSignature = origin.brokenSignature;
    info.methods = origin.methods;
    info.lends = origin.lends;
    info.checks = origin.checks;
    program.types.setFields(kind, std::move(fields), origin.parameterNames);
}

Type Context::unsaidType(base::NameId name) {
    if (!unsaid) {
        unsaid = newPlaceholder(name);
    }
    return *unsaid;
}

// A struct one of whose blanks nothing says yet; such a one goes in no tuple and is no other's blank, as it is no
// value.
bool Context::holdsUnsaid(Type type) const {
    return unsaid && program.types.isStruct(type) &&
           std::ranges::contains(program.types.shape(type).blankTypes, *unsaid);
}

// Once every struct's fields are read and none holds itself.
void Context::giveWaitingFields() {
    fieldsRead = true;
    for (const Type kind : waitingKinds) {
        giveFields(kind);
    }
    waitingKinds.clear();
    for (const auto& [kind, span] : kindsWrittenEarly) {
        tellIfUnlisted(kind, span);
    }
    kindsWrittenEarly.clear();
}

// `Stack[Interval[i64]]`, whose list can't hold its elements yet.
std::optional<diagnostics::Reported> Context::tellIfUnlisted(Type kind, base::Span span) {
    const std::optional<std::string> why = whyUnlisted(kind);
    return why ? std::optional(reportError(diagnostics::Kind::notBuiltYet, span, *why)) : std::nullopt;
}

// `Pair[f64]`, or `Entry[f64, f64]`: a kind as an example.
std::string Context::exampleKind(std::uint32_t definition) const {
    std::string types = "f64";
    for (std::size_t blank = 1; blank < functions[definition].blanks.size(); ++blank) {
        types += ", f64";
    }
    return std::format("{}[{}]", names.text(functions[definition].name), types);
}

// The kind a `[ ]` after the struct's name writes, a part with no type already told. Whether its types fit the struct's
// conditions is checked last (checkWrittenConditions).
TypeRead Context::writtenKind(std::uint32_t definition, base::Span nameSpan, const std::vector<LabelPart>& parts) {
    const FunctionInfo& origin = functions[definition];
    const std::size_t count = origin.blanks.size();
    if (parts.size() != count) {
        if (origin.brokenSignature) {
            return std::unexpected(*origin.brokenSignature);
        }
        return std::unexpected(reportError(
            diagnostics::Kind::notAType, parts.size() > count ? parts[count].span : nameSpan,
            std::format("`{}` takes {}, as in `{}`", names.text(origin.name),
                        count == 1 ? "one type" : std::format("{} types", count), exampleKind(definition))));
    }
    std::vector<Type> types;
    for (const LabelPart& part : parts) {
        if (!part.type) {
            return std::unexpected(part.brokenBy.value());
        }
        types.push_back(*part.type);
    }
    for (std::size_t blank = 0; blank < count; ++blank) {
        for (const std::uint32_t interface : origin.blanks[blank].interfaces) {
            const base::Span span = parts[blank].span;
            // Of a line checked for several types, what it is where it is written comes last.
            writtenConditions.insert_or_assign({span.start.value, interface},
                                               WrittenCondition{.type = types[blank], .span = span});
        }
    }
    const Type kind = kindOf(definition, std::move(types));
    if (!fieldsRead) {
        kindsWrittenEarly.emplace_back(kind, parts.front().span);
        return kind;
    }
    if (const std::optional<diagnostics::Reported> told = tellIfUnlisted(kind, parts.front().span)) {
        return std::unexpected(*told);
    }
    return kind;
}

// `Pair` where only a whole type goes; a struct whose first line was told broken is passed on in silence.
ErrorCause Context::reportBareStruct(std::uint32_t definition, base::Span span) {
    const FunctionInfo& origin = functions[definition];
    if (origin.brokenSignature) {
        return *origin.brokenSignature;
    }
    return reportError(diagnostics::Kind::notAType, span,
                       std::format("`{}` needs the type{} it holds, as in `{}`", names.text(origin.name),
                                   origin.blanks.size() == 1 ? "" : "s", exampleKind(definition)));
}

// `Vec2[f64]`, or `i64[f64]`.
diagnostics::Reported Context::reportNoBlank(base::Span nameSpan) {
    return reportError(diagnostics::Kind::notAType, nameSpan,
                       std::format("`{}` has no blank, so no type goes in `[ ]` after it", textOf(nameSpan)));
}

// Whether a type written in a struct's blank fits its condition, told if not; or a body to check first.
std::optional<std::uint32_t> BodyChecker::checkWrittenCondition(std::uint32_t interface,
                                                                const WrittenCondition& written) {
    if (const Fit fit = fitOf(written.type, interface, written.span); fit.needs) {
        return fit.needs;
    }
    const std::expected<void, ErrorCause> taken =
        takenByInterface({.kind = OperandKind::value, .span = written.span, .type = written.type}, interface);
    const std::pair<std::uint32_t, std::uint32_t> place = {written.span.start.value, interface};
    const auto owed = context.writtenConditionMessages.find(place);
    if (owed == context.writtenConditionMessages.end()) {
        if (!taken && std::holds_alternative<diagnostics::Reported>(taken.error())) {
            context.writtenConditionMessages.emplace(
                place, OwedMessage{.promise = std::nullopt, .receipt = std::get<diagnostics::Reported>(taken.error())});
        }
        return std::nullopt;
    }
    // A call met this kind first and took a promise: covered by the message told here, or else a compiler bug.
    if (taken || !std::holds_alternative<diagnostics::Reported>(taken.error())) {
        throw std::logic_error("a written kind's condition promised a message it didn't tell");
    }
    context.collector.drop(owed->second.promise.value(), std::get<diagnostics::Reported>(taken.error()));
    owed->second.promise.reset();
    return std::nullopt;
}

// A kind written where its blanks' conditions misfit, met by a call before that place is checked: the receipt of the
// message told there, promised until then. Found among the places written, on a mistake's path only.
diagnostics::Reported Context::writtenConditionReceipt(Type type, std::uint32_t interface) {
    const auto written = std::ranges::find_if(writtenConditions, [&](const auto& entry) {
        return entry.first.second == interface && entry.second.type == type;
    });
    if (written == writtenConditions.end()) {
        throw std::logic_error("a kind misfitting its condition, written nowhere");
    }
    if (const auto found = writtenConditionMessages.find(written->first); found != writtenConditionMessages.end()) {
        return found->second.receipt;
    }
    const diagnostics::Held held = collector.hold();
    writtenConditionMessages.emplace(written->first, OwedMessage{.promise = held.promise, .receipt = held.receipt});
    return held.receipt;
}

// `Pair(1, 2.5)`, its arguments fine: the kind they say it is, or, where they could be another's, waiting for the one
// it meets.
Operand BodyChecker::buildKind(const Operand& callee, const OrderedArguments& arguments,
                               const std::vector<Operand>& written, base::Span callSpan) {
    const FunctionInfo& origin = context.functions[callee.id];
    bool waits = false;
    std::size_t next = 0;
    for (std::size_t field = 0; field < arguments.given.size(); ++field) {
        if (arguments.given[field]) {
            const Operand& value = arguments.values[next++];
            waits = waits || (origin.parameterPatterns[field] && mayBeOtherKind(value));
        }
    }
    const std::vector<Type> given = solvedBlanks(origin, arguments).value();
    const std::vector<Type> blanks = blanksFromDefaults(origin, arguments, given, callSpan);
    // A `T` only defaults hold is theirs as if written here, so it waits for the kind it meets, as `Pair(1, 2)` does.
    waits = waits || blanks != given;
    const Type kind = context.kindOf(callee.id, blanks);
    // `Stack()` holds nothing to say its `T`, so it can only wait.
    const bool isUnsaid = context.holdsUnsaid(kind);
    const bool leavesDefaultOut = std::ranges::contains(arguments.given, false);
    if (!isUnsaid && (!waits || (leavesDefaultOut && uncalledBody))) {
        return callFunction({.kind = OperandKind::function, .span = callee.span, .id = context.structDefinition(kind)},
                            written, callSpan);
    }
    Operand made = {.kind = OperandKind::writtenTuple,
                    .span = callSpan,
                    .type = kind,
                    .given = leavesDefaultOut ? arguments.given : std::vector<bool>{}};
    for (const Operand& field : arguments.values) {
        // A variable is read now, where it is written, as in a tuple.
        made.writtenParts.push_back(readNow(field, MovedInto::structure, std::string(context.names.text(origin.name))));
    }
    return made;
}

/*
 * Each blank no given field holds, `Lone()`'s `T`, made what the left-out defaults' own types share: `x: T = 1` an i64
 * (docs/design/functions.md). One that only empty lists hold, `Stack()`'s, nothing says yet (`Context::unsaid`).
 */
std::vector<Type> BodyChecker::blanksFromDefaults(const FunctionInfo& origin, const OrderedArguments& arguments,
                                                  std::vector<Type> blanks, base::Span callSpan) {
    BlankArguments fromGiven;
    matchPatterns(origin, arguments, fromGiven);
    // Reserved, as each blank argument points at its value.
    std::vector<Operand> defaults;
    defaults.reserve(arguments.given.size());
    BlankArguments found(origin.blanks.size());
    for (std::size_t field = 0; field < arguments.given.size(); ++field) {
        if (!arguments.given[field] && origin.defaultsAlone.at(field)) {
            defaults.push_back({.kind = OperandKind::value, .span = callSpan, .type = *origin.defaultsAlone[field]});
            addBlankArguments(origin, field, defaults.back(), found);
        }
    }
    for (std::size_t index = 0; index < blanks.size(); ++index) {
        // A placeholder from a given field is a `T` where the struct is built: checked where written, not left out.
        if (!fromGiven[index].empty()) {
            continue;
        }
        if (found[index].empty()) {
            blanks[index] = context.unsaidType(origin.blanks[index].name);
            continue;
        }
        const std::optional<Type> shared = sharedType(found[index]);
        if (!shared) {
            // A broken default's calls stop before here (callFunction).
            throw std::logic_error("a struct's blank held only by left-out defaults has no type");
        }
        blanks[index] = *shared;
    }
    return blanks;
}

// Whether a field's value could also be a kind's it isn't alone: a written number, or a whole number, which may become
// a decimal, also in a tuple.
bool BodyChecker::mayBeOtherKind(const Operand& field) const {
    return isWritten(field) || program::isWhole(field.type) || context.program.types.isTuple(field.type);
}

// An empty list, or an empty struct such as `Stack()`: a value only where a type is expected, which it then takes.
bool BodyChecker::hasNoType(const Operand& operand) const {
    return isEmptyList(operand) || (operand.kind == OperandKind::writtenTuple && context.holdsUnsaid(operand.type));
}

// `Stack()`, or a list holding one.
bool BodyChecker::holdsEmptyStruct(const Operand& operand) const {
    if (operand.kind == OperandKind::writtenTuple) {
        return hasNoType(operand);
    }
    return operand.kind == OperandKind::writtenList &&
           std::ranges::any_of(operand.writtenParts, [&](const Operand& part) { return holdsEmptyStruct(part); });
}

// Whether it has no type alone, and may take this one: a list's for `[]`, a struct's for `Stack()`. Not a `T`, which
// takes its type from what it is given.
bool BodyChecker::mayBecome(const Operand& operand, Type type) const {
    const program::TypeTable& types = context.program.types;
    return hasNoType(operand) &&
           (isEmptyList(operand) ? types.isList(type) : types.isStruct(type) && !context.isPlaceholder(type));
}

// The types a written tuple's or struct's parts take once it is made `type`; none if it can't be that.
std::optional<std::vector<Type>> BodyChecker::partTypesAs(const Operand& written, Type type) const {
    const program::TypeTable& types = context.program.types;
    const bool isTuple = types.isTuple(written.type);
    if (isTuple ? !types.isTuple(type) : !types.isStruct(type)) {
        return std::nullopt;
    }
    const program::BuiltType& own = types.shape(written.type);
    const program::BuiltType& shape = types.shape(type);
    if (isTuple) {
        const bool clash = !own.names.empty() && !shape.names.empty() && own.names != shape.names;
        return clash || own.parts.size() != shape.parts.size() ? std::nullopt : std::optional(shape.parts);
    }
    if (own.definition != shape.definition) {
        return std::nullopt;
    }
    std::vector<Type> parts;
    for (std::size_t field = 0; field < shape.parts.size(); ++field) {
        if (written.given.empty() || written.given[field]) {
            parts.push_back(shape.parts[field]);
        }
    }
    return parts;
}

// A written struct leaving a default out, built as this kind: its fields given by name, as one in the middle may be
// left out.
program::InstructionId BodyChecker::buildWritten(const Operand& written, Type type) {
    const std::uint32_t definition = context.structDefinition(type);
    std::vector<Operand> fields = written.writtenParts;
    std::size_t next = 0;
    for (std::size_t field = 0; field < written.given.size(); ++field) {
        if (written.given[field]) {
            fields[next++].argumentName = context.functions[definition].parameterNames[field];
        }
    }
    const Operand callee = {.kind = OperandKind::function, .span = written.span, .id = definition};
    return {.value = callFunction(callee, fields, written.span).id};
}

// Two written structs as one, to find the kind they share: the fields of both, `given` saying for each in turn which.
std::optional<Operand> BodyChecker::joinedStructs(const Operand& left, const Operand& right) {
    const std::uint32_t definition = context.program.types.shape(left.type).definition;
    if (!context.program.types.isStruct(right.type) ||
        context.program.types.shape(right.type).definition != definition) {
        return std::nullopt;
    }
    const FunctionInfo& origin = context.functions[definition];
    const std::size_t count = origin.parameterNames.size();
    Operand both = {.kind = OperandKind::writtenTuple, .span = left.span};
    for (const Operand* side : {&left, &right}) {
        const std::vector<bool> given = side->given.empty() ? std::vector<bool>(count, true) : side->given;
        both.given.insert(both.given.end(), given.begin(), given.end());
        both.writtenParts.insert(both.writtenParts.end(), side->writtenParts.begin(), side->writtenParts.end());
    }
    BlankArguments fields(origin.blanks.size());
    std::size_t next = 0;
    for (std::size_t place = 0; place < both.given.size(); ++place) {
        if (!both.given[place]) {
            continue;
        }
        const Operand& value = both.writtenParts[next++];
        if (!addBlankArguments(origin, place % count, value, fields)) {
            return std::nullopt;
        }
    }
    std::optional<std::vector<Type>> types = sharedTypes(fields);
    if (!types) {
        return std::nullopt;
    }
    both.type = context.kindOf(definition, std::move(*types));
    return both;
}

// One side of `==` or `<`: a struct written in place is made the other side's kind, if it can be, and a choice of
// written numbers its type, if that holds them.
Operand BodyChecker::metBy(const Operand& side, const Operand& other) {
    if (side.kind == OperandKind::writtenChoice) {
        const std::optional<Type> met = typeOf(other);
        return met && holdsChoice(*met, side) ? valueOperand(materialize(side, *met), *met, side.span) : side;
    }
    const bool isWrittenStruct = side.kind == OperandKind::writtenTuple && context.program.types.isStruct(side.type);
    if (!isWrittenStruct || !typeOf(other) || side.type == other.type || !meets(side, other.type, StructAs::itself)) {
        return side;
    }
    return valueOperand(widened(side, other.type, side.span), other.type, side.span);
}

} // namespace check
