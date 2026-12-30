#include "check/checker.h"
#include "check/suggest.h"

#include <algorithm>
#include <format>
#include <string_view>
#include <vector>

namespace check {

using program::Op;
using program::Type;

// The parts on the stack down to the `(`: values make a tuple, types a tuple's type, `(low: f64, high: f64)`. A part
// may be a tuple itself.
Operand BodyChecker::tuple(base::Span closeSpan) {
    std::vector<Operand> parts;
    while (operands.back().kind != OperandKind::parenStart) {
        parts.insert(parts.begin(), asValue(pop()));
    }
    const base::Span span = joined(pop().span, closeSpan);
    const OperandKind first = parts.front().kind;
    if (first == OperandKind::type || first == OperandKind::box || first == OperandKind::structWithBlanks) {
        return tupleType(parts, span);
    }
    // Each part is checked, so each mistake is told; the first one's cause is the tuple's.
    std::optional<ErrorCause> broken;
    for (Operand& part : parts) {
        if (part.kind == OperandKind::error) {
            broken = broken.value_or(causeOf(part));
        } else if (const std::expected<void, ErrorCause> value = isValue(part); !value) {
            broken = broken.value_or(value.error());
        } else if (const std::optional<ErrorCause> told = mayOwn(part, "", std::nullopt)) {
            broken = broken.value_or(*told);
        }
    }
    if (broken) {
        return Operand::broken(*broken, span);
    }
    std::vector<base::NameId> names;
    if (const std::optional<diagnostics::Reported> clash = context.partNamesBroken(partNames(parts), false, names)) {
        return Operand::broken(*clash, span);
    }
    program::BuiltType shape = {.kind = program::BuiltKind::tuple, .names = std::move(names)};
    for (const Operand& part : parts) {
        shape.parts.push_back(defaultType(part));
    }
    const Type type = context.program.types.intern(std::move(shape));
    const bool written = std::ranges::any_of(parts, isWritten);
    if (!written) {
        return valueOperand(makeTuple(parts, type), type, span);
    }
    // Made when it meets a type; a variable's value is read now, where it is written, as in `a, b = b, 0`.
    Operand tuple = {.kind = OperandKind::writtenTuple, .span = span, .type = type};
    for (const Operand& part : parts) {
        tuple.writtenParts.push_back(readNow(part, MovedInto::writtenTuple));
    }
    return tuple;
}

// A variable's value read where it is written, or moved out of it there if it holds a list; anything else as it is.
Operand BodyChecker::readNow(const Operand& part, MovedInto into, const std::string& to) {
    if (isWritten(part) || (part.kind != OperandKind::local && !holdsList(part))) {
        return part;
    }
    return valueOperand(own(part, part.type, into, to), part.type, part.span);
}

// The tuple of `type` from its parts, each taking the type's part in its place.
program::InstructionId BodyChecker::makeTuple(const std::vector<Operand>& parts, Type type) {
    const std::vector<Type> partTypes = context.program.types.shape(type).parts;
    const bool isStruct = context.program.types.isStruct(type);
    const std::string name(isStruct ? context.names.text(context.program.types.shape(type).structName) : "");
    std::vector<program::InstructionId> values;
    for (std::size_t part = 0; part < parts.size(); ++part) {
        values.push_back(
            own(parts[part], partTypes[part], isStruct ? MovedInto::structure : MovedInto::writtenTuple, name));
    }
    return makeTupleOf(values, type);
}

program::InstructionId BodyChecker::makeTupleOf(const std::vector<program::InstructionId>& values, Type type) {
    const auto firstPart = static_cast<std::uint32_t>(context.program.arguments.size());
    context.program.arguments.insert(context.program.arguments.end(), values.begin(), values.end());
    return emit({.op = Op::makeTuple, .type = type, .first = firstPart});
}

// `(low: f64, high: f64)` or `(f64, f64)`: a tuple's type, each part a type.
Operand BodyChecker::tupleType(const std::vector<Operand>& parts, base::Span span) {
    program::BuiltType shape = {.kind = program::BuiltKind::tuple};
    std::optional<ErrorCause> broken;
    for (const Operand& part : parts) {
        const Operand annotated = annotation(part);
        if (annotated.kind == OperandKind::error) {
            broken = broken.value_or(causeOf(annotated));
        }
        shape.parts.push_back(annotated.type);
    }
    if (broken) {
        return Operand::broken(*broken, span);
    }
    if (const std::optional<diagnostics::Reported> clash =
            context.partNamesBroken(partNames(parts), true, shape.names)) {
        return Operand::broken(*clash, span);
    }
    return {.kind = OperandKind::type, .span = span, .type = context.program.types.intern(std::move(shape))};
}

std::vector<PartName> BodyChecker::partNames(const std::vector<Operand>& parts) {
    std::vector<PartName> names;
    for (const Operand& part : parts) {
        names.push_back(
            {.name = part.partName, .nameSpan = part.partNameSpan, .span = part.span, .typed = part.partTyped});
    }
    return names;
}

// Every part named or none (the user's rule); no name twice; `:=` names a value's part, `:` a type's. A mix is told
// at its first unnamed part. The receipt of the mistake told, none when the names are fine.
std::optional<diagnostics::Reported> Context::partNamesBroken(const std::vector<PartName>& parts, bool inType,
                                                              std::vector<base::NameId>& found) {
    const auto unnamed = std::ranges::find_if(parts, [](const PartName& part) { return !part.name.has_value(); });
    const bool anyNamed = std::ranges::any_of(parts, [](const PartName& part) { return part.name.has_value(); });
    if (!anyNamed) {
        return std::nullopt;
    }
    if (unnamed != parts.end()) {
        return reportError(diagnostics::Kind::mixedPartNames, unnamed->span,
                           "name every part of a tuple or none: this part has no name");
    }
    for (const PartName& part : parts) {
        const std::string_view name = names.text(*part.name);
        if (part.typed != inType) {
            return reportError(diagnostics::Kind::partNameSign, part.nameSpan,
                               inType
                                   ? std::format("a type's part takes its name with `:`, as in `{}: f64`", name)
                                   : std::format("a value's part takes its name with `:=`, as in `{} := 2.0`", name));
        }
        if (std::ranges::find(found, *part.name) != found.end()) {
            return reportError(diagnostics::Kind::alreadyDefined, part.nameSpan,
                               std::format("this tuple already has a part named `{}`", name));
        }
        found.push_back(*part.name);
    }
    return std::nullopt;
}

// Whether a value of `from` fits `to` with no change to its parts: the same parts, and names the same or missing on
// either side, nested tuples too (the user's rules, docs/design/tuples.md).
bool Context::fitsExceptNames(Type from, Type to) const {
    if (from == to) {
        return true;
    }
    if (program.types.isFunction(from) && program.types.isFunction(to)) {
        return isSameFunction(program.types.shape(from), program.types.shape(to));
    }
    if (!program.types.isTuple(from) || !program.types.isTuple(to)) {
        return false;
    }
    const program::BuiltType& fromShape = program.types.shape(from);
    const program::BuiltType& toShape = program.types.shape(to);
    if (fromShape.parts.size() != toShape.parts.size()) {
        return false;
    }
    if (!fromShape.names.empty() && !toShape.names.empty() && fromShape.names != toShape.names) {
        return false;
    }
    for (std::size_t part = 0; part < fromShape.parts.size(); ++part) {
        if (!fitsExceptNames(fromShape.parts[part], toShape.parts[part])) {
            return false;
        }
    }
    return true;
}

// Whether a value of `from` becomes one of `to` with only whole numbers made decimals and, if they may, structs made
// tuples, in tuples part by part.
bool Context::widens(Type from, Type to, StructAs structs) const {
    if (fitsExceptNames(from, to) || (program::isWhole(from) && program::isDecimal(to))) {
        return true;
    }
    if (const std::optional<std::vector<std::uint32_t>> fields = fieldsAsTuple(from, to)) {
        const std::vector<Type>& fieldTypes = program.types.shape(from).parts;
        return structs == StructAs::tuple &&
               std::ranges::equal(*fields, program.types.shape(to).parts, [&](std::uint32_t field, Type toPart) {
                   return widens(fieldTypes[field], toPart, structs);
               });
    }
    return program.types.isTuple(from) && program.types.isTuple(to) && !namesClash(from, to) &&
           std::ranges::equal(program.types.shape(from).parts, program.types.shape(to).parts,
                              [&](Type part, Type toPart) { return widens(part, toPart, structs); });
}

// The struct's field of each part's name, in the tuple's order; none unless they are exactly its fields. Never one
// holding a list, which would be copied in silence.
std::optional<std::vector<std::uint32_t>> Context::fieldsAsTuple(Type from, Type to) const {
    if (!program.types.isStruct(from) || isPlaceholder(from) || !program.types.isTuple(to)) {
        return std::nullopt;
    }
    const std::vector<base::NameId>& fields = program.types.shape(from).names;
    const std::vector<base::NameId>& parts = program.types.shape(to).names;
    if (fields.size() != parts.size() || program.types.holdsList(from)) {
        return std::nullopt;
    }
    std::vector<std::uint32_t> found;
    for (const base::NameId part : parts) {
        const auto field = std::ranges::find(fields, part);
        if (field == fields.end()) {
            return std::nullopt;
        }
        found.push_back(static_cast<std::uint32_t>(field - fields.begin()));
    }
    return found;
}

std::optional<NamesClash> Context::namesClash(Type left, Type right) const {
    if (!program.types.isTuple(left) || !program.types.isTuple(right)) {
        return std::nullopt;
    }
    const program::BuiltType& leftShape = program.types.shape(left);
    const program::BuiltType& rightShape = program.types.shape(right);
    if (leftShape.parts.size() != rightShape.parts.size()) {
        return std::nullopt;
    }
    if (!leftShape.names.empty() && !rightShape.names.empty() && leftShape.names != rightShape.names) {
        return NamesClash{.left = leftShape.names, .right = rightShape.names};
    }
    for (std::size_t part = 0; part < leftShape.parts.size(); ++part) {
        if (std::optional<NamesClash> inside = namesClash(leftShape.parts[part], rightShape.parts[part])) {
            inside->path.insert(inside->path.begin(), static_cast<std::uint32_t>(part));
            return inside;
        }
    }
    return std::nullopt;
}

Type Context::joinNames(Type base, Type from) {
    if (!program.types.isTuple(base) || !program.types.isTuple(from)) {
        return base;
    }
    // A copy: interning may move the shapes.
    program::BuiltType shape = program.types.shape(base);
    const program::BuiltType fromShape = program.types.shape(from);
    if (shape.parts.size() != fromShape.parts.size()) {
        return base;
    }
    if (shape.names.empty()) {
        shape.names = fromShape.names;
    }
    for (std::size_t part = 0; part < shape.parts.size(); ++part) {
        shape.parts[part] = joinNames(shape.parts[part], fromShape.parts[part]);
    }
    return program.types.intern(std::move(shape));
}

/*
 * "`x` and `y` are swapped" when two names trade places; otherwise each side's names, `left` and `right` saying
 * whose, as written: "`moved` has parts `a` and `b`; `point` has `x` and `y`". A clash inside a part names it,
 * `moved[0]`.
 */
std::string Context::clashMessage(const NamesClash& clash, base::Span left, base::Span right) const {
    std::vector<std::size_t> moved;
    for (std::size_t part = 0; part < clash.left.size(); ++part) {
        if (clash.left[part] != clash.right[part]) {
            moved.push_back(part);
        }
    }
    if (moved.size() == 2 && clash.left[moved[0]] == clash.right[moved[1]] &&
        clash.left[moved[1]] == clash.right[moved[0]]) {
        return std::format("`{}` and `{}` are swapped", names.text(clash.left[moved[0]]),
                           names.text(clash.left[moved[1]]));
    }
    const auto whose = [&](base::Span span) {
        std::string text(textOf(span));
        for (const std::uint32_t part : clash.path) {
            text += std::format("[{}]", part);
        }
        return text;
    };
    const auto listedNames = [&](const std::vector<base::NameId>& list) {
        std::vector<std::string_view> texts;
        for (const base::NameId name : list) {
            texts.push_back(names.text(name));
        }
        return listed(texts);
    };
    return std::format("`{}` has parts {}; `{}` has {}", whose(left), listedNames(clash.left), whose(right),
                       listedNames(clash.right));
}

diagnostics::Reported BodyChecker::reportMisfit(const Operand& value, Type type, base::Span target,
                                                std::string otherwise) {
    if (value.clashes) {
        return reportElementMisfit(value, type);
    }
    if (const std::optional<NamesClash> clash = context.namesClash(type, value.type)) {
        return context.reportError(diagnostics::Kind::partNamesDiffer, value.span,
                                   context.clashMessage(*clash, target, value.span));
    }
    return context.reportError(diagnostics::Kind::mismatchedTypes, value.span, std::move(otherwise));
}

// Brackets round what an operator or a space splits, as `s + s.values()` would ask only the last `s`.
std::string readyForMethod(std::string_view written) {
    int depth = 0;
    for (const char character : written) {
        if (character == '(' || character == '[') {
            ++depth;
        } else if (character == ')' || character == ']') {
            --depth;
        } else if (depth == 0 && std::string_view(" +-*/^%").contains(character)) {
            return std::format("({})", written);
        }
    }
    return std::string(written);
}

// The help that compares two tuples by `.values()`, on the side with no part of that name. None for the same names in
// another order, likely a slip the help would hide (the user's choice, docs/design/tuples.md).
static std::vector<diagnostics::Help> compareValuesHelp(const Context& context, const NamesClash& clash,
                                                        base::Span opSpan, const Operand& left, const Operand& right) {
    if (std::ranges::is_permutation(clash.left, clash.right)) {
        return {};
    }
    const auto hidesMethod = [&](const Operand& side) {
        return std::ranges::any_of(context.program.types.shape(side.type).names,
                                   [&](base::NameId name) { return context.names.text(name) == "values"; });
    };
    if (hidesMethod(left) && hidesMethod(right)) {
        return {};
    }
    std::string leftText(context.textOf(left.span));
    std::string rightText(context.textOf(right.span));
    std::string& changed = hidesMethod(right) ? leftText : rightText;
    changed = readyForMethod(changed) + ".values()";
    return {{.text = std::format("to compare the values alone, write `{} {} {}`", leftText, context.textOf(opSpan),
                                 rightText)}};
}

// A part that has no order whatever it is compared with, as true, told by its name; none for two that only don't go
// together, told as they are alone.
std::optional<ErrorCause> BodyChecker::refuseUnordered(lex::TokenKind op, const Operand& left, const Operand& right) {
    const std::optional<UnorderedPart> found = unorderedPart(op, left.type, right.type);
    if (!found) {
        return std::nullopt;
    }
    for (const auto& [side, type] : {std::pair(&left, found->left), std::pair(&right, found->right)}) {
        if (context.program.types.isTuple(type) || !neverOrdered(type)) {
            continue;
        }
        // As far in as the tuple is written, the part itself is shown.
        const Operand* shown = side;
        auto next = found->path.begin();
        for (; next != found->path.end() && shown->kind == OperandKind::writtenTuple; ++next) {
            shown = &shown->writtenParts[*next];
        }
        std::string part = "this";
        if (next != found->path.end()) {
            part = readyForMethod(context.textOf(shown->span));
            for (; next != found->path.end(); ++next) {
                part += std::format("[{}]", *next);
            }
            part = std::format("`{}`", part);
        }
        return context.reportError(
            diagnostics::Kind::mismatchedTypes, shown->span,
            std::format("`{}` takes numbers, but {} is {}", lex::spelling(op), part, describe(type)));
    }
    return std::nullopt;
}

/*
 * Part by part, each pair compared as they would be alone, numbers by true value (the user's rule). `==` and the four
 * of order ask every pair, stopping at the first that fails, as `and` would; `!=` stops at the first that differs, as
 * `or` would.
 */
Operand BodyChecker::tupleComparison(lex::TokenKind op, base::Span opSpan, const Operand& left, const Operand& right,
                                     std::optional<program::InstructionId> chainSoFar) {
    const base::Span span = joined(left.span, right.span);
    const bool isOrder = !isEquality(op);
    const bool bothTuples = typeOf(left) && typeOf(right) && context.program.types.isTuple(left.type) &&
                            context.program.types.isTuple(right.type);
    if (bothTuples) {
        if (const std::optional<NamesClash> clash = context.namesClash(left.type, right.type)) {
            std::vector<diagnostics::Help> help;
            const bool valuesCompare =
                isOrder ? !unorderedPart(op, left.type, right.type)
                        : comparesEqual(context.withoutNames(left.type), context.withoutNames(right.type));
            if (valuesCompare) {
                help = compareValuesHelp(context, *clash, opSpan, left, right);
            }
            return Operand::broken(context.reportError(diagnostics::Kind::partNamesDiffer, opSpan,
                                                       context.clashMessage(*clash, left.span, right.span),
                                                       std::move(help)),
                                   span);
        }
    }
    const std::size_t count = bothTuples ? context.program.types.shape(left.type).parts.size() : 0;
    if (!bothTuples || context.program.types.shape(right.type).parts.size() != count) {
        return Operand::broken(context.reportError(diagnostics::Kind::mismatchedTypes, opSpan,
                                                   std::format("`{}` can't mix {} and {}", context.textOf(opSpan),
                                                               describeOperand(left), describeOperand(right))),
                               span);
    }
    if (const std::optional<ErrorCause> told = isOrder ? refuseUnordered(op, left, right) : std::nullopt) {
        return Operand::broken(*told, span);
    }
    if (isOrder && lengthsLookedAt == 0) {
        if (const std::optional<ErrorCause> told =
                refuseUnmatched(opSpan, &left, sideName(left, "left"), &right, sideName(right, "right"))) {
            return Operand::broken(*told, span);
        }
    }
    return partsComparison(op, opSpan, left, right, chainSoFar);
}

// A written number, or a written list of nothing else, however deep.
bool BodyChecker::isAllNumbers(const Operand& operand) {
    return isConstant(operand) ||
           (operand.kind == OperandKind::writtenList && std::ranges::all_of(operand.writtenParts, isAllNumbers));
}

// A list moved out of a variable for a tuple that is never made whole: kept in a nameless variable, which frees it.
Operand BodyChecker::held(const Operand& part) {
    const Op made = body().instructions[program::InstructionId{.value = part.id}].op;
    if (made != Op::takeLocal && made != Op::takePlace) {
        return part;
    }
    const program::LocalId local = addLocal({}, part.type, LocalRole::variable);
    emit({.op = Op::writeLocal, .first = local.value, .second = part.id});
    return valueOperand(emit({.op = Op::readLocal, .type = part.type, .first = local.value}), part.type, part.span);
}

/*
 * One side of `==`, its parts worked out once, before any pair is compared. A written tuple's numbers stay written, and
 * a list of only those, so each meets the other side's part as it would alone (docs/design/tuples.md): beside an f32's
 * 0.1, `(0.1, 1)` holds that 0.1, not an f64's.
 */
Operand BodyChecker::besideParts(const Operand& side, const Operand& other) {
    if (side.kind != OperandKind::writtenTuple || !context.program.types.isTuple(side.type)) {
        const Type type = comparedListType(side, other.type);
        return valueOperand(materialize(side, type), type, side.span);
    }
    // A pair of another shape is told when it is compared.
    const program::BuiltType otherShape =
        context.program.types.isTuple(other.type) ? context.program.types.shape(other.type) : program::BuiltType{};
    if (otherShape.parts.size() != side.writtenParts.size()) {
        return side;
    }
    Operand worked = side;
    for (std::size_t part = 0; part < worked.writtenParts.size(); ++part) {
        Operand& own = worked.writtenParts[part];
        if (isAllNumbers(own)) {
            continue;
        }
        const bool otherWritten = other.kind == OperandKind::writtenTuple;
        const Operand beside = otherWritten ? other.writtenParts[part]
                                            : Operand{.kind = OperandKind::value, .type = otherShape.parts[part]};
        own = isWritten(own) ? besideParts(metBy(own, beside), beside) : held(own);
    }
    return worked;
}

// Two tuples with as many parts each, by any of the six, or two values of one struct, by `==` or `!=`.
// By the four of order every length in them is looked at first, then `chainSoFar` asked, as in listComparison.
Operand BodyChecker::partsComparison(lex::TokenKind op, base::Span opSpan, const Operand& left, const Operand& right,
                                     std::optional<program::InstructionId> chainSoFar) {
    const base::Span span = joined(left.span, right.span);
    const std::size_t count = context.program.types.shape(left.type).parts.size();
    Operand leftSide = besideParts(left, right);
    Operand rightSide = besideParts(right, leftSide);
    // A chain's next side meets the written lists as written, not as made for this one.
    const Operand chainSide = rightSide;
    if (!isEquality(op) && lengthsLookedAt == 0 && hasLengths(left.type) && !unorderedPart(op, left.type, right.type)) {
        checkLengths(opSpan, leftSide, sideName(left, "left"), rightSide, sideName(right, "right"));
    }
    if (chainSoFar) {
        emit({.op = Op::andStart, .first = chainSoFar->value});
    }
    const auto partOf = [&](const Operand& side, std::uint32_t part) {
        if (side.kind == OperandKind::writtenTuple) {
            return side.writtenParts[part];
        }
        const Type type = context.program.types.shape(side.type).parts[part];
        return valueOperand(emit({.op = Op::tuplePart, .type = type, .first = side.id, .second = part}), type,
                            side.span);
    };
    // Each pair after the first is reached only if the answer isn't settled yet: one start per pair but the last,
    // closed innermost first.
    std::vector<program::InstructionId> answers;
    std::optional<ErrorCause> broken;
    for (std::uint32_t part = 0; part < count; ++part) {
        if (part > 0) {
            emit({.op = op == lex::TokenKind::notEqual ? Op::orStart : Op::andStart, .first = answers.back().value});
        }
        // After one mistake the other pairs are left out, as they would mostly tell it again.
        std::uint32_t answer = 0;
        if (!broken) {
            ++lengthsLookedAt;
            const Operand compared = comparison(op, opSpan, partOf(leftSide, part), partOf(rightSide, part));
            --lengthsLookedAt;
            if (compared.kind == OperandKind::value) {
                answer = compared.id;
            } else {
                broken = causeOf(compared);
            }
        }
        answers.push_back({.value = answer});
    }
    program::InstructionId answer = answers.back();
    for (std::size_t start = count - 1; start > 0; --start) {
        answer = emit({.op = Op::shortCircuitEnd, .type = Type::boolean, .first = answer.value});
    }
    if (chainSoFar) {
        answer = emit({.op = Op::shortCircuitEnd, .type = Type::boolean, .first = answer.value});
    }
    if (broken) {
        return Operand::broken(*broken, span);
    }
    Operand result = valueOperand(answer, Type::boolean, span);
    result.chains = true;
    result.chainRight = rightSide.id;
    result.chainType = right.type;
    result.chainKind = rightSide.kind;
    result.chainSpan = right.span;
    // A list may move before the chain reads it again, so it goes on from the side itself.
    const bool goesOnWhole = rightSide.kind != OperandKind::writtenTuple && holdsList(right);
    result.chainParts =
        goesOnWhole ? std::vector{right.kind == OperandKind::writtenTuple ? chainSide : right} : chainSide.writtenParts;
    return result;
}

// `pair[1]`: the number written there, as every part's type is settled before the program runs (the user's rule).
Operand BodyChecker::partAt(const Operand& tuple, const std::vector<Operand>& inside, base::Span span) {
    const std::string_view written = context.textOf(tuple.span);
    if (inside.size() == 1 && inside.front().kind == OperandKind::error) {
        return Operand::broken(causeOf(inside.front()), span);
    }
    if (inside.size() != 1 || inside.front().kind != OperandKind::wholeNumber) {
        const base::Span at = inside.empty() ? span : joined(inside.front().span, inside.back().span);
        return Operand::broken(
            context.reportError(diagnostics::Kind::partNeedsNumber, at,
                                std::format("a tuple's part needs its number written here, like `{}[0]`", written)),
            span);
    }
    const std::size_t count = context.program.types.shape(tuple.type).parts.size();
    const base::BigInteger& number = inside.front().whole;
    if (number < base::BigInteger(0) || number >= base::BigInteger(static_cast<std::int64_t>(count))) {
        const std::string between = count == 2 ? " and " : " to ";
        return Operand::broken(context.reportError(diagnostics::Kind::noSuchPart, span,
                                                   std::format("`{0}` has {1} parts, `{0}[0]`{2}`{0}[{3}]`", written,
                                                               count, between, count - 1)),
                               span);
    }
    return readPart(tuple, static_cast<std::uint32_t>(number.lowBits()), span);
}

// `r.low`: the part of that name, or a struct's field; a misspelt one gets the closest as a fix.
Operand BodyChecker::partNamed(std::uint32_t node, const Operand& tuple) {
    const base::Span nameSpan = context.nodeSpan(node);
    const base::Span span = joined(tuple.span, nameSpan);
    if (const std::expected<void, ErrorCause> value = isValue(tuple); !value) {
        return Operand::broken(value.error(), span);
    }
    const bool isStruct = typeOf(tuple) && context.program.types.isStruct(tuple.type);
    if (isStruct || (typeOf(tuple) && context.program.types.isList(tuple.type))) {
        Operand named = isStruct ? fieldNamed(node, tuple, span) : listMethodNamed(node, tuple, span);
        if (named.kind == OperandKind::error) {
            // What a call of it would have changed (unknownCallBroken).
            named.writtenParts = {tuple};
        }
        return named;
    }
    if (!context.program.types.isTuple(tuple.type)) {
        if (const std::optional<Operand> copying = copyNamed(node, tuple)) {
            return *copying;
        }
        if (const std::optional<Operand> end = endNamed(node, tuple, span)) {
            return *end;
        }
        return Operand::broken(
            context.reportError(
                diagnostics::Kind::mismatchedTypes, tuple.span,
                std::format("`.` reads a struct's field or a tuple's part, but this is {}", describeOperand(tuple))),
            span);
    }
    const std::string_view written = context.textOf(tuple.span);
    const std::vector<base::NameId>& names = context.program.types.shape(tuple.type).names;
    if (!std::ranges::contains(names, context.nameAt(node))) {
        if (const std::optional<Operand> copying = copyNamed(node, tuple)) {
            return *copying;
        }
        if (const std::optional<Operand> values = valuesNamed(node, tuple)) {
            return *values;
        }
    }
    if (names.empty()) {
        return Operand::broken(
            context.reportError(
                diagnostics::Kind::noSuchPart, nameSpan,
                std::format("`{0}`'s parts have no names; read one by its number, like `{0}[0]`", written)),
            span);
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
    return Operand::broken(context.reportError(diagnostics::Kind::noSuchPart, nameSpan,
                                               std::format("`{}` has no part `{}`; its parts are {}", written,
                                                           context.names.text(wanted), listed(candidates)),
                                               std::move(help)),
                           span);
}

/*
 * A part's value. One of a variable's is read where it lies, `b.position.x` as one step to `x`: the read of
 * `b.position` just before it is taken back, so a read's cost never grows with what holds the part. It keeps where it
 * is, so `r.low = 1.0` can write there.
 */
Operand BodyChecker::readPart(const Operand& tuple, std::uint32_t part, base::Span span) {
    const Type type = context.program.types.shape(tuple.type).parts[part];
    if (tuple.kind == OperandKind::writtenTuple && isReadyInParts(tuple)) {
        // Still as written, `(40, 200)[0]` as 40, so it meets a type as it would alone (docs/design/syntax.md).
        Operand read = tuple.writtenParts[part];
        read.span = span;
        read.constName = tuple.constName;
        read.partName = std::nullopt;
        read.partTyped = false;
        read.inConstTuple = false;
        return read;
    }
    if (tuple.kind != OperandKind::local && !tuple.placeLocal) {
        const program::InstructionId whole = materialize(tuple, tuple.type);
        Operand read =
            valueOperand(emit({.op = Op::tuplePart, .type = type, .first = whole.value, .second = part}), type, span);
        noteChangedElement(read);
        noteElementNamed(read);
        read.constName = tuple.constName;
        return read;
    }
    std::vector<std::uint32_t> path = tuple.placePath;
    if (tuple.placeLocal && tuple.id + 1 == body().instructions.size()) {
        body().instructions.truncate(tuple.id);
    }
    path.push_back(part);
    notePartNamed(tuple, path, span);
    Operand read = readPlaceAt({.local = tuple.placeLocal.value_or(tuple.id), .path = std::move(path)}, type, span);
    read.byLook = tuple.byLook;
    return read;
}

// Whether each part of a written tuple is there without making the tuple: numbers and values already worked out. A list
// needs it made, to be freed with it, and an `if`'s pick to have its sides settled.
bool BodyChecker::isReadyInParts(const Operand& operand) const {
    if (operand.kind == OperandKind::writtenTuple) {
        return context.program.types.isTuple(operand.type) &&
               std::ranges::all_of(operand.writtenParts, [&](const Operand& part) { return isReadyInParts(part); });
    }
    return isConstant(operand) ||
           (operand.kind == OperandKind::value && !context.program.types.holdsList(operand.type));
}

// The part at that place, read there, keeping where it is.
Operand BodyChecker::readPlaceAt(Place place, Type type, base::Span span) {
    Operand read = valueOperand(
        emit({.op = Op::readPlace, .type = type, .first = place.local, .second = addPath(place.path)}), type, span);
    read.placeLocal = place.local;
    read.placePath = std::move(place.path);
    return read;
}

std::span<const std::uint32_t> BodyChecker::pathAt(std::uint32_t start) const {
    return std::span(context.program.paths).subspan(start + 1, context.program.paths[start]);
}

// The path's place in Program::paths.
std::uint32_t BodyChecker::addPath(const std::vector<std::uint32_t>& path) {
    std::vector<std::uint32_t>& paths = context.program.paths;
    const auto place = static_cast<std::uint32_t>(paths.size());
    paths.push_back(static_cast<std::uint32_t>(path.size()));
    paths.insert(paths.end(), path.begin(), path.end());
    return place;
}

} // namespace check
