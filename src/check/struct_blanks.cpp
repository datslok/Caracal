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
    std::vector<Type> blanks;
    for (const Blank& blank : origin.blanks) {
        blanks.push_back(blank.placeholder);
    }
    std::vector<Type> fields = program.types.shape(*origin.builds).parts;
    for (Type& field : fields) {
        field = replaced(field, blanks, shape.blankTypes);
    }
    FunctionInfo& info = functions[kinds.at(kind)];
    info.parameterNames = origin.parameterNames;
    info.parameterSpans = origin.parameterSpans;
    info.parameterTokens = origin.parameterTokens;
    info.parameterMuts = origin.parameterMuts;
    info.parameterTypes.assign(fields.begin(), fields.end());
    info.parameterInterfaces = origin.parameterInterfaces;
    info.parameterSignatures = origin.parameterSignatures;
    info.parameterBlanks.assign(fields.size(), std::nullopt);
    info.defaults = origin.defaults;
    info.brokenDefaults = origin.brokenDefaults;
    info.signatureBroken = origin.signatureBroken;
    program.types.setFields(kind, std::move(fields), origin.parameterNames);
}

// Once every struct's fields are read and none holds itself.
void Context::giveWaitingFields() {
    fieldsRead = true;
    for (const Type kind : waitingKinds) {
        giveFields(kind);
    }
    waitingKinds.clear();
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
std::optional<Type> Context::writtenKind(std::uint32_t definition, base::Span nameSpan,
                                         const std::vector<LabelPart>& parts) {
    const FunctionInfo& origin = functions[definition];
    const std::size_t count = origin.blanks.size();
    if (parts.size() != count) {
        if (!origin.signatureBroken) {
            report(diagnostics::Kind::notAType, parts.size() > count ? parts[count].span : nameSpan,
                   std::format("`{}` takes {}, as in `{}`", names.text(origin.name),
                               count == 1 ? "one type" : std::format("{} types", count), exampleKind(definition)));
        }
        return std::nullopt;
    }
    std::vector<Type> types;
    for (const LabelPart& part : parts) {
        if (!part.type) {
            return std::nullopt;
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
    return kindOf(definition, std::move(types));
}

// `Pair` where only a whole type goes.
void Context::reportBareStruct(std::uint32_t definition, base::Span span) {
    const FunctionInfo& origin = functions[definition];
    if (origin.signatureBroken) {
        return;
    }
    report(diagnostics::Kind::notAType, span,
           std::format("`{}` needs the type{} it holds, as in `{}`", names.text(origin.name),
                       origin.blanks.size() == 1 ? "" : "s", exampleKind(definition)));
}

// `Vec2[f64]`, or `i64[f64]`.
void Context::reportNoBlank(base::Span nameSpan) {
    report(diagnostics::Kind::notAType, nameSpan,
           std::format("`{}` has no blank, so no type goes in `[ ]` after it", textOf(nameSpan)));
}

// Whether a type written in a struct's blank fits its condition, told if not; or a body to check first.
std::optional<std::uint32_t> BodyChecker::checkWrittenCondition(std::uint32_t interface,
                                                                const WrittenCondition& written) {
    if (const Fit fit = fitOf(written.type, interface, written.span); fit.needs) {
        return fit.needs;
    }
    takenByInterface({.kind = OperandKind::value, .span = written.span, .type = written.type}, interface);
    return std::nullopt;
}

// `Pair(1, 2.5)`, its arguments fine: built as the kind they say it is.
Operand BodyChecker::buildKind(const Operand& callee, const OrderedArguments& arguments,
                               const std::vector<Operand>& written, base::Span callSpan) {
    const FunctionInfo& origin = context.functions[callee.id];
    std::vector<Type> types;
    for (std::size_t blank = 0; blank < origin.blanks.size(); ++blank) {
        types.push_back(sharedType(origin, argumentsOf(origin, arguments, blank)).value());
    }
    const std::uint32_t kind = context.structDefinition(context.kindOf(callee.id, std::move(types)));
    return callFunction({.kind = OperandKind::function, .span = callee.span, .id = kind}, written, callSpan);
}

} // namespace check
