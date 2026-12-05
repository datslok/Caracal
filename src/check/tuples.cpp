#include "check/checker.h"
#include "check/suggest.h"

#include <algorithm>
#include <format>
#include <vector>

namespace check {

using program::Op;
using program::Type;

namespace {

// "`low` and `high`", "`a`, `b` and `c`": a tuple's part names, as a sentence lists them.
std::string listed(const std::vector<std::string_view>& names) {
    std::string text;
    for (std::size_t index = 0; index < names.size(); ++index) {
        const char* before = index == 0 ? "" : index + 1 == names.size() ? " and " : ", ";
        text += std::format("{}`{}`", before, names[index]);
    }
    return text;
}

} // namespace

// The parts on the stack down to the `(`, each a value; written numbers take their usual types, `(1, 2.5)` an i64
// and an f64. A part may be a tuple itself.
Operand BodyChecker::tuple(base::Span closeSpan) {
    std::vector<Operand> parts;
    while (operands.back().kind != OperandKind::parenStart) {
        parts.insert(parts.begin(), pop());
    }
    const base::Span span = joined(pop().span, closeSpan);
    const Operand broken = {.kind = OperandKind::error, .span = span};
    if (std::ranges::any_of(parts, [](const Operand& part) { return part.kind == OperandKind::type; })) {
        // `(i64, f64)` as a type is its own step (ROADMAP.md).
        context.report(diagnostics::Kind::notBuiltYet, span, "a tuple's type written out isn't built yet");
        return broken;
    }
    bool fine = true;
    for (const Operand& part : parts) {
        fine = part.kind != OperandKind::error && isValue(part) && fine;
    }
    std::vector<base::NameId> names;
    if (!fine || !tupleNames(parts, names)) {
        return broken;
    }
    program::BuiltType shape = {.kind = program::BuiltKind::tuple, .names = std::move(names)};
    std::vector<program::InstructionId> values;
    for (const Operand& part : parts) {
        shape.parts.push_back(defaultType(part));
        values.push_back(materialize(part, shape.parts.back()));
    }
    const auto firstPart = static_cast<std::uint32_t>(context.program.arguments.size());
    context.program.arguments.insert(context.program.arguments.end(), values.begin(), values.end());
    const Type type = context.program.types.intern(std::move(shape));
    return valueOperand(emit({.op = Op::makeTuple, .type = type, .first = firstPart}), type, span);
}

// Every part named or none (the user's rule); no name twice. A mix is told at its first unnamed part.
bool BodyChecker::tupleNames(const std::vector<Operand>& parts, std::vector<base::NameId>& names) {
    const auto unnamed = std::ranges::find_if(parts, [](const Operand& part) { return !part.partName.has_value(); });
    const bool anyNamed = std::ranges::any_of(parts, [](const Operand& part) { return part.partName.has_value(); });
    if (!anyNamed) {
        return true;
    }
    if (unnamed != parts.end()) {
        context.report(diagnostics::Kind::mixedPartNames, unnamed->span,
                       "name every part of a tuple or none: this part has no name");
        return false;
    }
    for (const Operand& part : parts) {
        if (std::ranges::find(names, *part.partName) != names.end()) {
            context.report(diagnostics::Kind::alreadyDefined, part.partNameSpan,
                           std::format("this tuple already has a part named `{}`", context.names.text(*part.partName)));
            return false;
        }
        names.push_back(*part.partName);
    }
    return true;
}

// `pair[1]`: the number written there, as every part's type is settled before the program runs (the user's rule).
Operand BodyChecker::partAt(const Operand& tuple, const std::vector<Operand>& inside, base::Span span) {
    const std::string_view written = context.textOf(tuple.span);
    const Operand broken = {.kind = OperandKind::error, .span = span};
    if (inside.size() == 1 && inside.front().kind == OperandKind::error) {
        return broken;
    }
    if (inside.size() != 1 || inside.front().kind != OperandKind::wholeNumber) {
        const base::Span at = inside.empty() ? span : joined(inside.front().span, inside.back().span);
        context.report(diagnostics::Kind::partNeedsNumber, at,
                       std::format("a tuple's part needs its number written here, like `{}[0]`", written));
        return broken;
    }
    const std::size_t count = context.program.types.shape(tuple.type).parts.size();
    const base::BigInteger& number = inside.front().whole;
    if (number < base::BigInteger(0) || number >= base::BigInteger(static_cast<std::int64_t>(count))) {
        const std::string between = count == 2 ? " and " : " to ";
        context.report(diagnostics::Kind::noSuchPart, span,
                       std::format("`{0}` has {1} parts, `{0}[0]`{2}`{0}[{3}]`", written, count, between, count - 1));
        return broken;
    }
    return readPart(tuple, static_cast<std::uint32_t>(number.lowBits()), span);
}

// `r.low`: the part of that name; a misspelt one gets the closest as a fix.
Operand BodyChecker::partNamed(std::uint32_t node, const Operand& tuple) {
    const base::Span nameSpan = context.nodeSpan(node);
    const base::Span span = joined(tuple.span, nameSpan);
    const Operand broken = {.kind = OperandKind::error, .span = span};
    if (tuple.kind == OperandKind::error || !isValue(tuple)) {
        return broken;
    }
    if (!context.program.types.isTuple(tuple.type)) {
        context.report(diagnostics::Kind::mismatchedTypes, tuple.span,
                       std::format("`.` reads a tuple's part, but this is {}", describeOperand(tuple)));
        return broken;
    }
    const std::string_view written = context.textOf(tuple.span);
    const std::vector<base::NameId>& names = context.program.types.shape(tuple.type).names;
    if (names.empty()) {
        context.report(diagnostics::Kind::noSuchPart, nameSpan,
                       std::format("`{0}`'s parts have no names; read one by its number, like `{0}[0]`", written));
        return broken;
    }
    const base::NameId wanted = context.nameAt(node);
    const auto found = std::ranges::find(names, wanted);
    if (found != names.end()) {
        return readPart(tuple, static_cast<std::uint32_t>(found - names.begin()), span);
    }
    std::vector<std::string_view> candidates;
    for (const base::NameId name : names) {
        candidates.push_back(context.names.text(name));
    }
    std::vector<diagnostics::Help> help;
    if (const std::optional<std::size_t> closest = closestName(context.names.text(wanted), candidates)) {
        help.push_back(
            {.text = std::format("did you mean `{}`?", candidates[*closest]),
             .fix = diagnostics::Fix{.edits = {{.span = nameSpan, .text = std::string(candidates[*closest])}}}});
    }
    context.report(
        diagnostics::Kind::noSuchPart, nameSpan,
        std::format("`{}` has no part `{}`; its parts are {}", written, context.names.text(wanted), listed(candidates)),
        std::move(help));
    return broken;
}

// A part's value; one of a variable's tuple also keeps where it is, so `r.low = 1.0` can write it back.
Operand BodyChecker::readPart(const Operand& tuple, std::uint32_t part, base::Span span) {
    const Type type = context.program.types.shape(tuple.type).parts[part];
    const program::InstructionId whole = materialize(tuple, tuple.type);
    Operand read =
        valueOperand(emit({.op = Op::tuplePart, .type = type, .first = whole.value, .second = part}), type, span);
    if (tuple.kind == OperandKind::local) {
        read.placeLocal = tuple.id;
        read.placePath = {part};
    } else if (tuple.placeLocal) {
        read.placeLocal = tuple.placeLocal;
        read.placePath = tuple.placePath;
        read.placePath.push_back(part);
    }
    return read;
}

// The variable's tuple with the part at `path` replaced by `value`: each tuple on the way read, then each rebuilt
// with its changed part, innermost first. LLVM makes it one store.
program::InstructionId BodyChecker::withPartChanged(std::uint32_t local, const std::vector<std::uint32_t>& path,
                                                    program::InstructionId value) {
    std::vector<program::InstructionId> tuples;
    std::vector<Type> types;
    Type type = body().locals[program::LocalId{.value = local}].type;
    program::InstructionId current = emit({.op = Op::readLocal, .type = type, .first = local});
    for (std::size_t depth = 0; depth < path.size(); ++depth) {
        tuples.push_back(current);
        types.push_back(type);
        type = context.program.types.shape(type).parts[path[depth]];
        if (depth + 1 < path.size()) {
            current = emit({.op = Op::tuplePart, .type = type, .first = current.value, .second = path[depth]});
        }
    }
    for (std::size_t depth = path.size(); depth-- > 0;) {
        value = emit({.op = Op::withPart,
                      .type = types[depth],
                      .first = tuples[depth].value,
                      .second = path[depth],
                      .third = value.value});
    }
    return value;
}

} // namespace check
