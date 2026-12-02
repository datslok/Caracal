#include "check/checker.h"

#include "check/suggest.h"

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

void Context::report(diagnostics::Kind kind, base::Span span, std::string message,
                     std::vector<diagnostics::Help> help) {
    collector.report({.kind = kind, .span = span, .message = std::move(message), .help = std::move(help)});
}

void Context::reportUnknown(base::NameId name, base::Span span) {
    std::vector<std::string_view> candidates;
    std::vector<std::string> where;
    for (const BuiltIn& builtIn : builtIns()) {
        if (builtIn.kind != BindingKind::typeNotBuilt) {
            candidates.push_back(builtIn.text);
            where.emplace_back("It's built in");
        }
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
    case program::Type::i64:
        return "an i64";
    case program::Type::f64:
        return "an f64";
    case program::Type::boolean:
        return "true or false";
    }
    return "?";
}

std::vector<BuiltIn> builtIns() {
    return {
        {.text = "print", .kind = BindingKind::print},
        {.text = "inf", .kind = BindingKind::infinity},
        {.text = "nan", .kind = BindingKind::notANumber},
        {.text = "i64", .kind = BindingKind::type, .type = program::Type::i64},
        {.text = "f64", .kind = BindingKind::type, .type = program::Type::f64},
        {.text = "i8", .kind = BindingKind::typeNotBuilt},
        {.text = "i16", .kind = BindingKind::typeNotBuilt},
        {.text = "i32", .kind = BindingKind::typeNotBuilt},
        {.text = "u8", .kind = BindingKind::typeNotBuilt},
        {.text = "u16", .kind = BindingKind::typeNotBuilt},
        {.text = "u32", .kind = BindingKind::typeNotBuilt},
        {.text = "u64", .kind = BindingKind::typeNotBuilt},
        {.text = "f32", .kind = BindingKind::typeNotBuilt},
    };
}

} // namespace check
