#include "check/checker.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <utility>

// `<`, `<=`, `>` and `>=` look at every length before any element is compared: of the lists themselves, of every row
// inside them, and of the lists inside tuples (the user's rules, docs/design/comparisons.md, "Every part").

namespace check {

using program::Op;
using program::Type;

// "2 elements", "1 element".
static std::string elementCount(std::int64_t count) {
    return std::format("{} element{}", count, count == 1 ? "" : "s");
}

static std::string nothingToCompare(std::string_view emptySides, std::string_view op) {
    return std::format("{} empty, so `{}` has nothing to compare", emptySides, op);
}

static std::string step(std::size_t number) {
    return std::format("[{}]", number);
}

// `xs[1]`, or "`[1]` of the list on the left" where the whole is too long to show.
std::string SideName::whole() const {
    if (path.empty()) {
        return written.empty() ? place : std::format("`{}`", written);
    }
    return beforeStep() + afterStep();
}

std::string SideName::beforeStep() const {
    return "`" + readyForMethod(written) + path;
}

std::string SideName::afterStep() const {
    return written.empty() ? "` of " + place : "`";
}

// A side as written, or by where it stands if that is long or runs over lines.
SideName BodyChecker::sideName(const Operand& side, std::string_view place) const {
    const std::string_view written = context.textOf(side.span);
    const bool isShort = !written.contains('\n') && written.size() <= longestWritten;
    const std::string_view kind = context.program.types.isTuple(side.type) ? "tuple" : "list";
    return {.written = isShort ? std::string(written) : "", .place = std::format("the {} on the {}", kind, place)};
}

// The name of the part or element at `position`: as written there if it is, else by its number.
SideName BodyChecker::insideName(const SideName& name, const Operand* side, std::size_t position) const {
    if (side != nullptr && position < side->writtenParts.size()) {
        SideName inside = sideName(side->writtenParts[position], "");
        if (!inside.written.empty()) {
            inside.place = name.place;
            return inside;
        }
    }
    SideName inside = name;
    inside.path += step(position);
    return inside;
}

// Whether `<` looks at a length in a value of it: a list's, or one in a tuple. A struct is compared by its own `<`,
// whatever lists it holds.
bool BodyChecker::hasLengths(Type type) const {
    const program::TypeTable& types = context.program.types;
    return types.isList(type) || (types.isTuple(type) && std::ranges::any_of(types.shape(type).parts, [&](Type part) {
                                      return hasLengths(part);
                                  }));
}

// Lengths the line writes that would stop the program each time it ran: told while compiling (the user's rule). A side
// is null where the other's part has none written beside it.
std::optional<ErrorCause> BodyChecker::refuseUnmatched(base::Span opSpan, const Operand* left, const SideName& leftName,
                                                       const Operand* right, const SideName& rightName) {
    const std::array sides = {left, right};
    const std::array names = {&leftName, &rightName};
    std::array<std::optional<std::int64_t>, 2> lengths;
    std::size_t inside = 0;
    for (std::size_t side = 0; side < sides.size(); ++side) {
        if (sides[side] == nullptr) {
            continue;
        }
        const Operand& value = *sides[side];
        // A written struct's fields are its own `<`'s to compare.
        const bool isTuple = value.kind == OperandKind::writtenTuple && context.program.types.isTuple(value.type);
        lengths[side] = isTuple ? std::nullopt : writtenLength(value);
        if (lengths[side] == 0) {
            return context.reportError(diagnostics::Kind::nothingToCompare, opSpan,
                                       nothingToCompare(names[side]->whole() + " is", context.textOf(opSpan)),
                                       {{.text = "to ask whether a list is empty, write `xs.len() == 0`"}});
        }
        if (isTuple || value.kind == OperandKind::writtenList) {
            inside = std::max(inside, value.writtenParts.size());
        }
    }
    if (lengths[0] && lengths[1] && lengths[0] != lengths[1]) {
        return context.reportError(diagnostics::Kind::lengthsDiffer, opSpan,
                                   std::format("{} has {}, but {} has {}", leftName.whole(), elementCount(*lengths[0]),
                                               rightName.whole(), *lengths[1]));
    }
    const auto writtenAt = [&](const Operand* side, std::size_t position) {
        return side != nullptr && position < side->writtenParts.size() ? &side->writtenParts[position] : nullptr;
    };
    for (std::size_t position = 0; position < inside; ++position) {
        if (const std::optional<ErrorCause> told =
                refuseUnmatched(opSpan, writtenAt(left, position), insideName(leftName, left, position),
                                writtenAt(right, position), insideName(rightName, right, position))) {
            return told;
        }
    }
    return std::nullopt;
}

// The program stops unless every two lists that meet are as long and hold something. The sides are worked out; a list
// still written in one is made here, and stays made there, so it is made once.
void BodyChecker::checkLengths(base::Span opSpan, Operand& left, const SideName& leftName, Operand& right,
                               const SideName& rightName) {
    const program::TypeTable& types = context.program.types;
    if (types.isTuple(left.type)) {
        const auto partOf = [&](const Operand& side, std::uint32_t part) {
            const Type type = context.program.types.shape(side.type).parts[part];
            return valueOperand(emit({.op = Op::tuplePart, .type = type, .first = side.id, .second = part}), type,
                                side.span);
        };
        for (std::uint32_t part = 0; part < types.shape(left.type).parts.size(); ++part) {
            if (!hasLengths(types.shape(left.type).parts[part])) {
                continue;
            }
            const bool leftWritten = left.kind == OperandKind::writtenTuple;
            const bool rightWritten = right.kind == OperandKind::writtenTuple;
            Operand leftPart = leftWritten ? left.writtenParts[part] : partOf(left, part);
            Operand rightPart = rightWritten ? right.writtenParts[part] : partOf(right, part);
            checkLengths(opSpan, leftPart, insideName(leftName, &left, part), rightPart,
                         insideName(rightName, &right, part));
            if (leftWritten) {
                left.writtenParts[part] = std::move(leftPart);
            }
            if (rightWritten) {
                right.writtenParts[part] = std::move(rightPart);
            }
        }
        return;
    }
    const Type leftType = comparedListType(left, right.type);
    const Type rightType = comparedListType(right, leftType);
    left = valueOperand(materialize(left, leftType), leftType, left.span);
    right = valueOperand(materialize(right, rightType), rightType, right.span);
    checkLengthsMatch(opSpan, left, leftName, right, rightName);
    if (hasLengths(types.shape(leftType).element)) {
        checkRowsMatch(opSpan, left, leftName, right, rightName);
    }
}

void BodyChecker::checkLengthsMatch(base::Span opSpan, const Operand& left, const SideName& leftName,
                                    const Operand& right, const SideName& rightName) {
    const std::string leftShown = leftName.whole();
    const std::string rightShown = rightName.whole();
    const std::string empty =
        leftShown == rightShown ? leftShown + " is" : std::format("{} and {} are both", leftShown, rightShown);
    const auto told = static_cast<std::uint32_t>(context.program.lengthChecks.size());
    context.program.lengthChecks.push_back({.before = leftShown + " has ",
                                            .between = std::format(", but {} has ", rightShown),
                                            .empty = nothingToCompare(empty, context.textOf(opSpan))});
    emit({.op = Op::checkLengthsMatch, .first = left.id, .second = right.id, .third = told, .at = opSpan.start});
}

// The rows of two lists equally long, looked at by a function their types share; the stop itself stands here, as its
// message names both sides.
void BodyChecker::checkRowsMatch(base::Span opSpan, const Operand& left, const SideName& leftName, const Operand& right,
                                 const SideName& rightName) {
    const Type found = rowFound(left.type);
    const program::FunctionId finds = rowFinder(left.type, right.type, opSpan);
    std::vector<program::InstructionId>& arguments = context.program.arguments;
    const auto firstArgument = static_cast<std::uint32_t>(arguments.size());
    arguments.insert(arguments.end(), {{.value = left.id}, {.value = right.id}});
    const program::InstructionId answer =
        emit({.op = Op::call, .type = found, .first = finds.value, .second = firstArgument, .at = opSpan.start});
    std::vector<program::InstructionId> parts;
    const std::vector<Type> partTypes = context.program.types.shape(found).parts;
    for (std::uint32_t part = 0; part < partTypes.size(); ++part) {
        parts.push_back(emit({.op = Op::tuplePart, .type = partTypes[part], .first = answer.value, .second = part}));
    }
    const auto firstPart = static_cast<std::uint32_t>(arguments.size());
    arguments.insert(arguments.end(), parts.begin(), parts.end());

    const bool isSame = leftName.whole() == rightName.whole();
    const std::string nothing = nothingToCompare(isSame ? " is" : " are both", context.textOf(opSpan));
    const auto told = static_cast<std::uint32_t>(context.program.rowChecks.size());
    context.program.rowChecks.push_back(
        {.before = leftName.beforeStep(),
         .leftCount = leftName.afterStep() + " has ",
         .between = ", but " + rightName.beforeStep(),
         .rightCount = rightName.afterStep() + " has ",
         .emptyBetween = leftName.afterStep() + (isSame ? nothing : " and " + rightName.beforeStep()),
         .emptyAfter = isSame ? "" : rightName.afterStep() + nothing});
    emit({.op = Op::checkRowsMatch,
          .first = firstPart,
          .second = static_cast<std::uint32_t>(parts.size()),
          .third = told,
          .at = opSpan.start});
}

// How many steps lead from a value of the type to the list deepest in it: 1 for a grid's rows, `[1]`, 2 for the lists
// in a list of tuples, `[1][0]`.
std::uint32_t BodyChecker::stepsInside(Type type) const {
    const program::TypeTable& types = context.program.types;
    if (types.isList(type)) {
        const Type element = types.shape(type).element;
        return hasLengths(element) ? 1 + stepsInside(element) : 0;
    }
    std::uint32_t deepest = 0;
    for (const Type part : types.shape(type).parts) {
        if (hasLengths(part)) {
            deepest = std::max(deepest, stepsInside(part));
        }
    }
    return 1 + deepest;
}

// What a rowFinder gives: whether it found two rows that can't be compared, their two lengths, and the steps to them,
// -1 past the last.
Type BodyChecker::rowFound(Type list) {
    program::BuiltType shape = {.kind = program::BuiltKind::tuple, .parts = {Type::boolean, Type::i64, Type::i64}};
    shape.parts.insert(shape.parts.end(), stepsInside(list), Type::i64);
    return context.program.types.intern(std::move(shape));
}

// The function finding the first two rows, however deep, that can't be compared, in two such lists; one for all four
// signs, made where the types are first compared. A body emitting nothing for the program calls none.
program::FunctionId BodyChecker::rowFinder(Type left, Type right, base::Span at) {
    if (scratch || uncalledBody) {
        return {};
    }
    const auto [found, isNew] = context.rowFinders.try_emplace({left, right});
    if (!isNew) {
        return found->second;
    }
    const Type gives = rowFound(left);
    const program::FunctionId made = context.program.functions.push({.name = {},
                                                                     .written = std::string(context.textOf(at)),
                                                                     .at = at.start,
                                                                     .returnType = gives,
                                                                     .parameterCount = 2});
    found->second = made;
    BodyChecker finder(context, made, std::nullopt);
    const Operand leftList = finder.hiddenParameter(left, at);
    const Operand rightList = finder.hiddenParameter(right, at);
    std::vector<RowStep> steps;
    finder.findInElements(leftList, rightList, at, steps, gives);
    const program::InstructionId none = finder.wholeNumber(0);
    std::vector<program::InstructionId> parts(context.program.types.shape(gives).parts.size(), none);
    parts.front() = {.value = finder.boolOperand(false, at).id};
    finder.emit({.op = Op::returnValue, .type = gives, .first = finder.makeTupleOf(parts, gives).value});
    finder.finish();
    return made;
}

// In two lists equally long: each two elements looked into, the first two rows that can't be compared given back.
void BodyChecker::findInElements(const Operand& left, const Operand& right, base::Span at, std::vector<RowStep>& steps,
                                 Type gives) {
    eachPosition(listLength(left), at, [&](program::LocalId position) {
        steps.push_back({.position = position});
        findInside(elementAt(left, position, at), elementAt(right, position, at), at, steps, gives);
        steps.pop_back();
    });
}

void BodyChecker::findInside(const Operand& left, const Operand& right, base::Span at, std::vector<RowStep>& steps,
                             Type gives) {
    if (!hasLengths(left.type)) {
        return;
    }
    if (context.program.types.isTuple(left.type)) {
        // Copies: emitting may add types and move the shapes.
        const std::vector<Type> leftParts = context.program.types.shape(left.type).parts;
        const std::vector<Type> rightParts = context.program.types.shape(right.type).parts;
        for (std::uint32_t part = 0; part < leftParts.size(); ++part) {
            if (!hasLengths(leftParts[part])) {
                continue;
            }
            const auto partOf = [&](const Operand& side, Type type) {
                return valueOperand(emit({.op = Op::tuplePart, .type = type, .first = side.id, .second = part}), type,
                                    at);
            };
            steps.push_back({.part = part});
            findInside(partOf(left, leftParts[part]), partOf(right, rightParts[part]), at, steps, gives);
            steps.pop_back();
        }
        return;
    }
    const program::InstructionId leftCount = listLength(left);
    const program::InstructionId rightCount = listLength(right);
    const auto giveIf = [&](Op test, program::InstructionId second) {
        const program::InstructionId found =
            emit({.op = test, .type = Type::boolean, .first = leftCount.value, .second = second.value});
        emit({.op = Op::ifStart, .first = found.value});
        std::vector<program::InstructionId> parts = {{.value = boolOperand(true, at).id}, leftCount, rightCount};
        for (const RowStep& taken : steps) {
            parts.push_back(taken.position
                                ? emit({.op = Op::readLocal, .type = Type::i64, .first = taken.position->value})
                                : wholeNumber(taken.part));
        }
        while (parts.size() < context.program.types.shape(gives).parts.size()) {
            parts.push_back(wholeNumber(-1));
        }
        emit({.op = Op::returnValue, .type = gives, .first = makeTupleOf(parts, gives).value});
        emit({.op = Op::ifEnd});
    };
    giveIf(Op::notEqual, rightCount);
    giveIf(Op::equal, wholeNumber(0));
    if (hasLengths(context.program.types.shape(left.type).element)) {
        findInElements(left, right, at, steps, gives);
    }
}

} // namespace check
