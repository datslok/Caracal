#include "check/known_values.h"

#include "check/checker.h"
#include "check/folding.h"
#include "runtime/runtime.h"

#include <cmath>
#include <compare>
#include <format>
#include <stdexcept>

namespace check {

namespace {

using base::BigInteger;
using diagnostics::Kind;
using program::Instruction;
using program::isDecimal;
using program::isUnsigned;
using program::isWhole;
using program::MathsFunction;
using program::Op;
using program::Type;

KnownValue boolean(bool value) {
    return {.type = Type::boolean, .whole = value ? 1 : 0};
}

bool isTrue(const KnownValue& value) {
    return !value.whole.isZero();
}

KnownValue decimalOf(Type type, double value) {
    return {.kind = KnownKind::decimal, .type = type, .decimal = value};
}

// A number as one of this decimal type: a whole one the nearest, rounded once.
double asDecimal(const KnownValue& number, Type type) {
    if (isDecimal(number.type)) {
        return type == Type::f32 ? static_cast<float>(number.decimal) : number.decimal;
    }
    return type == Type::f32 ? nearestF32(number.whole.toString()) : number.whole.toDouble();
}

std::unexpected<KnownStop> needsRunning(const Instruction& instruction) {
    return std::unexpected(KnownStop{.instruction = instruction});
}

std::unexpected<KnownStop> stops(Kind kind, std::string said, const Instruction& instruction) {
    return std::unexpected(KnownStop{.kind = kind, .said = std::move(said), .instruction = instruction});
}

// A whole number as the instruction gives it: gone round inside `wrap`, else a stop where its type can't hold it.
std::expected<KnownValue, KnownStop> fitted(const Instruction& instruction, BigInteger whole,
                                            const std::string& formula) {
    const Type type = instruction.type;
    if (instruction.wraps) {
        return KnownValue{.type = type, .whole = goneRoundInto(whole, type)};
    }
    if (whole < BigInteger(program::smallestOf(type)) || whole > BigInteger::fromUnsigned(program::largestOf(type))) {
        return stops(Kind::numberDoesntFit, std::format("{} doesn't fit in {}", formula, program::nameOf(type)),
                     instruction);
    }
    return KnownValue{.type = type, .whole = std::move(whole)};
}

// Two numbers of any types, or two bools, by their true values (docs/design/comparisons.md); nan has no order.
std::partial_ordering ordered(const KnownValue& left, const KnownValue& right) {
    if (isDecimal(left.type) && isDecimal(right.type)) {
        return left.decimal <=> right.decimal;
    }
    if (isDecimal(left.type)) {
        return 0 <=> ordered(right, left);
    }
    if (!isDecimal(right.type)) {
        return left.whole <=> right.whole;
    }
    const std::uint64_t bits = left.whole.lowBits();
    const int order = isUnsigned(left.type)
                          ? runtime::caracalCompareUnsignedDecimal(bits, right.decimal)
                          : runtime::caracalCompareWholeDecimal(static_cast<long long>(bits), right.decimal);
    return order == runtime::orderUnordered ? std::partial_ordering::unordered : order <=> 0;
}

bool holds(Op comparison, std::partial_ordering order) {
    switch (comparison) {
    case Op::equal:
        return order == 0;
    case Op::notEqual:
        return order != 0;
    case Op::less:
        return order < 0;
    case Op::lessEqual:
        return order <= 0;
    case Op::greater:
        return order > 0;
    default:
        return order >= 0;
    }
}

// Between the ends by true value, strictly at one left out.
bool isBetween(const KnownValue& number, const KnownValue& low, bool openLow, const KnownValue& high, bool openHigh) {
    return holds(openLow ? Op::greater : Op::greaterEqual, ordered(number, low)) &&
           holds(openHigh ? Op::less : Op::lessEqual, ordered(number, high));
}

// A point of the range: between its ends, which a step down has the other way round, and a whole number of steps from
// the first.
bool isPoint(const KnownValue& number, const KnownValue& range) {
    const KnownValue& start = range.parts[0];
    const KnownValue& end = range.parts[1];
    const bool down = range.whole < BigInteger(0);
    if (down ? !isBetween(number, end, range.openEnd, start, range.openStart)
             : !isBetween(number, start, range.openStart, end, range.openEnd)) {
        return false;
    }
    BigInteger whole = number.whole;
    if (isDecimal(number.type)) {
        if (std::trunc(number.decimal) != number.decimal) {
            return false;
        }
        // Between two ends of a whole type, so one of the two holds it.
        whole = number.decimal < 0 ? BigInteger(static_cast<std::int64_t>(number.decimal))
                                   : BigInteger::fromUnsigned(static_cast<std::uint64_t>(number.decimal));
    }
    return floorRemainder(whole - start.whole, range.whole).isZero();
}

std::string_view signOf(Op operation) {
    switch (operation) {
    case Op::add:
        return "+";
    case Op::subtract:
        return "-";
    case Op::multiply:
        return "*";
    default:
        return "//";
    }
}

} // namespace

KnownRun::KnownRun(const program::Program& program, const program::Function& function, base::NameId checkName,
                   std::optional<std::vector<KnownValue>> arguments, std::uint32_t depth)
    : program(program), function(function), checkName(checkName), depth(depth) {
    if (arguments) {
        locals.assign(function.locals.size(), std::nullopt);
        std::ranges::move(*arguments, locals.begin());
    }
}

const Instruction& KnownRun::instructionAt(std::uint32_t at) const {
    return function.instructions[program::InstructionId{.value = at}];
}

const KnownValue* KnownRun::valueOf(std::uint32_t instruction) const {
    if (instruction < firstAt || instruction - firstAt >= values.size() || !values[instruction - firstAt]) {
        return nullptr;
    }
    return &*values[instruction - firstAt];
}

std::optional<KnownStop> KnownRun::run(std::uint32_t begin, std::uint32_t end) {
    firstAt = begin;
    values.assign(end - begin, std::nullopt);
    for (std::uint32_t at = begin; at < end; at = next(at)) {
        Result value = workOut(instructionAt(at));
        if (!value) {
            if (depth > 0 && !value.error().defaultOf) {
                value.error().defaultOf = defaultAt(at);
            }
            return std::move(value.error());
        }
        values[at - firstAt] = std::move(*value);
    }
    return std::nullopt;
}

// The end of the block starting at `start`, or its middle: the first `wanted` not inside another block of its kind.
std::uint32_t KnownRun::endOf(std::uint32_t start, Op wanted) const {
    const bool isChoice = instructionAt(start).op == Op::choiceStart || instructionAt(start).op == Op::choiceElse ||
                          instructionAt(start).op == Op::choiceFirst;
    std::uint32_t inside = 0;
    for (std::uint32_t at = start + 1;; ++at) {
        const Op op = instructionAt(at).op;
        if (op == wanted && inside == 0) {
            return at;
        }
        if (isChoice ? op == Op::choiceStart : op == Op::andStart || op == Op::orStart) {
            ++inside;
        } else if (op == (isChoice ? Op::choiceEnd : Op::shortCircuitEnd)) {
            --inside;
        }
    }
}

// The instruction a program goes on with after this one, worked out: past an `and`'s right side once its left is
// false, or past the side an `if` doesn't take.
std::uint32_t KnownRun::next(std::uint32_t at) {
    const Instruction& instruction = instructionAt(at);
    switch (instruction.op) {
    case Op::andStart:
    case Op::orStart: {
        const KnownValue left = *valueOf(instruction.first);
        if (isTrue(left) != (instruction.op == Op::orStart)) {
            return at + 1;
        }
        const std::uint32_t end = endOf(at, Op::shortCircuitEnd);
        values[end - firstAt] = left;
        return end + 1;
    }
    case Op::choiceStart:
        takesFirst.push_back(isTrue(*valueOf(instruction.first)));
        return takesFirst.back() ? at + 1 : endOf(at, Op::choiceElse) + 1;
    case Op::choiceElse:
        // Reached only past the first side.
        return endOf(at, Op::choiceFirst);
    case Op::choiceFirst:
        return takesFirst.back() ? at + 1 : endOf(at, Op::choiceEnd);
    case Op::choiceEnd:
        takesFirst.pop_back();
        return at + 1;
    default:
        return at + 1;
    }
}

KnownRun::Result KnownRun::workOut(const Instruction& instruction) {
    const KnownValue* first = nullptr;
    const KnownValue* second = nullptr;
    switch (instruction.op) {
    case Op::integer: {
        const std::int64_t bits = program.integers[program::IntegerId{.value = instruction.first}];
        return KnownValue{.type = instruction.type,
                          .whole = isUnsigned(instruction.type)
                                       ? BigInteger::fromUnsigned(static_cast<std::uint64_t>(bits))
                                       : BigInteger(bits)};
    }
    case Op::decimal:
        return decimalOf(instruction.type, program.decimals[program::DecimalId{.value = instruction.first}]);
    case Op::readLocal:
    case Op::readPlace:
        return local(instruction);
    case Op::makeTuple:
        return parts(instruction);
    case Op::call:
        return call(instruction);
    case Op::writeLocal:
        return writeLocal(instruction);
    case Op::returnValue:
        first = valueOf(instruction.first);
        if (first == nullptr) {
            return needsRunning(instruction);
        }
        returned = *first;
        return KnownValue{};
    case Op::choiceElse:
    case Op::choiceFirst:
        return KnownValue{};
    case Op::choiceEnd:
        first = valueOf(takesFirst.back() ? instruction.first : instruction.second);
        return first ? Result(*first) : needsRunning(instruction);
    case Op::add:
    case Op::subtract:
    case Op::multiply:
    case Op::divide:
    case Op::floorDivide:
    case Op::remainder:
    case Op::power:
    case Op::equal:
    case Op::notEqual:
    case Op::less:
    case Op::lessEqual:
    case Op::greater:
    case Op::greaterEqual:
    case Op::makeInterval:
    case Op::inInterval:
    case Op::makeRange:
    case Op::inRange:
        second = valueOf(instruction.second);
        if (second == nullptr) {
            return needsRunning(instruction);
        }
        break;
    case Op::negate:
    case Op::convert:
    case Op::logicalNot:
    case Op::andStart:
    case Op::orStart:
    case Op::shortCircuitEnd:
    case Op::choiceStart:
    case Op::checkHolds:
    case Op::maths:
    case Op::tuplePart:
    case Op::intervalEnd:
    case Op::copyList:
        break;
    default:
        return needsRunning(instruction);
    }
    first = valueOf(instruction.first);
    if (first == nullptr) {
        return needsRunning(instruction);
    }
    switch (instruction.op) {
    case Op::andStart:
    case Op::orStart:
    case Op::choiceStart:
        return KnownValue{};
    case Op::shortCircuitEnd:
    case Op::copyList:
        return *first;
    case Op::tuplePart:
    case Op::intervalEnd:
        return first->parts[instruction.second];
    case Op::logicalNot:
        return boolean(!isTrue(*first));
    case Op::negate:
        if (isDecimal(instruction.type)) {
            return decimalOf(instruction.type, -first->decimal);
        }
        return fitted(instruction, -first->whole, std::format("-({})", first->whole.toString()));
    case Op::convert:
        return convert(instruction, *first);
    case Op::maths:
        return maths(instruction, *first);
    case Op::power:
        return power(instruction, *first, *second);
    case Op::checkHolds:
        return isTrue(*first) ? Result(KnownValue{})
                              : stops(Kind::checkFails, program.checkTexts[instruction.second], instruction);
    case Op::makeInterval:
        return KnownValue{.kind = KnownKind::interval,
                          .type = instruction.type,
                          .parts = {*first, *second},
                          .openStart = instruction.openStart,
                          .openEnd = instruction.openEnd};
    case Op::inInterval:
        return boolean(isBetween(*first, second->parts[0], second->openStart, second->parts[1], second->openEnd));
    case Op::makeRange: {
        if (second->whole.isZero()) {
            return stops(Kind::zeroStep, "a range's step can't be 0", instruction);
        }
        KnownValue range = *first;
        range.type = instruction.type;
        range.whole = second->whole;
        return range;
    }
    case Op::inRange:
        return boolean(isPoint(*first, *second));
    case Op::equal:
    case Op::notEqual:
    case Op::less:
    case Op::lessEqual:
    case Op::greater:
    case Op::greaterEqual:
        return boolean(holds(instruction.op, ordered(*first, *second)));
    default:
        return arithmetic(instruction, *first, *second);
    }
}

// A field of the struct checked or filled in, or a part of one; a formula's own function has no local known.
KnownRun::Result KnownRun::local(const Instruction& instruction) const {
    if (instruction.first >= locals.size() || !locals[instruction.first]) {
        return needsRunning(instruction);
    }
    const KnownValue* value = &*locals[instruction.first];
    if (instruction.op == Op::readPlace) {
        const std::uint32_t path = instruction.second;
        for (std::uint32_t step = 1; step <= program.paths[path]; ++step) {
            value = &value->parts[program.paths[path + step]];
        }
    }
    return *value;
}

KnownRun::Result KnownRun::writeLocal(const Instruction& instruction) {
    const KnownValue* value = valueOf(instruction.second);
    if (instruction.first >= locals.size() || value == nullptr) {
        return needsRunning(instruction);
    }
    locals[instruction.first] = *value;
    return KnownValue{};
}

KnownRun::Result KnownRun::parts(const Instruction& instruction) const {
    // A function's value is a tuple of what it keeps, and no const's.
    if (!program.types.isTuple(instruction.type) && !program.types.isStruct(instruction.type)) {
        return needsRunning(instruction);
    }
    KnownValue made = {.kind = KnownKind::parts, .type = instruction.type};
    for (std::size_t part = 0; part < program.types.shape(instruction.type).parts.size(); ++part) {
        const KnownValue* value = valueOf(program.arguments[instruction.first + part].value);
        if (value == nullptr) {
            return needsRunning(instruction);
        }
        made.parts.push_back(*value);
    }
    return made;
}

// A struct's checks, noted for later, or the filler working out the defaults a build leaves out; any other function is
// the program's own.
KnownRun::Result KnownRun::call(const Instruction& instruction) {
    const program::FunctionId called{.value = instruction.first};
    const program::Function& callee = program.functions[called];
    const bool isChecks = callee.name.value == checkName.value;
    const bool fillsStruct = callee.fillsDefaults && callee.keepsGiven && callee.returnType == instruction.type;
    if (!isChecks && !fillsStruct) {
        return needsRunning(instruction);
    }
    std::vector<KnownValue> given;
    for (std::uint32_t argument = 0; argument < callee.parameterCount; ++argument) {
        const KnownValue* value = valueOf(program.arguments[instruction.second + argument].value);
        if (value == nullptr) {
            return needsRunning(instruction);
        }
        given.push_back(*value);
    }
    if (fillsStruct) {
        return fillDefaults(instruction, std::move(given));
    }
    checks.push_back({.function = called, .fields = std::move(given), .at = instruction.at});
    return KnownValue{};
}

namespace {

// Structs built in each other's defaults go no deeper: one whose default builds its own may do so without end.
constexpr std::uint32_t deepestDefaults = 100;

} // namespace

// The struct a filler builds, by its own instructions. The checks met inside are told where this one is built.
KnownRun::Result KnownRun::fillDefaults(const Instruction& instruction, std::vector<KnownValue> given) {
    if (depth == deepestDefaults) {
        return stops(
            Kind::notBuiltYet,
            std::format("structs built in each other's defaults go at most {} deep in a const", deepestDefaults),
            instruction);
    }
    const program::Function& filler = program.functions[program::FunctionId{.value = instruction.first}];
    KnownRun inside(program, filler, checkName, std::move(given), depth + 1);
    if (std::optional<KnownStop> stop = inside.run(0, static_cast<std::uint32_t>(filler.instructions.size()))) {
        return std::unexpected(std::move(*stop));
    }
    for (KnownChecks& met : inside.checks) {
        met.at = instruction.at;
        checks.push_back(std::move(met));
    }
    return inside.returned ? Result(std::move(*inside.returned)) : needsRunning(instruction);
}

// The left-out field a filler's instruction works out: the one written next.
std::optional<base::NameId> KnownRun::defaultAt(std::uint32_t at) const {
    for (; at < function.instructions.size(); ++at) {
        const Instruction& instruction = instructionAt(at);
        if (instruction.op == Op::writeLocal) {
            return function.locals[program::LocalId{.value = instruction.first}].name;
        }
    }
    return std::nullopt;
}

// The instruction's type is the answer's: for `/` a decimal, also of two whole numbers.
KnownRun::Result KnownRun::arithmetic(const Instruction& instruction, const KnownValue& left,
                                      const KnownValue& right) const {
    const Op operation = instruction.op;
    const bool divides = operation == Op::divide || operation == Op::floorDivide || operation == Op::remainder;
    if (divides && isWhole(right.type) && right.whole.isZero()) {
        return stops(Kind::divisionByZero, "division by zero", instruction);
    }
    const Type type = instruction.type;
    if (isDecimal(type)) {
        const double a = asDecimal(left, type);
        const double b = asDecimal(right, type);
        return decimalOf(type, type == Type::f32 ? foldDecimal(operation, static_cast<float>(a), static_cast<float>(b))
                                                 : foldDecimal(operation, a, b));
    }
    if (!isWhole(type)) {
        return needsRunning(instruction);
    }
    return fitted(instruction, foldWhole(operation, left.whole, right.whole),
                  std::format("{} {} {}", left.whole.toString(), signOf(operation), right.whole.toString()));
}

KnownRun::Result KnownRun::power(const Instruction& instruction, const KnownValue& number,
                                 const KnownValue& exponent) const {
    const Type type = instruction.type;
    const std::uint64_t times = exponent.whole.lowBits();
    if (isDecimal(type)) {
        const auto single = static_cast<float>(number.decimal);
        double power = 0;
        if (isDecimal(exponent.type)) {
            power = type == Type::f32 ? runtime::caracalPowerF32(single, static_cast<float>(exponent.decimal))
                                      : runtime::caracalPower(number.decimal, exponent.decimal);
        } else if (isUnsigned(exponent.type)) {
            power = type == Type::f32 ? runtime::caracalPowerUnsignedF32(single, times)
                                      : runtime::caracalPowerUnsigned(number.decimal, times);
        } else {
            const auto signedTimes = static_cast<long long>(times);
            power = type == Type::f32 ? runtime::caracalPowerWholeF32(single, signedTimes)
                                      : runtime::caracalPowerWhole(number.decimal, signedTimes);
        }
        return decimalOf(type, power);
    }
    if (!isWhole(type)) {
        return needsRunning(instruction);
    }
    const std::string formula = std::format("{} ^ {}", number.whole.toString(), exponent.whole.toString());
    if (exponent.whole < BigInteger(0)) {
        return stops(Kind::numberDoesntFit, formula + " isn't a whole number; make the base a decimal", instruction);
    }
    if (instruction.wraps) {
        const BigInteger bits = BigInteger::fromUnsigned(runtime::caracalWrappedPower(number.whole.lowBits(), times));
        return KnownValue{.type = type, .whole = goneRoundInto(bits, type)};
    }
    const auto doesntFit = [&] {
        return stops(Kind::numberDoesntFit, std::format("{} doesn't fit in {}", formula, program::nameOf(type)),
                     instruction);
    };
    if (isUnsigned(type)) {
        unsigned long long result = 0;
        if (runtime::caracalUnsignedPower(number.whole.lowBits(), times, program::largestOf(type), &result) == 0) {
            return doesntFit();
        }
        return KnownValue{.type = type, .whole = BigInteger::fromUnsigned(result)};
    }
    long long result = 0;
    if (runtime::caracalWholePower(static_cast<long long>(number.whole.lowBits()), times, program::smallestOf(type),
                                   static_cast<long long>(program::largestOf(type)), &result) == 0) {
        return doesntFit();
    }
    return KnownValue{.type = type, .whole = BigInteger(result)};
}

KnownRun::Result KnownRun::convert(const Instruction& instruction, const KnownValue& value) const {
    if (isDecimal(instruction.type)) {
        return decimalOf(instruction.type, asDecimal(value, instruction.type));
    }
    return isWhole(instruction.type) && isWhole(value.type) ? fitted(instruction, value.whole, value.whole.toString())
                                                            : needsRunning(instruction);
}

KnownRun::Result KnownRun::maths(const Instruction& instruction, const KnownValue& number) const {
    const auto function = static_cast<MathsFunction>(instruction.second);
    const bool single = number.type == Type::f32;
    switch (function) {
    case MathsFunction::squareRoot:
    case MathsFunction::sine:
    case MathsFunction::cosine:
        return decimalOf(instruction.type, single ? decimalAnswerOf(function, static_cast<float>(number.decimal))
                                                  : decimalAnswerOf(function, number.decimal));
    case MathsFunction::floor:
    case MathsFunction::round:
    case MathsFunction::truncate: {
        const double rounded = roundedAs(function, number.decimal);
        // From -2^63 up to below 2^63; false for nan.
        if (!(rounded >= -0x1p63 && rounded < 0x1p63)) {
            return stops(Kind::numberDoesntFit,
                         std::format("{} doesn't fit in {}", number.decimal, program::nameOf(instruction.type)),
                         instruction);
        }
        return KnownValue{.type = instruction.type, .whole = BigInteger(static_cast<std::int64_t>(rounded))};
    }
    case MathsFunction::clamp:
    case MathsFunction::fastPower:
        break;
    }
    const KnownValue* other = valueOf(instruction.third);
    if (other == nullptr) {
        return needsRunning(instruction);
    }
    if (function == MathsFunction::clamp) {
        return clamp(instruction, number, *other);
    }
    const std::uint64_t times = other->whole.lowBits();
    const auto signedTimes = static_cast<long long>(times);
    const auto base = static_cast<float>(number.decimal);
    if (isUnsigned(other->type)) {
        return decimalOf(instruction.type, single ? runtime::caracalFastPowerUnsignedF32(base, times)
                                                  : runtime::caracalFastPowerUnsigned(number.decimal, times));
    }
    return decimalOf(instruction.type, single ? runtime::caracalFastPowerWholeF32(base, signedTimes)
                                              : runtime::caracalFastPowerWhole(number.decimal, signedTimes));
}

KnownRun::Result KnownRun::clamp(const Instruction& instruction, const KnownValue& number,
                                 const KnownValue& interval) const {
    const Type type = instruction.type;
    const KnownValue& start = interval.parts[0];
    const KnownValue& end = interval.parts[1];
    const auto empty = [&] { return stops(Kind::emptyClamp, "can't clamp to an empty interval", instruction); };
    if (type == Type::f32) {
        const std::optional<float> kept =
            clampedDecimal(static_cast<float>(number.decimal), static_cast<float>(asDecimal(start, type)),
                           static_cast<float>(asDecimal(end, type)), interval.openStart, interval.openEnd);
        return kept ? Result(decimalOf(type, *kept)) : empty();
    }
    if (isDecimal(type)) {
        const std::optional<double> kept = clampedDecimal(number.decimal, asDecimal(start, type), asDecimal(end, type),
                                                          interval.openStart, interval.openEnd);
        return kept ? Result(decimalOf(type, *kept)) : empty();
    }
    const BigInteger low = interval.openStart ? start.whole + BigInteger(1) : start.whole;
    const BigInteger high = interval.openEnd ? end.whole - BigInteger(1) : end.whole;
    if (low > high) {
        return empty();
    }
    return KnownValue{.type = type, .whole = number.whole < low ? low : (number.whole > high ? high : number.whole)};
}

} // namespace check
