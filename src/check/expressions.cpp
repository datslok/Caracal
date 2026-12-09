#include "check/checker.h"

#include "runtime/runtime.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <format>
#include <limits>
#include <numbers>
#include <optional>

namespace check {

namespace {

using program::isDecimal;
using program::isNumber;
using program::isUnsigned;
using program::isWhole;
using program::Op;
using program::Type;

std::string_view operatorText(lex::TokenKind op) {
    switch (op) {
    case lex::TokenKind::plus:
        return "+";
    case lex::TokenKind::plusEqual:
        return "+=";
    case lex::TokenKind::minus:
        return "-";
    case lex::TokenKind::minusEqual:
        return "-=";
    case lex::TokenKind::star:
        return "*";
    case lex::TokenKind::starEqual:
        return "*=";
    case lex::TokenKind::slash:
        return "/";
    case lex::TokenKind::slashEqual:
        return "/=";
    case lex::TokenKind::slashSlash:
        return "//";
    case lex::TokenKind::slashSlashEqual:
        return "//=";
    case lex::TokenKind::percent:
        return "%";
    case lex::TokenKind::percentEqual:
        return "%=";
    case lex::TokenKind::less:
        return "<";
    case lex::TokenKind::lessEqual:
        return "<=";
    case lex::TokenKind::greater:
        return ">";
    case lex::TokenKind::greaterEqual:
        return ">=";
    case lex::TokenKind::equalEqual:
        return "==";
    case lex::TokenKind::notEqual:
        return "!=";
    default:
        return "?";
    }
}

Op arithmeticOp(lex::TokenKind op) {
    switch (op) {
    case lex::TokenKind::plus:
    case lex::TokenKind::plusEqual:
        return Op::add;
    case lex::TokenKind::minus:
    case lex::TokenKind::minusEqual:
        return Op::subtract;
    case lex::TokenKind::star:
    case lex::TokenKind::starEqual:
        return Op::multiply;
    case lex::TokenKind::slash:
    case lex::TokenKind::slashEqual:
        return Op::divide;
    case lex::TokenKind::slashSlash:
    case lex::TokenKind::slashSlashEqual:
        return Op::floorDivide;
    default:
        return Op::remainder;
    }
}

Op comparisonOp(lex::TokenKind op) {
    switch (op) {
    case lex::TokenKind::less:
        return Op::less;
    case lex::TokenKind::lessEqual:
        return Op::lessEqual;
    case lex::TokenKind::greater:
        return Op::greater;
    case lex::TokenKind::greaterEqual:
        return Op::greaterEqual;
    case lex::TokenKind::equalEqual:
        return Op::equal;
    default:
        return Op::notEqual;
    }
}

bool isEquality(lex::TokenKind op) {
    return op == lex::TokenKind::equalEqual || op == lex::TokenKind::notEqual;
}

// `/`, `//` and `%`, and their `=` forms.
bool isDivision(lex::TokenKind op) {
    const Op operation = arithmeticOp(op);
    return operation == Op::divide || operation == Op::floorDivide || operation == Op::remainder;
}

double floorDivideOf(double dividend, double divisor) {
    return runtime::caracalFloorDivide(dividend, divisor);
}

float floorDivideOf(float dividend, float divisor) {
    return runtime::caracalFloorDivideF32(dividend, divisor);
}

double remainderOf(double dividend, double divisor) {
    return runtime::caracalRemainder(dividend, divisor);
}

float remainderOf(float dividend, float divisor) {
    return runtime::caracalRemainderF32(dividend, divisor);
}

// One step on two decimals in one type, as the program does it: the same library functions for `//` and `%`.
template <typename Decimal>
Decimal foldDecimal(Op operation, Decimal a, Decimal b) {
    switch (operation) {
    case Op::add:
        return a + b;
    case Op::subtract:
        return a - b;
    case Op::multiply:
        return a * b;
    case Op::divide:
        return a / b;
    case Op::floorDivide:
        return floorDivideOf(a, b);
    default:
        return remainderOf(a, b);
    }
}

// Two written whole numbers worked out exactly; `/` is never one of them, as it gives a decimal.
base::BigInteger foldWhole(Op operation, const base::BigInteger& a, const base::BigInteger& b) {
    switch (operation) {
    case Op::add:
        return a + b;
    case Op::subtract:
        return a - b;
    case Op::multiply:
        return a * b;
    case Op::floorDivide:
        return floorDivide(a, b);
    default:
        return floorRemainder(a, b);
    }
}

} // namespace

// from_chars leaves the value unread when it is out of range; strtod tells too large, inf, from too small, 0.
double nearestF64(const std::string& digits) {
    double value = 0;
    const std::from_chars_result read = std::from_chars(digits.data(), digits.data() + digits.size(), value);
    return read.ec == std::errc::result_out_of_range ? std::strtod(digits.c_str(), nullptr) : value;
}

float nearestF32(const std::string& digits) {
    float value = 0;
    const std::from_chars_result read = std::from_chars(digits.data(), digits.data() + digits.size(), value);
    if (read.ec != std::errc::result_out_of_range) {
        return value;
    }
    const float size = std::abs(nearestF64(digits)) > 1 ? std::numeric_limits<float>::infinity() : 0.0f;
    return digits.starts_with('-') ? -size : size;
}

bool isConstant(const Operand& operand) {
    return operand.kind == OperandKind::wholeNumber || operand.kind == OperandKind::decimalNumber;
}

bool isWritten(const Operand& operand) {
    return isConstant(operand) || operand.kind == OperandKind::writtenTuple ||
           operand.kind == OperandKind::writtenInterval || operand.kind == OperandKind::writtenChoice;
}

double asDouble(const Operand& operand) {
    return operand.kind == OperandKind::wholeNumber ? operand.whole.toDouble() : operand.decimal;
}

float asF32(const Operand& operand) {
    return operand.kind == OperandKind::wholeNumber ? nearestF32(operand.whole.toString()) : operand.decimalF32;
}

// The first written number too large for an f32 among these, or among those they were worked out from.
std::optional<base::Span> tooLargeForF32(std::initializer_list<const Operand*> numbers) {
    for (const Operand* number : numbers) {
        if (number->kind == OperandKind::wholeNumber && std::isinf(asF32(*number))) {
            return number->span;
        }
        if (number->tooLargeForF32) {
            return number->tooLargeForF32;
        }
    }
    return std::nullopt;
}

program::InstructionId BodyChecker::emit(program::Instruction instruction) {
    instruction.wraps = wrapDepth > 0;
    const program::InstructionId id = body().instructions.push(instruction);
    const bool changes = instruction.op == Op::writeLocal || instruction.op == Op::writePlace ||
                         instruction.op == Op::addressOf || instruction.op == Op::forStart;
    if (changes && !keptFrom.empty()) {
        changePlaces[id.value] = context.nodeSpan(cursor).start;
    }
    return id;
}

Operand BodyChecker::valueOperand(program::InstructionId id, Type type, base::Span span) const {
    return {.kind = OperandKind::value, .span = span, .type = type, .id = id.value};
}

Operand BodyChecker::boolOperand(bool value, base::Span span) {
    const program::IntegerId id = context.program.integers.push(value ? 1 : 0);
    return valueOperand(emit({.op = Op::integer, .type = Type::boolean, .first = id.value}), Type::boolean, span);
}

Operand BodyChecker::resolve(base::NameId name, base::Span span) {
    if (std::ranges::find(clashingParameters, name) != clashingParameters.end()) {
        return {.kind = OperandKind::error, .span = span};
    }
    const Binding& binding = context.scopes.find(name);
    switch (binding.kind) {
    case BindingKind::local: {
        const program::LocalId local{.value = binding.id};
        if (roles[local.value] == LocalRole::broken) {
            return {.kind = OperandKind::error, .span = span};
        }
        return {.kind = OperandKind::local, .span = span, .type = body().locals[local].type, .id = binding.id};
    }
    case BindingKind::function:
        return {.kind = OperandKind::function, .span = span, .id = binding.id};
    case BindingKind::print:
        return {.kind = OperandKind::print, .span = span};
    case BindingKind::wrap:
        return {.kind = OperandKind::wrap, .span = span};
    case BindingKind::maths:
        return {.kind = OperandKind::maths, .span = span, .id = binding.id};
    // Both decimal types' values, as a written decimal has: it takes the type it meets.
    case BindingKind::infinity:
        return {.kind = OperandKind::decimalNumber,
                .span = span,
                .decimal = std::numeric_limits<double>::infinity(),
                .decimalF32 = std::numeric_limits<float>::infinity()};
    case BindingKind::notANumber:
        return {.kind = OperandKind::decimalNumber,
                .span = span,
                .decimal = std::numeric_limits<double>::quiet_NaN(),
                .decimalF32 = std::numeric_limits<float>::quiet_NaN()};
    case BindingKind::pi:
        return {.kind = OperandKind::decimalNumber,
                .span = span,
                .decimal = std::numbers::pi_v<double>,
                .decimalF32 = std::numbers::pi_v<float>};
    case BindingKind::type:
        return {.kind = OperandKind::type, .span = span, .type = static_cast<Type>(binding.id)};
    case BindingKind::structWithBlanks:
        return {.kind = OperandKind::structWithBlanks, .span = span, .id = binding.id};
    case BindingKind::box:
        return {.kind = OperandKind::box, .span = span, .id = binding.id};
    case BindingKind::interface:
        context.reportInterfaceAsType(span);
        return {.kind = OperandKind::error, .span = span};
    case BindingKind::constant: {
        // One not worked out is in a loop of consts, already reported.
        const ConstInfo& constInfo = context.constants[binding.id];
        if (!constInfo.workedOut || constInfo.value.kind == OperandKind::error) {
            return {.kind = OperandKind::error, .span = span};
        }
        Operand number = constInfo.value;
        number.span = span;
        number.fromConst = true;
        if (number.tooLargeForF32) {
            number.tooLargeForF32 = span;
        }
        if (constInfo.type) {
            return valueOperand(constant(number, *constInfo.type), *constInfo.type, span);
        }
        return number;
    }
    case BindingKind::partial: {
        const Partial& partial = context.scopes.partial(binding.id);
        const std::uint32_t line = context.lineOf(partial.ifAt);
        const std::string_view text = context.names.text(name);
        const std::string where =
            partial.typesDiffer
                ? std::format("`{}` has a different type in each branch of the `if` on line {}", text, line)
                : std::format("`{}` is defined only in some branches of the `if` on line {}", text, line);
        context.report(diagnostics::Kind::definedInSomeBranches, span, where + ", so it doesn't live on after it");
        return {.kind = OperandKind::error, .span = span};
    }
    case BindingKind::broken:
        return {.kind = OperandKind::error, .span = span};
    case BindingKind::none:
        break;
    }
    if (reportedLaterParameter(name, span)) {
        return {.kind = OperandKind::error, .span = span};
    }
    const std::optional<ScriptVariable>& scriptVariable = context.scriptVariables[name.value];
    if (scriptConst && scriptVariable) {
        context.report(diagnostics::Kind::notConstant, span,
                       knownOnlyRunning(context.names.text(name), "the script's variable"));
    } else if (info != nullptr && info->methodOf && reportedLonePart(name, span)) {
        // In a method, a name its struct has too is its own, `self.` forgotten, rather than the script's variable.
    } else if (info != nullptr && scriptVariable) {
        reportScriptVariable(name, span, *scriptVariable);
    } else if (const std::string_view text = context.names.text(name); text == "True" || text == "False") {
        // Python's spelling: told, then taken as meant, so the fix is sure (docs/design/names.md).
        const std::string written = text == "True" ? "true" : "false";
        context.report(diagnostics::Kind::unknownName, span, std::format("`{}` isn't defined", text),
                       {{.text = std::format("write `{}`", written),
                         .fix = diagnostics::Fix{.sureness = diagnostics::Sureness::sure,
                                                 .edits = {{.span = span, .text = written}}}}});
        return boolOperand(text == "True", span);
    } else if (!reportedLonePart(name, span)) {
        context.reportUnknown(name, span);
    }
    return {.kind = OperandKind::error, .span = span};
}

Operand BodyChecker::annotation(const Operand& type) {
    switch (type.kind) {
    case OperandKind::type:
        return {.kind = OperandKind::annotation, .span = type.span, .type = type.type};
    case OperandKind::box:
        context.reportBareBox(static_cast<program::BuiltKind>(type.id), type.span);
        break;
    case OperandKind::structWithBlanks:
        context.reportBareStruct(type.id, type.span);
        break;
    case OperandKind::error:
        break;
    default:
        context.report(diagnostics::Kind::notAType, type.span, "expected a type, such as i64 or f64");
        break;
    }
    return {.kind = OperandKind::error, .span = type.span};
}

bool BodyChecker::isValue(const Operand& operand) {
    switch (operand.kind) {
    case OperandKind::value:
    case OperandKind::local:
    case OperandKind::wholeNumber:
    case OperandKind::decimalNumber:
    case OperandKind::writtenTuple:
    case OperandKind::writtenInterval:
    case OperandKind::writtenChoice:
        return true;
    case OperandKind::nothing:
        context.report(diagnostics::Kind::noValue, operand.span, "this call gives no value");
        return false;
    case OperandKind::function:
    case OperandKind::print:
    case OperandKind::wrap:
    case OperandKind::maths:
        context.report(diagnostics::Kind::notAValue, operand.span,
                       std::format("`{}` is a function, not a value", context.textOf(operand.span)),
                       {{.text = "call it with `()`"}});
        return false;
    case OperandKind::method:
        reportUncalledMethod(operand);
        return false;
    case OperandKind::type:
    case OperandKind::structWithBlanks:
    case OperandKind::box:
        context.report(diagnostics::Kind::notAValue, operand.span,
                       std::format("`{}` is a type, not a value", context.textOf(operand.span)));
        return false;
    default:
        return false;
    }
}

std::optional<Type> BodyChecker::typeOf(const Operand& operand) const {
    switch (operand.kind) {
    case OperandKind::value:
    case OperandKind::local:
    case OperandKind::writtenTuple:
    case OperandKind::writtenInterval:
    case OperandKind::writtenChoice:
        return operand.type;
    default:
        return std::nullopt;
    }
}

// A tuple fits a type of the same parts whose names are the same or missing on either side (the user's rules); a
// written tuple's numbers fit as written numbers do, and a struct's written in place.
bool BodyChecker::fits(const Operand& operand, Type type) const {
    switch (operand.kind) {
    case OperandKind::wholeNumber:
    case OperandKind::decimalNumber:
        return context.takesWritten(type, operand.kind);
    case OperandKind::writtenChoice:
        return fits(decidingNumber(operand), type);
    case OperandKind::writtenTuple: {
        const std::optional<std::vector<Type>> parts = partTypesAs(operand, type);
        if (!parts) {
            return false;
        }
        // A struct's field may be a whole number where its own kind holds a decimal, `Pair(n, 2.5)`.
        const std::vector<Type> own = partTypesAs(operand, operand.type).value();
        for (std::size_t part = 0; part < parts->size(); ++part) {
            if ((*parts)[part] != own[part] && !fits(operand.writtenParts[part], (*parts)[part])) {
                return false;
            }
        }
        return true;
    }
    case OperandKind::writtenInterval: {
        if (!program::isBuilt(type) || context.program.types.shape(type).kind != program::BuiltKind::interval) {
            return false;
        }
        const Type element = context.program.types.shape(type).element;
        return fits(operand.writtenParts[0], element) && fits(operand.writtenParts[1], element);
    }
    default:
        return context.fitsExceptNames(operand.type, type);
    }
}

std::string BodyChecker::describe(Type type) const {
    return context.describe(type);
}

std::string BodyChecker::describeOperand(const Operand& operand) const {
    switch (operand.kind) {
    case OperandKind::wholeNumber:
        return "a whole number";
    case OperandKind::decimalNumber:
        return "a decimal";
    case OperandKind::writtenChoice:
        return describeOperand(decidingNumber(operand));
    case OperandKind::writtenTuple:
        if (context.program.types.isStruct(operand.type)) {
            return describe(operand.type);
        }
        return "a tuple " + writtenTupleName(operand, static_cast<std::size_t>(context.checkOptions.maxTypeDepth));
    default:
        return describe(operand.type);
    }
}

// `(low: whole number, high: f64)`: a written number named as alone, since it has no type yet (the user's choice,
// docs/design/tuples.md); a typed part by its type; tuples past `depth` as `…`, as any type in a message.
std::string BodyChecker::writtenTupleName(const Operand& tuple, std::size_t depth) const {
    if (depth == 0) {
        return "\U00002026";
    }
    const std::vector<base::NameId>& names = context.program.types.shape(tuple.type).names;
    std::string text = "(";
    for (std::size_t index = 0; index < tuple.writtenParts.size(); ++index) {
        const Operand& part = tuple.writtenParts[index];
        text += index == 0 ? "" : ", ";
        if (!names.empty()) {
            text += std::format("{}: ", context.names.text(names[index]));
        }
        if (part.kind == OperandKind::writtenTuple && context.program.types.isTuple(part.type)) {
            text += writtenTupleName(part, depth - 1);
        } else if (part.kind == OperandKind::wholeNumber) {
            text += "whole number";
        } else if (part.kind == OperandKind::decimalNumber) {
            text += "decimal";
        } else {
            text += context.program.types.name(part.type, context.names, depth - 1);
        }
    }
    return text + ")";
}

Type BodyChecker::defaultType(const Operand& operand) const {
    switch (operand.kind) {
    case OperandKind::wholeNumber:
        return Type::i64;
    case OperandKind::decimalNumber:
        return Type::f64;
    default:
        return operand.type;
    }
}

void BodyChecker::reportTooLarge(base::Span span, Type type) {
    context.report(diagnostics::Kind::numberDoesntFit, span,
                   std::format("`{}` is too large for {}; the largest is about {}", context.textOf(span),
                               describe(type), type == Type::f32 ? "3.4e38" : "1.8e308"));
}

// A whole number may be any size until it meets a decimal; then it must fit one (docs/design/numbers.md).
bool BodyChecker::reportTooLargeForF64(std::initializer_list<const Operand*> numbers) {
    for (const Operand* number : numbers) {
        if (number->kind == OperandKind::wholeNumber && std::isinf(asDouble(*number))) {
            reportTooLarge(number->span, Type::f64);
            return true;
        }
    }
    return false;
}

// A written number as a value of the type it met, which it fits by kind; one out of the type's range is reported
// here, the one place every written number passes (docs/design/numbers.md).
program::InstructionId BodyChecker::constant(const Operand& operand, Type type) {
    program::Program& program = context.program;
    if (type == Type::boolean) {
        // A bool const's value, held as 1 or 0 (constants.cpp).
        const program::IntegerId id = program.integers.push(operand.whole.lowBits() != 0 ? 1 : 0);
        return emit({.op = Op::integer, .type = type, .first = id.value});
    }
    if (context.isPlaceholder(type) && operand.kind == OperandKind::wholeNumber) {
        // Whether it fits is told at the call that brings the type (the user's choice, docs/design/functions.md).
        const program::IntegerId id = program.integers.push(static_cast<std::int64_t>(operand.whole.lowBits()));
        return emit({.op = Op::integer, .type = type, .first = id.value});
    }
    if (isWhole(type)) {
        reportIfOutside(operand, type);
        // An unsigned value past an int64's largest is held as its bits, as the machine holds it.
        const program::IntegerId id = program.integers.push(static_cast<std::int64_t>(operand.whole.lowBits()));
        return emit({.op = Op::integer, .type = type, .first = id.value});
    }
    // An f32 is exact as an f64, so lowering keeps it as it is.
    const double value = type == Type::f32 ? asF32(operand) : asDouble(operand);
    if (type == Type::f32) {
        if (const std::optional<base::Span> tooLarge = tooLargeForF32({&operand})) {
            reportTooLarge(*tooLarge, type);
        }
    } else {
        reportTooLargeForF64({&operand});
    }
    const program::DecimalId id = program.decimals.push(value);
    return emit({.op = Op::decimal, .type = type, .first = id.value});
}

bool BodyChecker::reportIfOutside(const Operand& operand, Type type) {
    if (operand.whole < base::BigInteger(program::smallestOf(type))) {
        context.report(diagnostics::Kind::numberDoesntFit, operand.span,
                       std::format("`{}` is too small for {}; the smallest is {}", context.textOf(operand.span),
                                   describe(type), program::smallestOf(type)));
        return true;
    }
    if (operand.whole > base::BigInteger::fromUnsigned(program::largestOf(type))) {
        context.report(diagnostics::Kind::numberDoesntFit, operand.span,
                       std::format("`{}` is too large for {}; the largest is {}", context.textOf(operand.span),
                                   describe(type), program::largestOf(type)));
        return true;
    }
    return false;
}

// `wrap(formula)` gives the formula's value: its sums went round as they were emitted. A variable is read, so that
// `wrap(x) = 5` changes nothing; a written number stays one.
Operand BodyChecker::callWrap(const Operand& callee, const std::vector<Operand>& arguments) {
    if (!unnamedArguments("wrap", callee, arguments, 1)) {
        return {.kind = OperandKind::error};
    }
    const Operand& formula = arguments.front();
    if (isWritten(formula)) {
        return formula;
    }
    return valueOperand(materialize(formula, formula.type), formula.type, formula.span);
}

// Inside `wrap`, a written whole number as the one of the whole type it is equal to mod 2^bits, 300 as a u8's 44 (the
// user's choice, docs/design/wrapping.md); anything else, or outside `wrap`, as it is.
Operand BodyChecker::goneRound(const Operand& operand, Type type) const {
    if (wrapDepth == 0 || operand.kind != OperandKind::wholeNumber || !isWhole(type)) {
        return operand;
    }
    // Shifting up and back down drops the bits the type doesn't have, copying the sign's into a signed one.
    const unsigned unused = 64 - program::bitsOf(type);
    const std::uint64_t top = operand.whole.lowBits() << unused;
    Operand round = operand;
    round.whole = isUnsigned(type) ? base::BigInteger::fromUnsigned(top >> unused)
                                   : base::BigInteger(static_cast<std::int64_t>(top) >> unused);
    return round;
}

// The operand as a value of the given type, which it fits.
program::InstructionId BodyChecker::materialize(const Operand& operand, Type type) {
    switch (operand.kind) {
    case OperandKind::wholeNumber:
    case OperandKind::decimalNumber:
        return constant(operand, type);
    case OperandKind::local:
        if (operand.readAs) {
            return {.value = *operand.readAs};
        }
        if (context.program.types.isFunction(operand.type)) {
            functionReads[static_cast<std::uint32_t>(body().instructions.size())] = operand.span;
        }
        return emit({.op = Op::readLocal, .type = operand.type, .first = operand.id});
    case OperandKind::writtenTuple:
        return operand.given.empty() ? makeTuple(operand.writtenParts, type) : buildWritten(operand, type);
    case OperandKind::writtenChoice:
        makeWrittenChoice(operand, type);
        return {.value = operand.id};
    case OperandKind::writtenInterval: {
        const Type element = context.program.types.shape(type).element;
        const program::InstructionId start = materialize(operand.writtenParts[0], element);
        const program::InstructionId end = materialize(operand.writtenParts[1], element);
        return makeInterval(operand.id, start, end, type);
    }
    default:
        // A tuple taking another's names, or dropping them, is the same value: LLVM's struct has no names.
        return {.value = operand.id};
    }
}

Operand BodyChecker::prefix(std::uint32_t node, const Operand& operand) {
    const lex::TokenKind op = context.tokenKind(node);
    const base::Span span = joined(context.nodeSpan(node), operand.span);
    if (!isValue(operand)) {
        return {.kind = OperandKind::error, .span = span};
    }
    if (op == lex::TokenKind::notKeyword) {
        const std::optional<program::InstructionId> value = condition(operand);
        if (!value) {
            return {.kind = OperandKind::error, .span = span};
        }
        return valueOperand(emit({.op = Op::logicalNot, .type = Type::boolean, .first = value->value}), Type::boolean,
                            span);
    }
    if (op == lex::TokenKind::minus && structAmong({operand})) {
        return ownOperator(op, context.nodeSpan(node), {operand});
    }
    if (!isConstant(operand) && !isNumber(operand.type)) {
        context.report(diagnostics::Kind::mismatchedTypes, operand.span,
                       std::format("`{}` takes a number, but this is {}", operatorText(op), describeOperand(operand)));
        return {.kind = OperandKind::error, .span = span};
    }
    if (op == lex::TokenKind::plus) {
        Operand same = operand;
        same.span = span;
        return same;
    }
    if (operand.kind == OperandKind::wholeNumber) {
        return {
            .kind = OperandKind::wholeNumber, .span = span, .whole = -operand.whole, .fromConst = operand.fromConst};
    }
    if (operand.kind == OperandKind::decimalNumber) {
        // Negating is exact, in an f32 as in an f64.
        return {.kind = OperandKind::decimalNumber,
                .span = span,
                .decimal = -operand.decimal,
                .decimalF32 = -operand.decimalF32,
                .tooLargeForF32 = operand.tooLargeForF32,
                .fromConst = operand.fromConst};
    }
    // Its answer fits only when it is 0, so it is a mistake in the code (the user's choice, docs/design/numbers.md).
    if (isUnsigned(operand.type)) {
        const std::string_view text = context.textOf(operand.span);
        const std::string instead = wrapDepth > 0 ? std::format("to go round, write `0 - {}`", text)
                                                  : std::format("convert first: `-({} -> i64)`", text);
        context.report(diagnostics::Kind::mismatchedTypes, span,
                       std::format("{} can't be negative; {}", describe(operand.type), instead));
        return {.kind = OperandKind::error, .span = span};
    }
    const program::InstructionId value = materialize(operand, operand.type);
    return valueOperand(
        emit({.op = Op::negate, .type = operand.type, .first = value.value, .at = context.nodeSpan(node).start}),
        operand.type, span);
}

Operand BodyChecker::infix(std::uint32_t node, const Operand& left, const Operand& right) {
    const lex::TokenKind op = context.tokenKind(node);
    const base::Span opSpan = context.nodeSpan(node);
    reportNotAskedForAny(op, opSpan, left, right);
    switch (op) {
    case lex::TokenKind::dotDot:
    case lex::TokenKind::dotDotLess:
    case lex::TokenKind::lessDotDot:
    case lex::TokenKind::lessDotDotLess:
        return interval(node, left, right);
    case lex::TokenKind::inKeyword:
        return membership(left, right);
    case lex::TokenKind::byKeyword:
        return range(opSpan, left, right);
    case lex::TokenKind::less:
    case lex::TokenKind::lessEqual:
    case lex::TokenKind::greater:
    case lex::TokenKind::greaterEqual:
    case lex::TokenKind::equalEqual:
    case lex::TokenKind::notEqual:
        return comparison(op, opSpan, left, right);
    default:
        return arithmetic(op, opSpan, left, right);
    }
}

Operand BodyChecker::arithmetic(lex::TokenKind op, base::Span opSpan, const Operand& left, const Operand& right) {
    const base::Span span = joined(left.span, right.span);
    const Operand broken = {.kind = OperandKind::error, .span = span};
    if (!isValue(left) || !isValue(right)) {
        return broken;
    }
    if (structAmong({left, right})) {
        return ownOperator(op, opSpan, {left, right});
    }
    if (op == lex::TokenKind::caret || op == lex::TokenKind::caretEqual) {
        return power(opSpan, left, right);
    }
    if (isConstant(left) && isConstant(right)) {
        Operand folded = foldNumbers(op, left, right);
        folded.span = span;
        return folded;
    }
    const Type type = arithmeticType(left, right);
    if (isDecimal(type) && isDivision(op) && isConstant(right) && asDouble(right) == 0) {
        warnWrittenZero(right, std::nullopt, span);
    }
    for (const Operand* side : {&left, &right}) {
        if (!isConstant(*side) && !isNumber(side->type)) {
            context.report(diagnostics::Kind::mismatchedTypes, side->span,
                           std::format("`{}` takes numbers, but this is {}", operatorText(op), describe(side->type)));
            return broken;
        }
    }
    if (!meets(left, type) || !meets(right, type)) {
        context.report(
            diagnostics::Kind::mismatchedTypes, opSpan,
            std::format("`{}` can't mix {} and {}", operatorText(op), describeOperand(left), describeOperand(right)));
        return broken;
    }
    const Op operation = arithmeticOp(op);
    // Dividing doesn't work mod 2^bits, so there a written number must fit.
    const bool mayGoRound = !isDivision(op);
    const program::InstructionId leftValue = widened(mayGoRound ? goneRound(left, type) : left, type, opSpan);
    const program::InstructionId rightValue = widened(mayGoRound ? goneRound(right, type) : right, type, opSpan);
    // `/` is always real division (docs/design/numbers.md): whole numbers give an f64.
    const Type result = operation == Op::divide && isWhole(type) ? Type::f64 : type;
    return valueOperand(emit({.op = operation,
                              .type = result,
                              .first = leftValue.value,
                              .second = rightValue.value,
                              .at = opSpan.start}),
                        result, span);
}

// The type a sum is worked out in: the typed side's, but a decimal's when a whole number meets one, a written decimal
// being an f64 (the user's rule, docs/design/numbers.md). Two typed whole numbers or two typed decimals must agree.
Type BodyChecker::arithmeticType(const Operand& leftSide, const Operand& rightSide) const {
    const Operand& left = decidingNumber(leftSide);
    const Operand& right = decidingNumber(rightSide);
    const std::optional<Type> leftType = typeOf(left);
    const std::optional<Type> rightType = typeOf(right);
    if (leftType && isDecimal(*leftType)) {
        return *leftType;
    }
    if (rightType && isDecimal(*rightType)) {
        return *rightType;
    }
    if (left.kind == OperandKind::decimalNumber || right.kind == OperandKind::decimalNumber) {
        return Type::f64;
    }
    return leftType.value_or(rightType.value_or(Type::i64));
}

// Whether a value can be taken as the type expected: it fits it, or it is a typed whole number where a decimal is
// expected (the user's rule, docs/design/numbers.md), a tuple's parts alike.
bool BodyChecker::meets(const Operand& value, Type type) const {
    if (fits(value, type)) {
        return true;
    }
    if (value.kind != OperandKind::writtenTuple) {
        return typeOf(value) && context.widens(value.type, type);
    }
    const std::optional<std::vector<Type>> parts = partTypesAs(value, type);
    return parts && !context.namesClash(value.type, type) &&
           std::ranges::equal(value.writtenParts, *parts,
                              [&](const Operand& part, Type partType) { return meets(part, partType); });
}

// The value as one of the type it meets, a typed whole number converted to the decimal as `->` converts it.
program::InstructionId BodyChecker::widened(const Operand& value, Type type, base::Span at) {
    // A written tuple's parts are each widened as it is made.
    if (value.kind == OperandKind::writtenTuple || fits(value, type)) {
        return materialize(value, type);
    }
    const program::InstructionId whole = materialize(value, value.type);
    if (!context.program.types.isTuple(type)) {
        return emit({.op = Op::convert, .type = type, .first = whole.value, .at = at.start});
    }
    const std::vector<Type> partTypes = context.program.types.shape(value.type).parts;
    std::vector<Operand> parts;
    for (std::uint32_t part = 0; part < partTypes.size(); ++part) {
        const program::InstructionId read =
            emit({.op = Op::tuplePart, .type = partTypes[part], .first = whole.value, .second = part});
        parts.push_back(valueOperand(read, partTypes[part], at));
    }
    return makeTuple(parts, type);
}

/*
 * `value -> Type` (docs/design/numbers.md): whole to whole, whole to decimal and decimal to decimal; a decimal never
 * to a whole number, which says how it rounds; to its own type quietly. A written number takes the type, checked as
 * any written number is.
 */
Operand BodyChecker::convert(base::Span arrowSpan, const Operand& value, const Operand& target) {
    const base::Span span = joined(value.span, target.span);
    const Operand broken = {.kind = OperandKind::error, .span = span};
    if (value.kind == OperandKind::type) {
        context.reportFunctionType(span);
        return broken;
    }
    const bool isType = annotation(target).kind == OperandKind::annotation;
    if (!isValue(value) || !isType) {
        return broken;
    }
    const Type to = target.type;
    if (context.isPlaceholder(to) && !fits(value, to)) {
        context.report(
            diagnostics::Kind::cantConvert, target.span,
            std::format("`->` can't turn {} into any {}", describeOperand(value), context.textOf(target.span)),
            isConstant(value) ? std::vector{context.askHelp(to, value.kind == OperandKind::wholeNumber
                                                                    ? "writtenWhole -> ThisType"
                                                                    : "writtenDecimal -> ThisType")}
                              : std::vector<diagnostics::Help>{});
        return broken;
    }
    if (!isNumber(to) && !(context.isPlaceholder(to) && isConstant(value))) {
        context.report(diagnostics::Kind::cantConvert, target.span,
                       std::format("`->` turns a number into another number type, but this is {}", describe(to)));
        return broken;
    }
    if (!isConstant(value) && !isNumber(value.type)) {
        context.report(diagnostics::Kind::cantConvert, value.span,
                       std::format("`->` turns a number into another type, but this is {}", describe(value.type)));
        return broken;
    }
    const bool fromDecimal = value.kind == OperandKind::decimalNumber || isDecimal(value.type);
    if (fromDecimal && isWhole(to)) {
        const std::string_view text = context.textOf(value.span);
        context.report(diagnostics::Kind::cantConvert, span, "`->` doesn't turn a decimal into a whole number",
                       {{.text = std::format("say how it rounds: `floor({0})`, `round({0})` or `trunc({0})`", text)}});
        return broken;
    }
    if (isConstant(value)) {
        return valueOperand(constant(goneRound(value, to), to), to, span);
    }
    if (value.type == to) {
        Operand same = value;
        same.span = span;
        return same;
    }
    const program::InstructionId converted = materialize(value, value.type);
    return valueOperand(emit({.op = Op::convert, .type = to, .first = converted.value, .at = arrowSpan.start}), to,
                        span);
}

// Two written numbers worked out while compiling: whole ones exactly, to the setting wholeNumberBits, as only the
// final value must fit its type (docs/design/numbers.md); decimals in each type they may meet, as the program would.
Operand BodyChecker::foldNumbers(lex::TokenKind op, const Operand& left, const Operand& right) {
    const Op operation = arithmeticOp(op);
    const bool whole = left.kind == OperandKind::wholeNumber && right.kind == OperandKind::wholeNumber;
    const bool byZero = isDivision(op) && asDouble(right) == 0;
    const bool fromConst = left.fromConst || right.fromConst;
    if (byZero && whole) {
        context.report(diagnostics::Kind::divisionByZero, right.span, "division by zero");
        return {.kind = OperandKind::error};
    }
    if (whole && operation != Op::divide) {
        base::BigInteger result = foldWhole(operation, left.whole, right.whole);
        if (result.bitLength() > static_cast<std::uint32_t>(context.options.wholeNumberBits)) {
            return tooLargeToWorkOut(joined(left.span, right.span));
        }
        return {.kind = OperandKind::wholeNumber, .whole = std::move(result), .fromConst = fromConst};
    }
    if (reportTooLargeForF64({&left, &right})) {
        return {.kind = OperandKind::error};
    }
    const double result = foldDecimal(operation, asDouble(left), asDouble(right));
    if (byZero) {
        warnWrittenZero(right, result, joined(left.span, right.span));
    }
    return {.kind = OperandKind::decimalNumber,
            .decimal = result,
            .decimalF32 = foldDecimal(operation, asF32(left), asF32(right)),
            .tooLargeForF32 = check::tooLargeForF32({&left, &right}),
            .fromConst = fromConst};
}

/*
 * A decimal divided by a zero typed in place: inf or nan, as by a variable, so the same sum gives the same answer
 * however it is written, with a warning naming the clearer spelling (the user's choice, docs/design/numbers.md).
 * The answer is named when both sides were written. A zero from a const doesn't warn: only a typed zero.
 */
void BodyChecker::warnWrittenZero(const Operand& divisor, std::optional<double> result, base::Span division) {
    if (divisor.fromConst) {
        return;
    }
    const std::string_view zero = context.textOf(divisor.span);
    if (!result) {
        context.report(diagnostics::Kind::decimalDivisionByZero, divisor.span,
                       std::format("dividing by a written {} gives inf, -inf or nan", zero),
                       {{.text = "write `inf` or `nan` if you mean one"}});
        return;
    }
    // The same value spelled plainly, so the fix is sure: a warning's fix must not change what the code means
    // (Clang's rule).
    const std::string_view word = std::isnan(*result) ? "nan" : *result > 0 ? "inf" : "-inf";
    context.report(diagnostics::Kind::decimalDivisionByZero, divisor.span,
                   std::format("dividing by a written {} gives {}", zero, word),
                   {{.text = std::format("write `{}` if you mean it", word),
                     .fix = diagnostics::Fix{.sureness = diagnostics::Sureness::sure,
                                             .edits = {{.span = division, .text = std::string(word)}}}}});
}

Operand BodyChecker::comparison(lex::TokenKind op, base::Span opSpan, const Operand& left, const Operand& right) {
    const base::Span span = joined(left.span, right.span);
    const Operand broken = {.kind = OperandKind::error, .span = span};
    if (!isValue(left) || !isValue(right)) {
        return broken;
    }
    for (const Operand* side : {&left, &right}) {
        if (typeOf(*side) && context.program.types.isTuple(side->type)) {
            return tupleComparison(op, opSpan, left, right);
        }
    }
    if (structAmong({left, right})) {
        const Operand first = metBy(left, right);
        const Operand second = metBy(right, first);
        return isEquality(op) ? structComparison(op, opSpan, first, second)
                              : orderComparison(op, opSpan, first, second);
    }
    for (const Operand* side : {&left, &right}) {
        if (isEquality(op) && typeOf(*side) && program::isBuilt(side->type)) {
            // Intervals' and ranges' equality waits for its decision (ROADMAP.md, the intervals' step).
            const program::BuiltKind kind = context.program.types.shape(side->type).kind;
            const std::string_view compared = kind == program::BuiltKind::interval ? "intervals"
                                              : kind == program::BuiltKind::range  ? "ranges"
                                                                                   : "functions";
            context.report(diagnostics::Kind::notBuiltYet, span, std::format("comparing {} isn't built yet", compared));
            return broken;
        }
        if (!isEquality(op) && !isConstant(*side) && !isNumber(side->type)) {
            context.report(diagnostics::Kind::mismatchedTypes, side->span,
                           std::format("`{}` takes numbers, but this is {}", operatorText(op), describe(side->type)));
            return broken;
        }
    }
    const Type leftType = comparedType(left, right);
    const Type rightType = comparedType(right, left);
    // Numbers of any two types compare by their true values (the user's rule, docs/design/comparisons.md).
    const bool mixable = leftType == rightType || (isNumber(leftType) && isNumber(rightType));
    if (!mixable || !fits(left, leftType) || !fits(right, rightType)) {
        context.report(
            diagnostics::Kind::mismatchedTypes, opSpan,
            std::format("`{}` can't mix {} and {}", operatorText(op), describeOperand(left), describeOperand(right)));
        return broken;
    }
    program::InstructionId result;
    program::InstructionId rightValue;
    if (isConstant(left) != isConstant(right)) {
        // Read as `typed op written`: a written number on the left turns `<` into `>`. The typed side's value may go
        // on in a chain; a written one goes on as itself.
        const bool writtenLeft = isConstant(left);
        const Operand& typed = writtenLeft ? right : left;
        const Op operation = writtenLeft ? program::mirrored(comparisonOp(op)) : comparisonOp(op);
        rightValue = materialize(typed, typed.type);
        result = againstWritten(operation, typed.type, rightValue, writtenLeft ? left : right);
    } else {
        const program::InstructionId leftValue = materialize(left, leftType);
        rightValue = materialize(right, rightType);
        result =
            emit({.op = comparisonOp(op), .type = Type::boolean, .first = leftValue.value, .second = rightValue.value});
    }
    Operand compared = valueOperand(result, Type::boolean, span);
    compared.chains = true;
    compared.chainRight = rightValue.value;
    compared.chainType = rightType;
    if (isConstant(right)) {
        compared.chainKind = right.kind;
        compared.chainSpan = right.span;
        compared.whole = right.whole;
        compared.decimal = right.decimal;
        compared.decimalF32 = right.decimalF32;
        compared.tooLargeForF32 = right.tooLargeForF32;
    }
    return compared;
}

// The type a side of a comparison is compared in: its own, or for a written number the other side's, but an f64 for
// a written decimal against a whole number; two written numbers compare as i64 or f64.
Type BodyChecker::comparedType(const Operand& side, const Operand& other) const {
    if (const std::optional<Type> own = typeOf(side)) {
        return *own;
    }
    if (const std::optional<Type> others = typeOf(other)) {
        return side.kind == OperandKind::decimalNumber && isWhole(*others) ? Type::f64 : *others;
    }
    const bool anyDecimal = side.kind == OperandKind::decimalNumber || other.kind == OperandKind::decimalNumber;
    return anyDecimal ? Type::f64 : Type::i64;
}

/*
 * `typed op written`, by the written number's true value, worked out while compiling so it costs nothing at run time
 * (the user's choice, docs/design/comparisons.md): the comparison remade against a number of the typed side's own type,
 * or, when every value gives the same answer, that answer, with a warning as the likely slip.
 */
program::InstructionId BodyChecker::againstWritten(Op operation, Type type, program::InstructionId typedValue,
                                                   const Operand& written) {
    const ExactComparison exact =
        isWhole(type) ? wholeAgainstWritten(operation, type, written) : decimalAgainstWritten(operation, type, written);
    if (exact.answer) {
        context.report(diagnostics::Kind::alwaysTrueOrFalse, written.span,
                       std::format("always {}: {}", *exact.answer ? "true" : "false", exact.why));
        const program::IntegerId id = context.program.integers.push(*exact.answer ? 1 : 0);
        return emit({.op = Op::integer, .type = Type::boolean, .first = id.value});
    }
    const program::InstructionId bound = constant(exact.bound, type);
    return emit({.op = exact.operation, .type = Type::boolean, .first = typedValue.value, .second = bound.value});
}

/*
 * A whole number against a written one: a decimal becomes the whole number on the right side of it (`n < 999.5` is
 * `n < 1000`, `n <= 999.5` is `n <= 999`); one past the type's range, or at its end (`lives >= 0`), answers alike for
 * every value.
 */
BodyChecker::ExactComparison BodyChecker::wholeAgainstWritten(Op operation, Type type, const Operand& written) {
    const bool equality = operation == Op::equal || operation == Op::notEqual;
    Operand bound = written;
    if (written.kind == OperandKind::decimalNumber) {
        const double decimal = written.decimal;
        if (std::isnan(decimal)) {
            return {.answer = operation == Op::notEqual, .why = "nan is never equal, less or greater"};
        }
        if (equality && std::isfinite(decimal) && decimal != std::floor(decimal)) {
            return {.answer = operation == Op::notEqual,
                    .why =
                        std::format("{} holds whole numbers, never {}", describe(type), context.textOf(written.span))};
        }
        const bool roundUp = operation == Op::less || operation == Op::greaterEqual;
        bound = {.kind = OperandKind::wholeNumber,
                 .span = written.span,
                 .whole = wholeBound(roundUp ? std::ceil(decimal) : std::floor(decimal))};
    }
    const base::BigInteger largest = base::BigInteger::fromUnsigned(program::largestOf(type));
    const base::BigInteger smallest = base::BigInteger(program::smallestOf(type));
    const auto because = [&](const base::BigInteger& end) {
        const std::string limit = end == largest ? std::format("at most {}", program::largestOf(type))
                                                 : std::format("at least {}", program::smallestOf(type));
        return std::format("{} is {}", describe(type), limit);
    };
    if (equality) {
        const bool outside = bound.whole > largest || bound.whole < smallest;
        if (!outside) {
            return {.operation = operation, .bound = bound};
        }
        return {.answer = operation == Op::notEqual, .why = because(bound.whole > largest ? largest : smallest)};
    }
    // Every value passes if the hardest does (the largest for `<`, the smallest for `>`), and every value fails if
    // the easiest does; that end of the type is the reason given (the user's choice, docs/design/comparisons.md).
    const bool upward = operation == Op::less || operation == Op::lessEqual;
    const base::BigInteger& hardest = upward ? largest : smallest;
    const base::BigInteger& easiest = upward ? smallest : largest;
    if (holds(operation, hardest, bound.whole)) {
        return {.answer = true, .why = because(hardest)};
    }
    if (!holds(operation, easiest, bound.whole)) {
        return {.answer = false, .why = because(easiest)};
    }
    return {.operation = operation, .bound = bound};
}

// `left operation right` for an ordering comparison, on exact whole numbers.
bool BodyChecker::holds(Op operation, const base::BigInteger& left, const base::BigInteger& right) {
    switch (operation) {
    case Op::less:
        return left < right;
    case Op::lessEqual:
        return left <= right;
    case Op::greater:
        return left > right;
    default:
        return left >= right;
    }
}

/*
 * A decimal against a written whole number it can't hold exactly: the number lies between two neighbours the type
 * holds, so `x < n` is `x <= below` and `x > n` is `x >= above`, and `==` is never true. Rounding it first, as C does,
 * would make `x == 2^53 + 1` true for x = 2^53.
 */
BodyChecker::ExactComparison BodyChecker::decimalAgainstWritten(Op operation, Type type, const Operand& written) {
    if (written.kind == OperandKind::wholeNumber &&
        std::isinf(type == Type::f32 ? asF32(written) : asDouble(written))) {
        return pastEveryDecimal(operation, type, written);
    }
    if (type == Type::f32 && written.tooLargeForF32) {
        // Its value is the f64's, which in a formula may fit an f32 after all, `1e39 / 1e10`.
        Operand bound = written;
        bound.decimalF32 = static_cast<float>(written.decimal);
        bound.tooLargeForF32.reset();
        if (std::isfinite(written.decimal) && std::isinf(bound.decimalF32)) {
            return pastEveryDecimal(operation, type, written);
        }
        return {.operation = operation, .bound = bound};
    }
    const std::uint32_t digitBits = type == Type::f32 ? 24 : 53;
    const std::uint32_t bitLength = written.whole.bitLength();
    if (written.kind != OperandKind::wholeNumber || bitLength <= digitBits) {
        return {.operation = operation, .bound = written};
    }
    base::BigInteger step = 1;
    for (std::uint32_t bit = digitBits; bit < bitLength; ++bit) {
        step = step * 2;
    }
    const base::BigInteger below = floorDivide(written.whole, step) * step;
    if (below == written.whole) {
        return {.operation = operation, .bound = written};
    }
    if (operation == Op::equal || operation == Op::notEqual) {
        return {.answer = operation == Op::notEqual,
                .why = std::format("{} can't be exactly {}", describe(type), context.textOf(written.span))};
    }
    const bool lower = operation == Op::less || operation == Op::lessEqual;
    return {.operation = lower ? Op::lessEqual : Op::greaterEqual,
            .bound = {.kind = OperandKind::wholeNumber, .span = written.span, .whole = lower ? below : below + step}};
}

// Against a number too large for the type, only an infinity lies past it: `x < 1e39` on an f32 is `x < inf`, and
// `x > 1e39` is `x >= inf`.
BodyChecker::ExactComparison BodyChecker::pastEveryDecimal(Op operation, Type type, const Operand& written) {
    if (operation == Op::equal || operation == Op::notEqual) {
        return {.answer = operation == Op::notEqual,
                .why = std::format("{} can't be exactly {}", describe(type), context.textOf(written.span))};
    }
    const bool negative = asDouble(written) < 0;
    const bool lower = operation == Op::less || operation == Op::lessEqual;
    const Op finite = lower ? Op::less : Op::greater;
    const Op infinite = lower ? Op::lessEqual : Op::greaterEqual;
    const double bound = negative ? -std::numeric_limits<double>::infinity() : std::numeric_limits<double>::infinity();
    return {.operation = lower == negative ? infinite : finite,
            .bound = {.kind = OperandKind::decimalNumber,
                      .span = written.span,
                      .decimal = bound,
                      .decimalF32 = static_cast<float>(bound)}};
}

// A whole decimal as a whole number; past a u64's range either way, 2^64 with its sign, beyond every whole type.
base::BigInteger BodyChecker::wholeBound(double whole) {
    const base::BigInteger past = base::BigInteger::fromUnsigned(std::numeric_limits<std::uint64_t>::max()) + 1;
    if (whole >= 0x1p64) {
        return past;
    }
    if (whole < -0x1p63) {
        return -past;
    }
    if (whole >= 0) {
        return base::BigInteger::fromUnsigned(static_cast<std::uint64_t>(whole));
    }
    return base::BigInteger(static_cast<std::int64_t>(whole));
}

// `a < b < c` is `a < b and b < c`, `b` worked out once: its left side is the shortCircuit already started.
Operand BodyChecker::chainedComparison(lex::TokenKind op, base::Span opSpan, const Operand& left,
                                       const Operand& right) {
    if (left.kind != OperandKind::shortCircuit) {
        return {.kind = OperandKind::error, .span = joined(left.span, right.span)};
    }
    Operand middle = valueOperand({.value = left.chainRight}, left.chainType, left.span);
    if (left.chainKind != OperandKind::value) {
        middle = {.kind = left.chainKind,
                  .span = left.chainSpan,
                  .whole = left.whole,
                  .decimal = left.decimal,
                  .decimalF32 = left.decimalF32,
                  .tooLargeForF32 = left.tooLargeForF32};
    }
    Operand compared = comparison(op, opSpan, middle, right);
    Operand result = endShortCircuit(left, compared);
    if (compared.kind == OperandKind::value) {
        result.chains = true;
        result.chainRight = compared.chainRight;
        result.chainType = compared.chainType;
        result.chainKind = compared.chainKind;
        result.chainSpan = compared.chainSpan;
        result.whole = compared.whole;
        result.decimal = compared.decimal;
        result.decimalF32 = compared.decimalF32;
        result.tooLargeForF32 = compared.tooLargeForF32;
    }
    return result;
}

/*
 * `a .. b` and its open forms (docs/design/intervals.md): an interval whose ends have the one type a sum of them would
 * be worked out in, a written end taking the other's (the user's rule); its open ends kept in the value. Two written
 * ends wait to take the type the interval meets, as a written number does.
 */
Operand BodyChecker::interval(std::uint32_t node, const Operand& left, const Operand& right) {
    const base::Span opSpan = context.nodeSpan(node);
    const base::Span span = joined(left.span, right.span);
    const Operand broken = {.kind = OperandKind::error, .span = span};
    if (!isValue(left) || !isValue(right)) {
        return broken;
    }
    for (const Operand* side : {&left, &right}) {
        if (!isConstant(*side) && !isNumber(side->type)) {
            context.report(diagnostics::Kind::mismatchedTypes, side->span,
                           std::format("an interval's ends are numbers, but this is {}", describe(side->type)));
            return broken;
        }
    }
    const Type element = arithmeticType(left, right);
    if (!meets(left, element) || !meets(right, element)) {
        context.report(diagnostics::Kind::mismatchedTypes, opSpan,
                       std::format("an interval's two ends have one type, but these are {} and {}",
                                   describeOperand(left), describeOperand(right)),
                       {{.text = "convert one or both with `->`, so they have one type"}});
        return broken;
    }
    const Type type = context.program.types.intern({.kind = program::BuiltKind::interval, .element = element});
    Operand made = {.kind = OperandKind::writtenInterval, .span = span, .type = type, .id = node};
    if (isConstant(left) && isConstant(right)) {
        made.writtenParts = {left, right};
    } else {
        const program::InstructionId start = widened(left, element, opSpan);
        const program::InstructionId end = widened(right, element, opSpan);
        made = valueOperand(makeInterval(node, start, end, type), type, span);
    }
    noteWrittenEnds(made, node, left, right);
    return made;
}

// The interval of `type` from its ends, values of its element type; `node` its operator, which may leave ends out.
program::InstructionId BodyChecker::makeInterval(std::uint32_t node, program::InstructionId start,
                                                 program::InstructionId end, Type type) {
    const lex::TokenKind op = context.tokenKind(node);
    return emit({.op = Op::makeInterval,
                 .type = type,
                 .openStart = opensStart(op),
                 .openEnd = opensEnd(op),
                 .first = start.value,
                 .second = end.value});
}

/*
 * `x in r` (docs/design/intervals.md): a number of any type against an interval's ends, by true value as comparisons
 * are. A written number is worked out in the ends' type if it fits it, else as it would be on its own, an i64 or an
 * f64, so `2.5 in 0 .. 10` is true.
 */
/*
 * `a .. b by c`, a range (docs/design/intervals.md): the interval and its step, which may be of any whole type, taken
 * by its true value. A written step of 0 is refused here; any other 0 stops the program when the range is made.
 */
Operand BodyChecker::range(base::Span opSpan, const Operand& interval, const Operand& step) {
    const base::Span span = joined(interval.span, step.span);
    const Operand broken = {.kind = OperandKind::error, .span = span};
    if (!isValue(interval) || !isValue(step)) {
        return broken;
    }
    const std::optional<Type> intervalType = typeOf(interval);
    if (!intervalType || !program::isBuilt(*intervalType) ||
        context.program.types.shape(*intervalType).kind != program::BuiltKind::interval) {
        context.report(diagnostics::Kind::mismatchedTypes, interval.span,
                       std::format("`by` makes a range from an interval, such as `0 .. 10 by 2`, but this is {}",
                                   describeOperand(interval)));
        return broken;
    }
    if (!isConstant(step) && !isNumber(step.type)) {
        context.report(diagnostics::Kind::mismatchedTypes, step.span,
                       std::format("a range's step is a whole number, but this is {}", describe(step.type)));
        return broken;
    }
    const Type element = context.program.types.shape(*intervalType).element;
    const bool decimalStep = step.kind == OperandKind::decimalNumber || (!isConstant(step) && isDecimal(step.type));
    if (isDecimal(element) || decimalStep) {
        context.report(diagnostics::Kind::notBuiltYet, span,
                       "a range with a decimal step or decimal ends isn't built yet");
        return broken;
    }
    if (step.kind == OperandKind::wholeNumber && step.whole == base::BigInteger(0)) {
        context.report(diagnostics::Kind::zeroStep, step.span, "a range's step can't be 0");
        return broken;
    }
    warnIfEmptyRange(interval, step, span);
    // A written step by its size: an i64, or a u64 past the i64's largest.
    const bool past = step.kind == OperandKind::wholeNumber &&
                      step.whole > base::BigInteger::fromUnsigned(program::largestOf(Type::i64));
    const Type stepType = isConstant(step) ? (past ? Type::u64 : Type::i64) : step.type;
    const program::InstructionId ends = materialize(interval, *intervalType);
    const program::InstructionId stepValue = materialize(step, stepType);
    const Type type = context.program.types.intern({.kind = program::BuiltKind::range, .element = element});
    return valueOperand(
        emit({.op = Op::makeRange, .type = type, .first = ends.value, .second = stepValue.value, .at = opSpan.start}),
        type, span);
}

Operand BodyChecker::membership(const Operand& number, const Operand& interval) {
    const base::Span span = joined(number.span, interval.span);
    const Operand broken = {.kind = OperandKind::error, .span = span};
    if (!isValue(number) || !isValue(interval)) {
        return broken;
    }
    const std::optional<Type> intervalType = typeOf(interval);
    if (!intervalType || !program::isBuilt(*intervalType) || context.program.types.hasParts(*intervalType)) {
        context.report(diagnostics::Kind::mismatchedTypes, interval.span,
                       std::format("`in` tests against an interval or a range, such as `0 .. 10`, but this is {}",
                                   describeOperand(interval)));
        return broken;
    }
    if (!isConstant(number) && !isNumber(number.type)) {
        context.report(diagnostics::Kind::mismatchedTypes, number.span,
                       std::format("`in` tests a number, but this is {}", describe(number.type)));
        return broken;
    }
    const Type element = context.program.types.shape(*intervalType).element;
    // A written whole number by its size too: `-1` against ends of u64 is an i64, a whole past it a u64.
    const auto holds = [&](Type type) {
        return fits(number, type) && (number.kind != OperandKind::wholeNumber || !isWhole(type) ||
                                      (number.whole >= base::BigInteger(program::smallestOf(type)) &&
                                       number.whole <= base::BigInteger::fromUnsigned(program::largestOf(type))));
    };
    Type numberType = number.type;
    if (isConstant(number)) {
        numberType = holds(element)                                                 ? element
                     : number.kind == OperandKind::wholeNumber && !holds(Type::i64) ? Type::u64
                                                                                    : arithmeticType(number, number);
    }
    const program::InstructionId value = materialize(number, numberType);
    const program::InstructionId ends = materialize(interval, *intervalType);
    const Op test =
        context.program.types.shape(*intervalType).kind == program::BuiltKind::range ? Op::inRange : Op::inInterval;
    return valueOperand(emit({.op = test, .type = Type::boolean, .first = value.value, .second = ends.value}),
                        Type::boolean, span);
}

// The left side of an `and`, an `or` or a chain is on the stack; its right side's nodes come next.
void BodyChecker::startShortCircuit(std::uint32_t logicNode) {
    Operand left = pop();
    const parse::NodeKind kind = context.node(logicNode).kind;
    const bool isOr =
        kind == parse::NodeKind::infixOperator && context.tokenKind(logicNode) == lex::TokenKind::orKeyword;
    std::optional<program::InstructionId> value;
    if (kind == parse::NodeKind::chainedComparison) {
        if (left.kind == OperandKind::value && left.chains) {
            value = program::InstructionId{.value = left.id};
        }
    } else if (isValue(left)) {
        value = condition(left);
    }
    if (!value) {
        operands.push_back({.kind = OperandKind::error, .span = left.span});
        return;
    }
    if (context.anyMut) {
        readWaitingVariables();
    }
    emit({.op = isOr ? Op::orStart : Op::andStart, .first = value->value});
    Operand started = left;
    started.kind = OperandKind::shortCircuit;
    operands.push_back(started);
}

Operand BodyChecker::endShortCircuit(const Operand& left, const Operand& right) {
    const base::Span span = joined(left.span, right.span);
    if (left.kind != OperandKind::shortCircuit) {
        return {.kind = OperandKind::error, .span = span};
    }
    const std::optional<program::InstructionId> value = condition(right);
    // The start was emitted, so its end is too, whatever the right side was: the blocks stay matched.
    const program::InstructionId end =
        emit({.op = Op::shortCircuitEnd, .type = Type::boolean, .first = value ? value->value : 0});
    if (!value) {
        return {.kind = OperandKind::error, .span = span};
    }
    return valueOperand(end, Type::boolean, span);
}

// A value that must be true or false: a condition, or a side of `and`, `or` and `not` (docs/design/syntax.md).
std::optional<program::InstructionId> BodyChecker::condition(const Operand& operand) {
    if (operand.kind == OperandKind::error || !isValue(operand)) {
        return std::nullopt;
    }
    if (!fits(operand, Type::boolean)) {
        const std::string_view text = context.textOf(operand.span);
        context.report(diagnostics::Kind::notABool, operand.span,
                       std::format("`{}` is {}, not a bool", text, describeOperand(operand)),
                       {{.text = std::format("compare it, as in `{} != 0`", text)}});
        return std::nullopt;
    }
    return materialize(operand, Type::boolean);
}

// What `[ ]` after an operand holds: a box's label (`Interval[f64]`) or a struct's blanks (`Pair[f64]`), which give a
// type, or the number of a tuple's part; positions, indexing, wait for lists.
Operand BodyChecker::index(base::Span closeSpan) {
    std::vector<Operand> inside;
    while (!operands.empty() && operands.back().kind != OperandKind::indexStart) {
        inside.insert(inside.begin(), pop());
    }
    pop();
    const Operand base = pop();
    const base::Span span = joined(base.span, closeSpan);
    if (base.kind == OperandKind::error) {
        return {.kind = OperandKind::error, .span = span};
    }
    if (typeOf(base) && context.program.types.isTuple(base.type)) {
        return partAt(base, inside, span);
    }
    if (typeOf(base) && context.isPlaceholder(base.type)) {
        context.report(diagnostics::Kind::notAskedFor, span, context.doesntAsk(base.type, "`[ ]`"));
        return {.kind = OperandKind::error, .span = span};
    }
    if (typeOf(base) && context.program.types.isStruct(base.type)) {
        const std::vector<base::NameId>& fields = context.program.types.shape(base.type).names;
        context.report(diagnostics::Kind::noSuchField, span,
                       std::format("a struct's field is read by its name, as in `{}.{}`", context.textOf(base.span),
                                   fields.empty() ? "x" : context.names.text(fields.front())));
        return {.kind = OperandKind::error, .span = span};
    }
    if (base.kind == OperandKind::structWithBlanks) {
        std::vector<LabelPart> parts;
        for (const Operand& part : inside) {
            const bool isType = annotation(part).kind == OperandKind::annotation;
            parts.push_back({.type = isType ? std::optional(part.type) : std::nullopt, .span = part.span});
        }
        const std::optional<Type> kind = context.writtenKind(base.id, base.span, parts);
        return {
            .kind = kind ? OperandKind::type : OperandKind::error, .span = span, .type = kind.value_or(Type::nothing)};
    }
    if (base.kind == OperandKind::type) {
        context.reportNoBlank(base.span);
        return {.kind = OperandKind::error, .span = span};
    }
    if (base.kind != OperandKind::box) {
        context.report(diagnostics::Kind::notBuiltYet, span, "indexing isn't built yet");
        return {.kind = OperandKind::error, .span = span};
    }
    std::vector<LabelPart> parts;
    for (const Operand& part : inside) {
        parts.push_back({.type = part.kind == OperandKind::type ? std::optional(part.type) : std::nullopt,
                         .span = part.span,
                         .broken = part.kind == OperandKind::error});
    }
    const std::optional<Type> type = context.boxType(static_cast<program::BuiltKind>(base.id), base.span, parts);
    if (!type) {
        return {.kind = OperandKind::error, .span = span};
    }
    return {.kind = OperandKind::type, .span = span, .type = *type};
}

Operand BodyChecker::call(std::uint32_t node) {
    std::vector<Operand> arguments;
    while (!operands.empty() && operands.back().kind != OperandKind::callStart) {
        arguments.insert(arguments.begin(), pop());
    }
    pop();
    const Operand callee = pop();
    const base::Span span = joined(callee.kind == OperandKind::method ? callee.writtenParts.front().span : callee.span,
                                   context.nodeSpan(node));
    Operand result = {.kind = OperandKind::error, .span = span};
    switch (callee.kind) {
    case OperandKind::print:
        result = callPrint(callee, arguments);
        break;
    case OperandKind::wrap:
        --wrapDepth;
        result = callWrap(callee, arguments);
        break;
    case OperandKind::maths:
        result = callMaths(callee, arguments, span);
        break;
    case OperandKind::function:
    case OperandKind::method:
        result = callFunction(callee, withReceiver(callee, std::move(arguments)), span);
        break;
    case OperandKind::error:
        break;
    case OperandKind::structWithBlanks:
        result = callFunction(callee, arguments, span);
        break;
    case OperandKind::type:
        if (context.program.types.isStruct(callee.type) && !context.isPlaceholder(callee.type)) {
            const std::uint32_t definition = context.structDefinition(callee.type);
            result =
                callFunction({.kind = OperandKind::function, .span = callee.span, .id = definition}, arguments, span);
            break;
        }
        [[fallthrough]];
    default:
        std::vector<diagnostics::Help> help;
        if (typeOf(callee) && arguments.empty()) {
            help.push_back({.text = "it's a value: take out the `()`"});
        }
        context.report(diagnostics::Kind::notCallable, callee.span, "this can't be called; it isn't a function",
                       std::move(help));
        break;
    }
    if (callee.gives && result.kind != OperandKind::error) {
        // The function was checked against its written type where it was given.
        const Type gives = *callee.gives;
        if (meets(result, gives)) {
            result = valueOperand(widened(result, gives, span), gives, span);
        } else {
            result.kind = OperandKind::error;
        }
    }
    result.span = span;
    return result;
}

void BodyChecker::reportNoParameter(std::string_view function, const Operand& argument) {
    const std::string_view name = context.names.text(*argument.argumentName);
    // From the name up to its value: `x = ` in `sqrt(x = 1)`.
    const base::Span label = {.start = argument.argumentNameSpan.start,
                              .length = argument.span.start.value - argument.argumentNameSpan.start.value};
    context.report(diagnostics::Kind::unknownParameter, argument.argumentNameSpan,
                   std::format("`{}` has no parameter `{}`", function, name),
                   {{.text = std::format("take out `{} =`", name),
                     .fix = diagnostics::Fix{.edits = {{.span = label, .text = ""}}}}});
}

bool BodyChecker::unnamedArguments(std::string_view name, const Operand& callee, const std::vector<Operand>& arguments,
                                   std::size_t count) {
    if (arguments.size() != count) {
        context.report(diagnostics::Kind::wrongArgumentCount, callee.span,
                       std::format("`{}` takes {} argument{}, but was given {}", name, count, count == 1 ? "" : "s",
                                   arguments.size()));
        return false;
    }
    for (const Operand& argument : arguments) {
        if (argument.argumentName) {
            reportNoParameter(name, argument);
            return false;
        }
    }
    return std::ranges::all_of(
        arguments, [&](const Operand& argument) { return argument.kind != OperandKind::error && isValue(argument); });
}

std::optional<std::vector<Type>> BodyChecker::copyKey(const FunctionInfo& called, const OrderedArguments& arguments) {
    const std::optional<std::vector<Type>> blanks = solvedBlanks(called, arguments);
    if (!blanks) {
        return std::nullopt;
    }
    std::vector<Type> key;
    std::size_t next = 0;
    for (std::size_t index = 0; index < arguments.given.size(); ++index) {
        if (!arguments.given[index]) {
            continue;
        }
        const Operand& argument = arguments.values[next++];
        const bool isNumber = argument.kind == OperandKind::wholeNumber || argument.kind == OperandKind::decimalNumber;
        if (called.parameterTypes[index]) {
            key.push_back(*called.parameterTypes[index]);
        } else if (const std::optional<Type> pattern = called.parameterPatterns[index]) {
            key.push_back(context.replaced(*pattern, Context::placeholdersOf(called), *blanks));
        } else if (const std::optional<Type> signature = called.parameterSignatures[index]) {
            if (!typeOf(argument) || !context.program.types.isFunction(argument.type)) {
                return std::nullopt;
            }
            key.push_back(context.withSignature(argument.type, *signature));
        } else if (typeOf(argument) || isNumber) {
            // A written number with nothing to decide its type: an i64 or an f64 (docs/design/functions.md).
            key.push_back(defaultType(argument));
        } else {
            return std::nullopt;
        }
    }
    return key;
}

// A call of itself: a return above settled the type, or the written numbers returned so far settle it now. A filler
// still open gives what the copy it calls gives, so that copy is the one settled.
std::optional<Type> BodyChecker::returnTypeOf(std::uint32_t called) {
    CopyInfo& copied = context.copies[called];
    if (copied.state == BodyState::open && !context.functions[copied.definition].returnWritten && !copied.returnType) {
        CopyInfo& settled = context.copies[copied.fills.value_or(called)];
        if (!settled.returnType) {
            settled.returnType = settled.returnGuess;
        }
        copied.returnType = settled.returnType;
        if (!copied.returnType) {
            holdRecursion(called);
        }
    }
    return copied.returnType;
}

std::optional<Type> BodyChecker::returnTypeOf(std::uint32_t called, const std::vector<Type>& types) {
    const std::optional<Type> given = returnTypeOf(called);
    const CopyInfo& copied = context.copies[called];
    if (!given || copied.parameterTypes == types) {
        return given;
    }
    // With `p: Pair[T]` it may give a `T`, which is no parameter's type.
    const FunctionInfo& definition = context.functions[copied.definition];
    std::vector<Type> from = copied.parameterTypes;
    std::vector<Type> to = types;
    from.append_range(context.blankTypes(definition, copied.parameterTypes, copied.given));
    to.append_range(context.blankTypes(definition, types, copied.given));
    return context.replaced(*given, from, to);
}

// Whether the parameter, of this type, takes the value; a `mut` one only its own type, as it changes the variable.
bool BodyChecker::takes(const FunctionInfo& called, std::size_t parameter, const Operand& value, Type type) const {
    return called.parameterMuts[parameter] ? fits(value, type) : meets(value, type);
}

// An argument its parameter doesn't take; `type` is the parameter's, each blank in it its placeholder.
void BodyChecker::reportWrongArgument(const FunctionInfo& called, std::size_t parameter, const Operand& argument,
                                      Type type) {
    // Clashing tuple names are told as in assigning, the parameter taking the value.
    if (const std::optional<NamesClash> clash = context.namesClash(type, argument.type)) {
        context.report(diagnostics::Kind::partNamesDiffer, argument.span,
                       context.clashMessage(*clash, called.parameterSpans[parameter], argument.span));
        return;
    }
    const std::string_view name = context.nameOf(called);
    std::string wanted = describe(type);
    if (context.isBareStruct(called, type)) {
        wanted = wanted.substr(0, wanted.find('['));
    }
    const std::string takes =
        called.builds ? std::format("`{}` is {}", context.names.text(called.parameterNames[parameter]), wanted)
                      : std::format("`{}` takes {} here", name, wanted);
    std::vector<diagnostics::Help> help;
    if (meets(argument, type)) {
        help.push_back({.text = std::format("`{}` changes it, so nothing is converted", name)});
    }
    context.report(diagnostics::Kind::wrongArgumentType, argument.span,
                   std::format("{}, but this is {}", takes, describeOperand(argument)), std::move(help));
}

Operand BodyChecker::callFunction(const Operand& callee, const std::vector<Operand>& asWritten, base::Span callSpan) {
    const FunctionInfo& called = context.functions[callee.id];
    // A struct built by the fields its parts lend, `Ball(position = p)`, is given each part (docs/design/embedding.md).
    std::optional<std::vector<Operand>> withParts;
    if (called.builds && !called.lends.empty() &&
        !(withParts = withLentFieldsBuilt(called, callee, asWritten, callSpan))) {
        return {.kind = OperandKind::error};
    }
    const std::vector<Operand>& written = withParts ? *withParts : asWritten;
    const std::string_view name = context.nameOf(called);
    const std::size_t count = called.parameterTypes.size();
    if (const std::optional<Operand> named = reportedNamedForAsked(called, written)) {
        return *named;
    }
    const std::optional<OrderedArguments> matched = matchArguments(called, callee, written);
    if (!matched) {
        return {.kind = OperandKind::error};
    }
    const OrderedArguments& arguments = *matched;
    const bool leavesDefaultOut = std::ranges::find(arguments.given, false) != arguments.given.end();
    if (scriptConst && (!called.builds || leavesDefaultOut)) {
        // No body is checked yet, so what the call gives may not be known: told here, never left to the const.
        if (!std::ranges::contains(arguments.values, OperandKind::error, &Operand::kind)) {
            reportCallInConst(callSpan, callee.span);
        }
        return {.kind = OperandKind::error};
    }
    bool fine = !called.signatureBroken;
    std::size_t next = 0;
    for (std::size_t index = 0; index < count; ++index) {
        if (!arguments.given[index]) {
            // A default whose check at the definition told a mistake: the calls leaving it out stay silent.
            fine = fine && !called.brokenDefaults[index];
            continue;
        }
        const Operand& argument = arguments.values[next++];
        const std::optional<Type> parameterType = called.parameterTypes[index];
        if (argument.kind == OperandKind::error || !isValue(argument)) {
            fine = false;
        } else if (!called.signatureBroken && parameterType && !takes(called, index, argument, *parameterType)) {
            reportWrongArgument(called, index, argument, *parameterType);
            fine = false;
        } else if (!called.signatureBroken && !called.builds) {
            const std::optional<std::uint32_t> interface = called.parameterInterfaces[index];
            const std::optional<Type> signature = called.parameterSignatures[index];
            const bool taken = (!interface || takenByInterface(argument, *interface)) &&
                               (!signature || takenBySignature(argument, *signature, called.parameterNames[index]));
            const bool mayChange =
                !taken || !called.parameterMuts[index] || changeableLocal(argument, false, name).has_value();
            fine = fine && taken && mayChange;
        }
    }
    fine = fine && blanksFine(called, arguments);
    if (called.builds && !called.blanks.empty()) {
        return fine ? buildKind(callee, arguments, written, callSpan) : Operand{.kind = OperandKind::error};
    }
    fine = fine && (called.builds || mutArgumentsApart(called, arguments));
    // An uncalled body makes no copy or filler: a call needing one gives a value whose type waits for a call.
    const bool needsCopy =
        leavesDefaultOut ||
        std::ranges::any_of(called.parameterTypes, [](const std::optional<Type>& type) { return !type.has_value(); });
    if (!fine || (uncalledBody && needsCopy)) {
        return {.kind = OperandKind::error};
    }
    if (called.isAsked) {
        // What an interface asks for, in a body that joins no program: only its type matters.
        const Type type = *called.writtenReturnType;
        return type == Type::nothing ? Operand{.kind = OperandKind::nothing}
                                     : valueOperand(emit({.op = Op::call, .type = type}), type, {});
    }
    if (called.builds && !leavesDefaultOut) {
        return buildStruct(called, arguments.values);
    }
    const std::vector<Type> key = copyKey(called, arguments).value();
    const std::optional<std::uint32_t> made =
        context.copyFor(callee.id, key, callSpan, copy, leavesDefaultOut ? arguments.given : std::vector<bool>{});
    if (!made) {
        // Each copy asks for a bigger one: a tuple growing at every call (docs/design/functions.md).
        context.report(diagnostics::Kind::copiesTooDeep, callSpan,
                       std::format("`{}` keeps asking for a bigger copy of itself: {} deep", name,
                                   context.checkOptions.maxCopyDepth));
        return {.kind = OperandKind::error};
    }
    const std::uint32_t copied = *made;
    const std::optional<Type> given = returnTypeOf(copied, key);
    if (!given) {
        return {.kind = OperandKind::error};
    }
    std::vector<bool> muts;
    for (std::size_t index = 0; index < count; ++index) {
        if (arguments.given[index]) {
            muts.push_back(called.parameterMuts[index]);
        }
    }
    if (std::ranges::contains(muts, true)) {
        readWaitingVariables();
    }
    std::vector<program::InstructionId> values;
    for (std::size_t index = 0; index < arguments.values.size(); ++index) {
        const Operand& argument = arguments.values[index];
        values.push_back(muts[index] ? addressOf(argument) : widened(argument, key[index], argument.span));
    }
    const auto firstArgument = static_cast<std::uint32_t>(context.program.arguments.size());
    context.program.arguments.insert(context.program.arguments.end(), values.begin(), values.end());
    const Type returns = *given;
    const program::InstructionId result = emit({.op = Op::call,
                                                .type = returns,
                                                .first = context.copies[copied].function.value,
                                                .second = firstArgument,
                                                .at = callee.span.start});
    if (returns == Type::nothing) {
        return {.kind = OperandKind::nothing};
    }
    return valueOperand(result, returns, {});
}

} // namespace check
