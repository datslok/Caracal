#include "check/checker.h"

#include "check/suggest.h"

#include <algorithm>
#include <format>

namespace check {

base::Span Context::spanOf(lex::TokenIndex token) const {
    return {.start = files.position(tokens.file, tokens.tokens[token].offset()), .length = tokens.lengths[token]};
}

std::uint32_t Context::lineOf(base::Position position) const {
    return files.locate(position).line;
}

std::string_view Context::textOf(base::Span span) const {
    const source::Location location = files.locate(span.start);
    const base::Position fileStart = files.position(location.file, 0);
    return files.text(location.file).substr(span.start.value - fileStart.value, span.length);
}

// Found among the definition's own copies, so the search grows with how many types it is called with, not with the
// program.
std::uint32_t Context::copyFor(std::uint32_t definition, const std::vector<program::Type>& parameterTypes) {
    FunctionInfo& info = functions[definition];
    for (const std::uint32_t id : info.copies) {
        if (copies[id].parameterTypes == parameterTypes) {
            return id;
        }
    }
    const bool namedByTypes = std::ranges::any_of(
        info.parameterTypes, [](const std::optional<program::Type>& type) { return !type.has_value(); });
    const program::FunctionId function =
        program.functions.push({.name = info.name, .at = info.nameSpan.start, .namedByTypes = namedByTypes});
    const auto id = static_cast<std::uint32_t>(copies.size());
    copies.push_back({.definition = definition,
                      .function = function,
                      .parameterTypes = parameterTypes,
                      .returnType = info.writtenReturnType});
    info.copies.push_back(id);
    return id;
}

void Context::report(diagnostics::Kind kind, base::Span span, std::string message,
                     std::vector<diagnostics::Help> help) {
    collector.report({.kind = kind, .span = span, .message = std::move(message), .help = std::move(help)});
}

void Context::reportUnknown(base::NameId name, base::Span span) {
    std::vector<std::string_view> candidates;
    std::vector<std::string> where;
    for (const BuiltIn& builtIn : builtIns()) {
        candidates.push_back(builtIn.text);
        where.emplace_back("It's built in");
    }
    for (const base::NameId inReach : scopes.namesInReach()) {
        const Binding& binding = scopes.find(inReach);
        if (!binding.builtIn) {
            candidates.push_back(names.text(inReach));
            where.push_back(std::format("It's defined on line {}", lineOf(binding.definedAt)));
        }
    }
    std::vector<diagnostics::Help> help;
    if (const std::optional<std::size_t> closest = closestName(names.text(name), candidates)) {
        const std::string_view candidate = candidates[*closest];
        help.push_back({.text = std::format("did you mean `{}`? {}", candidate, where[*closest]),
                        .fix = diagnostics::Fix{.edits = {{.span = span, .text = std::string(candidate)}}}});
    }
    report(diagnostics::Kind::unknownName, span, std::format("`{}` isn't defined", names.text(name)), std::move(help));
}

base::Span joined(base::Span first, base::Span last) {
    return {.start = first.start, .length = last.start.value + last.length - first.start.value};
}

std::string describe(program::Type type) {
    switch (type) {
    case program::Type::nothing:
        return "nothing";
    case program::Type::boolean:
        return "true or false";
    default:
        break;
    }
    // "a u8" but "an i8" and "an f32": the article goes by the sound of the first letter.
    const std::string_view name = program::nameOf(type);
    return std::string(name.front() == 'u' ? "a " : "an ") + std::string(name);
}

std::vector<BuiltIn> builtIns() {
    std::vector<BuiltIn> words = {
        {.text = "print", .kind = BindingKind::print},
        {.text = "inf", .kind = BindingKind::infinity},
        {.text = "nan", .kind = BindingKind::notANumber},
    };
    for (auto type = static_cast<std::uint32_t>(program::Type::i8);
         type <= static_cast<std::uint32_t>(program::Type::f64); ++type) {
        words.push_back(
            {.text = program::nameOf(static_cast<program::Type>(type)), .kind = BindingKind::type, .id = type});
    }
    words.push_back(
        {.text = "Interval", .kind = BindingKind::box, .id = static_cast<std::uint32_t>(program::BuiltKind::interval)});
    words.push_back(
        {.text = "Range", .kind = BindingKind::box, .id = static_cast<std::uint32_t>(program::BuiltKind::range)});
    return words;
}

namespace {

// "an interval's ends", "a range's points": what a box's label gives the type of.
std::string_view partsOf(program::BuiltKind kind) {
    return kind == program::BuiltKind::interval ? "an interval's ends" : "a range's points";
}

} // namespace

std::optional<program::Type> Context::boxType(program::BuiltKind kind, base::Span labelSpan,
                                              const std::vector<LabelPart>& parts) {
    const std::string_view label = textOf(labelSpan);
    const std::string example =
        std::format("as in `{}[{}]`", label, kind == program::BuiltKind::interval ? "f64" : "i64");
    if (parts.size() > 1) {
        report(diagnostics::Kind::notAType, parts[1].span, std::format("`{}` takes one type, {}", label, example));
        return std::nullopt;
    }
    const LabelPart& part = parts.front();
    if (part.broken) {
        return std::nullopt;
    }
    if (!part.type) {
        report(diagnostics::Kind::notAType, part.span, "a box's label is a type, " + example);
        return std::nullopt;
    }
    if (!program::isNumber(*part.type)) {
        report(diagnostics::Kind::notAType, part.span,
               std::format("{} are numbers, so its label is a number type", partsOf(kind)));
        return std::nullopt;
    }
    return program.types.intern({.kind = kind, .element = *part.type});
}

void Context::reportBareBox(program::BuiltKind kind, base::Span span) {
    const std::string_view label = textOf(span);
    const std::string_view what = kind == program::BuiltKind::interval ? "its ends" : "its points";
    report(diagnostics::Kind::notAType, span,
           std::format("`{}` needs the type of {}, as in `{}[{}]`", label, what, label,
                       kind == program::BuiltKind::interval ? "f64" : "i64"));
}

} // namespace check
