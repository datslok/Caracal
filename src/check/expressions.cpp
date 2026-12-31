#include "check/checker.h"

#include "check/folding.h"
#include "runtime/runtime.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <format>
#include <limits>
#include <numbers>
#include <optional>
#include <stdexcept>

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

// `+`, `-`, `*` and `/`, which each decimal type has of its own.
template <typename Decimal>
Decimal foldPlain(Op operation, Decimal a, Decimal b) {
    switch (operation) {
    case Op::add:
        return a + b;
    case Op::subtract:
        return a - b;
    case Op::multiply:
        return a * b;
    default:
        return a / b;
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

// `/`, `//` and `%`, and their `=` forms.
bool isDivision(lex::TokenKind op) {
    const Op operation = arithmeticOp(op);
    return operation == Op::divide || operation == Op::floorDivide || operation == Op::remainder;
}

} // namespace

double foldDecimal(Op operation, double a, double b) {
    switch (operation) {
    case Op::floorDivide:
        return runtime::caracalFloorDivide(a, b);
    case Op::remainder:
        return runtime::caracalRemainder(a, b);
    default:
        return foldPlain(operation, a, b);
    }
}

float foldDecimal(Op operation, float a, float b) {
    switch (operation) {
    case Op::floorDivide:
        return runtime::caracalFloorDivideF32(a, b);
    case Op::remainder:
        return runtime::caracalRemainderF32(a, b);
    default:
        return foldPlain(operation, a, b);
    }
}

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

base::BigInteger goneRoundInto(const base::BigInteger& number, Type type) {
    // Shifting up and back down drops the bits the type doesn't have, copying the sign's into a signed one.
    const unsigned unused = 64 - program::bitsOf(type);
    const std::uint64_t top = number.lowBits() << unused;
    return isUnsigned(type) ? base::BigInteger::fromUnsigned(top >> unused)
                            : base::BigInteger(static_cast<std::int64_t>(top) >> unused);
}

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
           operand.kind == OperandKind::writtenInterval || operand.kind == OperandKind::writtenList ||
           operand.kind == OperandKind::writtenChoice;
}

bool isEmptyList(const Operand& operand) {
    return operand.kind == OperandKind::writtenList && operand.type == Type::nothing;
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
    noteStandIns(instruction.type, id, std::nullopt);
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

// A field's default reading a name both an earlier field and the script's (the user's choice, Dec 10 2026: no name
// hides another, docs/design/structs.md).
diagnostics::Reported BodyChecker::reportAmbiguousField(base::NameId name, base::Span span) {
    const BindingKind kind = context.scopes.find(name).kind;
    const std::string_view what = kind == BindingKind::constant   ? "const"
                                  : kind == BindingKind::function ? "function"
                                                                  : "name";
    return context.reportError(
        diagnostics::Kind::ambiguousName, span,
        std::format("`{}` is both a field of `{}` and the script's {}, so the {} can't tell which",
                    context.names.text(name), context.names.text(info->name), what, checking ? "check" : "default"),
        {{.text = "rename one of them"}});
}

Operand BodyChecker::resolve(base::NameId name, base::Span span) {
    const auto clash = std::ranges::find(clashingParameters, name, &std::pair<base::NameId, ErrorCause>::first);
    if (clash != clashingParameters.end()) {
        return Operand::broken(clash->second, span);
    }
    if (std::ranges::contains(fieldsOutOfReach, name)) {
        return Operand::broken(reportAmbiguousField(name, span), span);
    }
    Binding binding = context.scopes.find(name);
    if (binding.kind == BindingKind::partial) {
        const Partial partial = context.scopes.partial(binding.id);
        if (partial.joinedWhenUsed.empty()) {
            return Operand::broken(reportNotAfterIf(partial, context.names.text(name), span), span);
        }
        binding = joinBranches(name, partial.ifAt, partial.joinedWhenUsed);
        context.scopes.replacePartial(name, binding);
    }
    switch (binding.kind) {
    case BindingKind::local: {
        const program::LocalId local{.value = binding.id};
        if (const auto broken = brokenLocals.find(local.value); broken != brokenLocals.end()) {
            return Operand::broken(broken->second, span);
        }
        noteNamed(local.value, span);
        // A look at a field stands for the field, as if it were written out.
        if (const auto look = looks.find(local.value); look != looks.end() && look->second.local != local.value) {
            Operand looked = readPlaceAt(look->second, body().locals[local].type, span);
            looked.byLook = true;
            return looked;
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
    case BindingKind::windowFunction:
        return {.kind = OperandKind::windowFunction, .span = span, .id = binding.id};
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
        return Operand::broken(context.reportInterfaceAsType(span), span);
    case BindingKind::constant: {
        // One not worked out is in a loop of consts, already reported.
        const ConstInfo& constInfo = context.constants[binding.id];
        if (!constInfo.value) {
            return Operand::broken(constInfo.loopTold.value(), span);
        }
        if (constInfo.value->kind == OperandKind::error) {
            return Operand::broken(causeOf(*constInfo.value), span);
        }
        Operand used = constUsed(*constInfo.value, span);
        used.constName = span;
        return used;
    }
    case BindingKind::broken:
        return Operand::broken(binding.cause.value(), span);
    case BindingKind::partial:
    case BindingKind::none:
        break;
    }
    return undefined(name, span);
}

// A name defined nowhere in reach, told by what it most likely is: an error operand, or for Python's `True` and
// `False`, told, the bool meant.
Operand BodyChecker::undefined(base::NameId name, base::Span span) {
    if (const std::optional<diagnostics::Reported> later = reportedLaterParameter(name, span)) {
        return Operand::broken(*later, span);
    }
    const std::optional<ScriptVariable>& scriptVariable = context.scriptVariables[name.value];
    if (scriptConst && scriptVariable) {
        return Operand::broken(context.reportError(diagnostics::Kind::notConstant, span,
                                                   knownOnlyRunning(context.names.text(name), "the script's variable")),
                               span);
    }
    // In a method, a name its struct has too is its own, `self.` forgotten, rather than the script's variable.
    if (info != nullptr && info->methodOf) {
        if (std::optional<diagnostics::Help> lone = lonePart(name, span)) {
            return Operand::broken(context.reportUnknown(name, span, std::move(lone)), span);
        }
    }
    if (info != nullptr && scriptVariable) {
        return Operand::broken(reportScriptVariable(name, span, *scriptVariable), span);
    }
    if (const std::string_view text = context.names.text(name); text == "True" || text == "False") {
        // Python's spelling: told, then taken as meant, so the fix is sure (docs/design/names.md).
        const std::string written = text == "True" ? "true" : "false";
        context.report(diagnostics::Kind::unknownName, span, std::format("`{}` isn't defined", text),
                       {{.text = std::format("write `{}`", written),
                         .fix = diagnostics::Fix{.sureness = diagnostics::Sureness::sure,
                                                 .edits = {{.span = span, .text = written}}}}});
        return boolOperand(text == "True", span);
    }
    std::optional<diagnostics::Help> meant = meantInstead(name, span);
    if (!meant) {
        if (const std::optional<diagnostics::Reported> colon = reportedMissingColon(name, span)) {
            return Operand::broken(*colon, span);
        }
    }
    return Operand::broken(context.reportUnknown(name, span, std::move(meant)), span);
}

// The type written after a name's colon, and the `slice` or `look` before it, if any: only a list has slices.
Operand BodyChecker::annotationAt(std::uint32_t node) {
    Operand declared = annotation(pop());
    lex::TokenIndex word = {.value = context.node(node).token.value + 1};
    const auto isAt = [&](lex::TokenKind kind) { return context.tokens.tokens[word].kind() == kind; };
    // One `mut` before it was told by the parser, and so was a `slice` beside `look`.
    while (isAt(lex::TokenKind::mutKeyword) ||
           (isAt(lex::TokenKind::sliceKeyword) &&
            context.tokens.tokens[lex::TokenIndex{.value = word.value + 1}].kind() == lex::TokenKind::lookKeyword)) {
        ++word.value;
    }
    if (declared.kind == OperandKind::annotation && isAt(lex::TokenKind::lookKeyword)) {
        declared.look = word;
        return declared;
    }
    if (declared.kind != OperandKind::annotation || !isAt(lex::TokenKind::sliceKeyword)) {
        return declared;
    }
    if (const std::optional<ErrorCause> told = refuseSliceOf(context, declared.type, declared.span)) {
        return Operand::broken(*told, declared.span);
    }
    declared.slice = word;
    return declared;
}

Operand BodyChecker::annotation(const Operand& type) {
    switch (type.kind) {
    case OperandKind::type:
        return {.kind = OperandKind::annotation, .span = type.span, .type = type.type};
    case OperandKind::box:
        return Operand::broken(context.reportBareBox(static_cast<program::BuiltKind>(type.id), type.span), type.span);
    case OperandKind::structWithBlanks:
        return Operand::broken(context.reportBareStruct(type.id, type.span), type.span);
    case OperandKind::error:
        return Operand::broken(causeOf(type), type.span);
    default:
        return Operand::broken(
            context.reportError(diagnostics::Kind::notAType, type.span, "expected a type, such as i64 or f64"),
            type.span);
    }
}

std::expected<void, ErrorCause> BodyChecker::isValue(const Operand& operand) {
    switch (operand.kind) {
    case OperandKind::value:
    case OperandKind::local:
    case OperandKind::wholeNumber:
    case OperandKind::decimalNumber:
    case OperandKind::writtenInterval:
    case OperandKind::writtenChoice:
        return {};
    case OperandKind::writtenTuple:
        if (hasNoType(operand)) {
            return std::unexpected(reportUnsaidStruct(operand));
        }
        return {};
    case OperandKind::writtenList:
        if (operand.clashes) {
            return std::unexpected(reportElementClash(operand.writtenParts));
        }
        if (isEmptyList(operand)) {
            const Operand* empty = &operand;
            while (isEmptyList(*empty) && !empty->writtenParts.empty()) {
                empty = &empty->writtenParts.front();
            }
            if (!isEmptyList(*empty)) {
                return isValue(*empty);
            }
            return std::unexpected(
                context.reportError(diagnostics::Kind::listTypeUnknown, empty->span,
                                    "this empty list's type is unknown; write it, as in `xs: List[f64] = []`"));
        }
        return {};
    case OperandKind::nothing:
        return std::unexpected(
            context.reportError(diagnostics::Kind::noValue, operand.span, "this call gives no value"));
    case OperandKind::function:
    case OperandKind::print:
    case OperandKind::wrap:
    case OperandKind::maths:
    case OperandKind::windowFunction:
        return std::unexpected(
            context.reportError(diagnostics::Kind::notAValue, operand.span,
                                std::format("`{}` is a function, not a value", context.textOf(operand.span)),
                                {{.text = "call it with `()`"}}));
    case OperandKind::method:
        return std::unexpected(reportUncalledMethod(operand));
    case OperandKind::listMethod:
        return std::unexpected(
            context.reportError(diagnostics::Kind::notAValue, operand.span,
                                std::format("`{}` is a method, not a value", context.textOf(operand.span)),
                                {{.text = "call it with `()`"}}));
    case OperandKind::type:
    case OperandKind::structWithBlanks:
    case OperandKind::box:
        return std::unexpected(
            context.reportError(diagnostics::Kind::notAValue, operand.span,
                                std::format("`{}` is a type, not a value", context.textOf(operand.span))));
    case OperandKind::error:
        return std::unexpected(causeOf(operand));
    default:
        throw std::logic_error("a value asked of what the parser never gives as one");
    }
}

// `s := Stack()`: no field given, or only empty lists, so nothing says what it holds; or which of its blanks, the `V`
// of a `Table([1])`.
diagnostics::Reported BodyChecker::reportUnsaidStruct(const Operand& made) {
    const program::BuiltType shape = context.program.types.shape(made.type);
    const FunctionInfo& info = context.functions[shape.definition];
    const auto unsaid = std::ranges::find(shape.blankTypes, context.unsaid.value());
    const std::size_t index = static_cast<std::size_t>(unsaid - shape.blankTypes.begin());
    const std::string_view name = context.names.text(info.name);
    const std::string what = info.blanks.size() == 1 ? std::format("this `{}` holds", name)
                                                     : std::format("`{}` is in this `{}`",
                                                                   context.names.text(info.blanks[index].name), name);
    return context.reportError(
        diagnostics::Kind::listTypeUnknown, made.span,
        std::format("nothing says what {}; write it, as in `{}(...)`", what, context.exampleKind(shape.definition)));
}

// Each a value, checked in order until one isn't: then its cause, the later ones unchecked.
std::expected<void, ErrorCause> BodyChecker::areValues(std::initializer_list<const Operand*> operands) {
    for (const Operand* operand : operands) {
        if (const std::expected<void, ErrorCause> value = isValue(*operand); !value) {
            return value;
        }
    }
    return {};
}

std::optional<Type> BodyChecker::typeOf(const Operand& operand) const {
    switch (operand.kind) {
    case OperandKind::value:
    case OperandKind::local:
    case OperandKind::writtenInterval:
    case OperandKind::writtenChoice:
        return operand.type;
    case OperandKind::writtenTuple:
    case OperandKind::writtenList:
        return hasNoType(operand) ? std::nullopt : std::optional(operand.type);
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
    case OperandKind::writtenList: {
        if (!context.program.types.isList(type)) {
            return false;
        }
        const Type element = context.program.types.shape(type).element;
        // Alone it may hold what a given type doesn't take, `(n, 0.5)` beside `(0.5, 1)`.
        return operand.type == type ||
               std::ranges::all_of(operand.writtenParts, [&](const Operand& part) { return fits(part, element); });
    }
    default:
        return context.fitsExceptNames(operand.type, type);
    }
}

std::string BodyChecker::describe(Type type) const {
    return context.describe(type);
}

std::string BodyChecker::describeOperand(const Operand& operand) const {
    if (operand.isAlone) {
        return describeOperand(operand.writtenParts.front());
    }
    switch (operand.kind) {
    case OperandKind::wholeNumber:
        return "a whole number";
    case OperandKind::decimalNumber:
        return "a decimal";
    case OperandKind::writtenChoice:
        return describeOperand(decidingNumber(operand));
    case OperandKind::writtenTuple:
        if (context.program.types.isStruct(operand.type)) {
            return hasNoType(operand)
                       ? std::format("a `{}`", context.names.text(context.program.types.shape(operand.type).structName))
                       : describe(operand.type);
        }
        return "a tuple " + writtenTupleName(operand, static_cast<std::size_t>(context.checkOptions.maxTypeDepth));
    case OperandKind::writtenList:
        if (operand.clashes) {
            return "a list of different types";
        }
        if (isEmptyList(operand)) {
            return operand.writtenParts.empty() ? "an empty list" : "a list of empty lists";
        }
        // A written whole number goes where a decimal is expected, so one decimal among them makes them decimals.
        if (!isAllNumbers(operand) || program::isBuilt(context.program.types.shape(operand.type).element)) {
            return describe(operand.type);
        }
        return isDecimal(operand.type) || isDecimal(context.program.types.shape(operand.type).element)
                   ? "a list of decimals"
                   : "a list of whole numbers";
    case OperandKind::nothing:
        return "nothing";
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

diagnostics::Reported BodyChecker::reportTooLarge(base::Span span, Type type) {
    return context.reportError(diagnostics::Kind::numberDoesntFit, span,
                               std::format("`{}` is too large for {}; the largest is about {}", context.textOf(span),
                                           describe(type), type == Type::f32 ? "3.4e38" : "1.8e308"));
}

// A whole number may be any size until it meets a decimal; then it must fit one (docs/design/numbers.md).
std::optional<diagnostics::Reported> BodyChecker::reportTooLargeForF64(std::initializer_list<const Operand*> numbers) {
    for (const Operand* number : numbers) {
        if (number->kind == OperandKind::wholeNumber && std::isinf(asDouble(*number))) {
            return reportTooLarge(number->span, Type::f64);
        }
    }
    return std::nullopt;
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

std::optional<diagnostics::Reported> BodyChecker::reportIfOutside(const Operand& operand, Type type,
                                                                  std::vector<diagnostics::Help> help) {
    const auto written = [&] {
        const std::string_view text = context.textOf(operand.span);
        return operand.inConstTuple ? std::format("{} in `{}`", operand.whole.toString(), text)
                                    : std::format("`{}`", text);
    };
    if (operand.whole < base::BigInteger(program::smallestOf(type))) {
        return context.reportError(diagnostics::Kind::numberDoesntFit, operand.span,
                                   std::format("{} is too small for {}; the smallest is {}", written(), describe(type),
                                               program::smallestOf(type)),
                                   std::move(help));
    }
    if (operand.whole > base::BigInteger::fromUnsigned(program::largestOf(type))) {
        return context.reportError(diagnostics::Kind::numberDoesntFit, operand.span,
                                   std::format("{} is too large for {}; the largest is {}", written(), describe(type),
                                               program::largestOf(type)),
                                   std::move(help));
    }
    return std::nullopt;
}

// `wrap(formula)` gives the formula's value: its sums went round as they were emitted. A variable is read, so that
// `wrap(x) = 5` changes nothing; a written number stays one.
Operand BodyChecker::callWrap(const Operand& callee, const std::vector<Operand>& arguments) {
    if (const std::expected<void, ErrorCause> fine = unnamedArguments("wrap", callee, arguments, 1); !fine) {
        return Operand::broken(fine.error());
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
    Operand round = operand;
    round.whole = goneRoundInto(operand.whole, type);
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
        {
            const program::InstructionId read = emit({.op = Op::readLocal, .type = operand.type, .first = operand.id});
            noteWaitingRead(operand.id, read);
            return read;
        }
    case OperandKind::writtenTuple:
        if (!operand.given.empty()) {
            if (operand.fromConst && !inConst && type != operand.type) {
                tryDefaultsOfConst(operand, type);
            }
            return buildWritten(operand, type);
        }
        // A struct, `Pair(3, 1)` made a Pair[i64] once met, is built as any, its checks run.
        if (context.program.types.isStruct(type)) {
            const FunctionInfo& built = context.functions[context.structDefinition(type)];
            const std::uint32_t begin = nextInstruction();
            const program::InstructionId made{.value = buildStruct(built, operand.writtenParts, operand.span).id};
            // Its own kind was checked where the const is defined.
            if (operand.fromConst && type != operand.type) {
                noteConstChecks(workOutFrom(begin), operand.span);
            }
            return made;
        }
        return makeTuple(operand.writtenParts, type);
    case OperandKind::writtenChoice:
        makeWrittenChoice(operand, type);
        return {.value = operand.id};
    case OperandKind::writtenInterval: {
        const Type element = context.program.types.shape(type).element;
        const program::InstructionId start = materialize(operand.writtenParts[0], element);
        const program::InstructionId end = materialize(operand.writtenParts[1], element);
        return makeInterval(operand.id, start, end, type);
    }
    case OperandKind::writtenList:
        return makeList(operand.writtenParts, type, operand.span);
    default:
        // A tuple taking another's names, or dropping them, is the same value: LLVM's struct has no names.
        return {.value = operand.id};
    }
}

Operand BodyChecker::prefix(std::uint32_t node, const Operand& operand) {
    const lex::TokenKind op = context.tokenKind(node);
    const base::Span span = joined(context.nodeSpan(node), operand.span);
    if (const std::expected<void, ErrorCause> value = isValue(operand); !value) {
        return Operand::broken(value.error(), span);
    }
    if (op == lex::TokenKind::notKeyword) {
        const std::expected<program::InstructionId, ErrorCause> value = condition(operand);
        if (!value) {
            return Operand::broken(value.error(), span);
        }
        return valueOperand(emit({.op = Op::logicalNot, .type = Type::boolean, .first = value->value}), Type::boolean,
                            span);
    }
    if (op == lex::TokenKind::minus && structAmong({operand})) {
        return ownOperator(op, context.nodeSpan(node), {operand});
    }
    if (!isConstant(operand) && !isNumber(operand.type)) {
        return Operand::broken(context.reportError(diagnostics::Kind::mismatchedTypes, operand.span,
                                                   std::format("`{}` takes a number, but this is {}", operatorText(op),
                                                               describeOperand(operand))),
                               span);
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
        return Operand::broken(
            context.reportError(diagnostics::Kind::mismatchedTypes, span,
                                std::format("{} can't be negative; {}", describe(operand.type), instead)),
            span);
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
    if (const std::expected<void, ErrorCause> values = areValues({&left, &right}); !values) {
        return Operand::broken(values.error(), span);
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
            return Operand::broken(context.reportError(diagnostics::Kind::mismatchedTypes, side->span,
                                                       std::format("`{}` takes numbers, but this is {}",
                                                                   operatorText(op), describe(side->type))),
                                   span);
        }
    }
    if (!meets(left, type) || !meets(right, type)) {
        return Operand::broken(context.reportError(diagnostics::Kind::mismatchedTypes, opSpan,
                                                   std::format("`{}` can't mix {} and {}", operatorText(op),
                                                               describeOperand(left), describeOperand(right))),
                               span);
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
// expected or a struct where a tuple with its fields is (the user's rules, docs/design/numbers.md and
// struct-as-tuple.md), the parts of a tuple and of a list written in place alike.
bool BodyChecker::meets(const Operand& value, Type type, StructAs structs) const {
    if (fits(value, type)) {
        return true;
    }
    if (value.kind == OperandKind::writtenList) {
        return context.program.types.isList(type) && std::ranges::all_of(value.writtenParts, [&](const Operand& part) {
                   return meets(part, context.program.types.shape(type).element, structs);
               });
    }
    if (value.kind != OperandKind::writtenTuple || context.fieldsAsTuple(value.type, type)) {
        return typeOf(value) && context.widens(value.type, type, structs);
    }
    const std::optional<std::vector<Type>> parts = partTypesAs(value, type);
    return parts && !context.namesClash(value.type, type) &&
           std::ranges::equal(value.writtenParts, *parts,
                              [&](const Operand& part, Type partType) { return meets(part, partType, structs); });
}

// The value as one of the type it meets, a typed whole number converted to the decimal as `->` converts it, a struct
// read field by field.
program::InstructionId BodyChecker::widened(const Operand& value, Type type, base::Span at) {
    const std::optional<Type> own = typeOf(value);
    const std::optional<std::vector<std::uint32_t>> fields = own ? context.fieldsAsTuple(*own, type) : std::nullopt;
    // A written tuple's or list's parts are each widened as it is made; a written struct is built first, its checks
    // run.
    if ((value.kind == OperandKind::writtenTuple && !fields) || value.kind == OperandKind::writtenList ||
        fits(value, type)) {
        return materialize(value, type);
    }
    const program::InstructionId whole = materialize(value, value.type);
    if (!context.program.types.isTuple(type)) {
        return emit({.op = Op::convert, .type = type, .first = whole.value, .at = at.start});
    }
    if (holdsList(value) && (placeOfList(value) || elementPlace(value))) {
        return widenedLook(whole, value.type, type, at);
    }
    const std::vector<Type> partTypes = context.program.types.shape(value.type).parts;
    std::vector<Operand> parts;
    for (std::uint32_t part = 0; part < partTypes.size(); ++part) {
        const std::uint32_t from = fields ? (*fields)[part] : part;
        const program::InstructionId read =
            emit({.op = Op::tuplePart, .type = partTypes[from], .first = whole.value, .second = from});
        parts.push_back(valueOperand(read, partTypes[from], at));
    }
    return makeTuple(parts, type);
}

// A tuple holding a list, which a variable or a list keeps, as another tuple type: its other parts converted, the lists
// only looked at.
program::InstructionId BodyChecker::widenedLook(program::InstructionId whole, Type from, Type to, base::Span at) {
    const std::vector<Type> fromParts = context.program.types.shape(from).parts;
    const std::vector<Type> toParts = context.program.types.shape(to).parts;
    std::vector<program::InstructionId> values;
    for (std::uint32_t part = 0; part < fromParts.size(); ++part) {
        const program::InstructionId read =
            emit({.op = Op::tuplePart, .type = fromParts[part], .first = whole.value, .second = part});
        if (!context.program.types.holdsList(fromParts[part])) {
            values.push_back(widened(valueOperand(read, fromParts[part], at), toParts[part], at));
        } else if (context.fitsExceptNames(fromParts[part], toParts[part])) {
            values.push_back(read);
        } else {
            values.push_back(widenedLook(read, fromParts[part], toParts[part], at));
        }
    }
    const program::InstructionId made = makeTupleOf(values, to);
    body().instructions[made].second = 1;
    return made;
}

/*
 * `value -> Type` (docs/design/numbers.md): whole to whole, whole to decimal and decimal to decimal; a decimal never
 * to a whole number, which says how it rounds; to its own type quietly. A written number takes the type, checked as
 * any written number is.
 */
Operand BodyChecker::convert(base::Span arrowSpan, const Operand& value, const Operand& target) {
    const base::Span span = joined(value.span, target.span);
    if (value.kind == OperandKind::type) {
        return Operand::broken(context.reportFunctionType(span), span);
    }
    // Both told, the value's first: its cause is kept.
    const Operand type = annotation(target);
    const std::expected<void, ErrorCause> isOne = isValue(value);
    if (!isOne) {
        return Operand::broken(isOne.error(), span);
    }
    if (type.kind != OperandKind::annotation) {
        return Operand::broken(causeOf(type), span);
    }
    const Type to = target.type;
    if (context.isPlaceholder(to) && !fits(value, to)) {
        return Operand::broken(
            context.reportError(
                diagnostics::Kind::cantConvert, target.span,
                std::format("`->` can't turn {} into any {}", describeOperand(value), context.textOf(target.span)),
                isConstant(value) ? std::vector{context.askHelp(to, value.kind == OperandKind::wholeNumber
                                                                        ? "writtenWhole -> ThisType"
                                                                        : "writtenDecimal -> ThisType")}
                                  : std::vector<diagnostics::Help>{}),
            span);
    }
    if (!isNumber(to) && !(context.isPlaceholder(to) && isConstant(value))) {
        return Operand::broken(
            context.reportError(
                diagnostics::Kind::cantConvert, target.span,
                std::format("`->` turns a number into another number type, but this is {}", describe(to))),
            span);
    }
    if (!isConstant(value) && !isNumber(value.type)) {
        return Operand::broken(context.reportError(diagnostics::Kind::cantConvert, value.span,
                                                   std::format("`->` turns a number into another type, but this is {}",
                                                               describe(value.type))),
                               span);
    }
    const bool fromDecimal = value.kind == OperandKind::decimalNumber || isDecimal(value.type);
    if (fromDecimal && isWhole(to)) {
        const std::string_view text = context.textOf(value.span);
        return Operand::broken(
            context.reportError(
                diagnostics::Kind::cantConvert, span, "`->` doesn't turn a decimal into a whole number",
                {{.text = std::format("say how it rounds: `floor({0})`, `round({0})` or `trunc({0})`", text)}}),
            span);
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
        return Operand::broken(context.reportError(diagnostics::Kind::divisionByZero, right.span, "division by zero"));
    }
    if (whole && operation != Op::divide) {
        base::BigInteger result = foldWhole(operation, left.whole, right.whole);
        if (result.bitLength() > static_cast<std::uint32_t>(context.options.wholeNumberBits)) {
            return tooLargeToWorkOut(joined(left.span, right.span));
        }
        return {.kind = OperandKind::wholeNumber, .whole = std::move(result), .fromConst = fromConst};
    }
    if (const std::optional<diagnostics::Reported> tooLarge = reportTooLargeForF64({&left, &right})) {
        return Operand::broken(*tooLarge);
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

// `chainSoFar`, only where the left side has lengths to look at (hasLengths): as listComparison takes it.
Operand BodyChecker::comparison(lex::TokenKind op, base::Span opSpan, const Operand& left, const Operand& right,
                                std::optional<program::InstructionId> chainSoFar) {
    const base::Span span = joined(left.span, right.span);
    const auto isList = [&](const Operand& side) { return typeOf(side) && context.program.types.isList(side.type); };
    if (isList(left) || isList(right)) {
        return listComparison(op, opSpan, left, right, chainSoFar);
    }
    if (const std::expected<void, ErrorCause> values = areValues({&left, &right}); !values) {
        return Operand::broken(values.error(), span);
    }
    // `p == grow(p)`, a list inside `p`: it may have moved since the line read it.
    for (const Operand* side : {&left, &right}) {
        if (const std::optional<ErrorCause> told = refuseChangedUnread(*side)) {
            return Operand::broken(*told, span);
        }
    }
    for (const Operand* side : {&left, &right}) {
        if (typeOf(*side) && context.program.types.isTuple(side->type)) {
            return tupleComparison(op, opSpan, left, right, chainSoFar);
        }
    }
    const Operand first = metBy(left, right);
    const Operand second = metBy(right, first);
    if (structAmong({left, right})) {
        return isEquality(op) ? structComparison(op, opSpan, first, second)
                              : orderComparison(op, opSpan, first, second);
    }
    if (first.kind != left.kind || second.kind != right.kind) {
        return comparison(op, opSpan, first, second);
    }
    for (const Operand* side : {&left, &right}) {
        if (isEquality(op) && typeOf(*side) && program::isBuilt(side->type)) {
            // Intervals' and ranges' equality waits for its decision (ROADMAP.md, the intervals' step).
            const program::BuiltKind kind = context.program.types.shape(side->type).kind;
            const std::string_view compared = kind == program::BuiltKind::interval ? "intervals"
                                              : kind == program::BuiltKind::range  ? "ranges"
                                                                                   : "functions";
            return Operand::broken(context.reportError(diagnostics::Kind::notBuiltYet, span,
                                                       std::format("comparing {} isn't built yet", compared)),
                                   span);
        }
        if (!isEquality(op) && !isConstant(*side) && !isNumber(side->type)) {
            return Operand::broken(context.reportError(diagnostics::Kind::mismatchedTypes, side->span,
                                                       std::format("`{}` takes numbers, but this is {}",
                                                                   operatorText(op), describe(side->type))),
                                   span);
        }
    }
    const Type leftType = comparedType(left, right);
    const Type rightType = comparedType(right, left);
    // Numbers of any two types compare by their true values (the user's rule, docs/design/comparisons.md).
    const bool mixable = leftType == rightType || (isNumber(leftType) && isNumber(rightType));
    if (!mixable || !fits(left, leftType) || !fits(right, rightType)) {
        return Operand::broken(context.reportError(diagnostics::Kind::mismatchedTypes, opSpan,
                                                   std::format("`{}` can't mix {} and {}", operatorText(op),
                                                               describeOperand(left), describeOperand(right))),
                               span);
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

// Whether the chain ending at this node is the left side of one more comparison, whose right side starts just after it.
bool BodyChecker::chainGoesOn(std::uint32_t node) const {
    const auto next = std::ranges::lower_bound(shortCircuitStarts, std::pair(node + 1, std::uint32_t{0}));
    return next != shortCircuitStarts.end() && next->first == node + 1 &&
           context.node(next->second).kind == parse::NodeKind::chainedComparison;
}

// `a < b < c < d` is `a < b and (b < c and c < d)`, each side worked out once: the left side is the shortCircuit
// already started. Lists by `<`, and tuples holding them, start it only once `c` is worked out and its length looked
// at.
Operand BodyChecker::chainedComparison(std::uint32_t node, const Operand& left, const Operand& right) {
    const lex::TokenKind op = context.tokenKind(node);
    const base::Span opSpan = context.nodeSpan(node);
    if (left.kind != OperandKind::shortCircuit) {
        // Its start failed, as an error.
        return Operand::broken(causeOf(left), joined(left.span, right.span));
    }
    Operand middle = valueOperand({.value = left.chainRight}, left.chainType, left.span);
    Operand chain = left;
    if (const Operand* side = chainedSide(chain)) {
        middle = *side;
    } else if (left.chainKind != OperandKind::value) {
        middle = {.kind = left.chainKind,
                  .span = left.chainSpan,
                  .type = left.chainType,
                  .whole = left.whole,
                  .decimal = left.decimal,
                  .decimalF32 = left.decimalF32,
                  .tooLargeForF32 = left.tooLargeForF32,
                  .writtenParts = left.chainParts};
    }
    if (left.startsLater) {
        Operand whole = comparison(op, opSpan, middle, right, program::InstructionId{.value = left.id});
        whole.span = joined(left.span, right.span);
        return whole;
    }
    const Operand compared = comparison(op, opSpan, middle, right);
    const bool isAnswer = compared.kind == OperandKind::value;
    Operand result;
    if (isAnswer && chainGoesOn(node)) {
        result = valueOperand({.value = compared.id}, Type::boolean, joined(left.span, right.span));
        result.openStarts = left.openStarts + 1;
    } else {
        result = endShortCircuit(left, compared);
        for (std::uint32_t start = 0; start < left.openStarts; ++start) {
            result.id =
                emit({.op = Op::shortCircuitEnd, .type = Type::boolean, .first = isAnswer ? result.id : 0}).value;
        }
    }
    if (isAnswer) {
        result.chains = true;
        result.chainRight = compared.chainRight;
        result.chainType = compared.chainType;
        result.chainKind = compared.chainKind;
        result.chainSpan = compared.chainSpan;
        result.chainParts = compared.chainParts;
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
    if (const std::expected<void, ErrorCause> values = areValues({&left, &right}); !values) {
        return Operand::broken(values.error(), span);
    }
    for (const Operand* side : {&left, &right}) {
        if (!isConstant(*side) && !isNumber(side->type)) {
            return Operand::broken(context.reportError(diagnostics::Kind::mismatchedTypes, side->span,
                                                       std::format("an interval's ends are numbers, but this is {}",
                                                                   describe(side->type))),
                                   span);
        }
    }
    const Type element = arithmeticType(left, right);
    if (!meets(left, element) || !meets(right, element)) {
        return Operand::broken(
            context.reportError(diagnostics::Kind::mismatchedTypes, opSpan,
                                std::format("an interval's two ends have one type, but these are {} and {}",
                                            describeOperand(left), describeOperand(right)),
                                {{.text = "convert one or both with `->`, so they have one type"}}),
            span);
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
    if (const std::expected<void, ErrorCause> values = areValues({&interval, &step}); !values) {
        return Operand::broken(values.error(), span);
    }
    const std::optional<Type> intervalType = typeOf(interval);
    if (!intervalType || !program::isBuilt(*intervalType) ||
        context.program.types.shape(*intervalType).kind != program::BuiltKind::interval) {
        return Operand::broken(
            context.reportError(
                diagnostics::Kind::mismatchedTypes, interval.span,
                std::format("`by` makes a range from an interval, such as `0 .. 10 by 2`, but this is {}",
                            describeOperand(interval))),
            span);
    }
    if (!isConstant(step) && !isNumber(step.type)) {
        return Operand::broken(
            context.reportError(diagnostics::Kind::mismatchedTypes, step.span,
                                std::format("a range's step is a whole number, but this is {}", describe(step.type))),
            span);
    }
    const Type element = context.program.types.shape(*intervalType).element;
    const bool decimalStep = step.kind == OperandKind::decimalNumber || (!isConstant(step) && isDecimal(step.type));
    if (isDecimal(element) || decimalStep) {
        return Operand::broken(context.reportError(diagnostics::Kind::notBuiltYet, span,
                                                   "a range with a decimal step or decimal ends isn't built yet"),
                               span);
    }
    if (step.kind == OperandKind::wholeNumber && step.whole == base::BigInteger(0)) {
        return Operand::broken(context.reportError(diagnostics::Kind::zeroStep, step.span, "a range's step can't be 0"),
                               span);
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
    if (const std::expected<void, ErrorCause> values = areValues({&number, &interval}); !values) {
        return Operand::broken(values.error(), span);
    }
    const std::optional<Type> intervalType = typeOf(interval);
    if (intervalType && context.program.types.isList(*intervalType)) {
        return Operand::broken(
            context.reportError(diagnostics::Kind::notBuiltYet, interval.span, "`in` on a list isn't built yet"), span);
    }
    if (!intervalType || !program::isBuilt(*intervalType) || context.program.types.hasParts(*intervalType)) {
        return Operand::broken(
            context.reportError(
                diagnostics::Kind::mismatchedTypes, interval.span,
                std::format("`in` tests against an interval or a range, such as `0 .. 10`, but this is {}",
                            describeOperand(interval))),
            span);
    }
    if (!isConstant(number) && !isNumber(number.type)) {
        return Operand::broken(
            context.reportError(diagnostics::Kind::mismatchedTypes, number.span,
                                std::format("`in` tests a number, but this is {}", describe(number.type))),
            span);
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
    std::expected<program::InstructionId, ErrorCause> value = program::InstructionId{.value = left.id};
    if (kind != parse::NodeKind::chainedComparison) {
        value = condition(left);
    } else if (left.kind != OperandKind::value || !left.chains) {
        // A chain's first comparison failed, as an error.
        value = std::unexpected(causeOf(left));
    }
    if (!value) {
        operands.push_back(Operand::broken(value.error(), left.span));
        return;
    }
    Operand started = left;
    started.kind = OperandKind::shortCircuit;
    started.startsLater = kind == parse::NodeKind::chainedComparison && !isEquality(context.tokenKind(logicNode)) &&
                          hasLengths(left.chainType);
    if (!started.startsLater) {
        if (context.anyMut) {
            readWaitingVariables();
        }
        emit({.op = isOr ? Op::orStart : Op::andStart, .first = value->value});
    }
    operands.push_back(started);
}

Operand BodyChecker::endShortCircuit(const Operand& left, const Operand& right) {
    const base::Span span = joined(left.span, right.span);
    if (left.kind != OperandKind::shortCircuit) {
        // Its start failed, as an error.
        return Operand::broken(causeOf(left), span);
    }
    const std::expected<program::InstructionId, ErrorCause> value = condition(right);
    // The start was emitted, so its end is too, whatever the right side was: the blocks stay matched.
    const program::InstructionId end =
        emit({.op = Op::shortCircuitEnd, .type = Type::boolean, .first = value ? value->value : 0});
    if (!value) {
        return Operand::broken(value.error(), span);
    }
    return valueOperand(end, Type::boolean, span);
}

// A value that must be true or false: a condition, or a side of `and`, `or` and `not` (docs/design/syntax.md).
std::expected<program::InstructionId, ErrorCause> BodyChecker::condition(const Operand& operand) {
    if (const std::expected<void, ErrorCause> value = isValue(operand); !value) {
        return std::unexpected(value.error());
    }
    if (!fits(operand, Type::boolean)) {
        const std::string_view text = context.textOf(operand.span);
        return std::unexpected(
            context.reportError(diagnostics::Kind::notABool, operand.span,
                                std::format("`{}` is {}, not a bool", text, describeOperand(operand)),
                                {{.text = std::format("compare it, as in `{} != 0`", text)}}));
    }
    return materialize(operand, Type::boolean);
}

// What `[ ]` after an operand holds: a box's label (`Interval[f64]`) or a struct's blanks (`Pair[f64]`), which give a
// type, or the number of a tuple's part; positions, indexing, wait for lists.
Operand BodyChecker::index(base::Span closeSpan, ElementUse use) {
    std::vector<Operand> inside;
    while (!operands.empty() && operands.back().kind != OperandKind::indexStart) {
        inside.insert(inside.begin(), pop());
    }
    const base::Position opening = pop().span.start;
    Operand base = pop();
    const base::Span span = joined(base.span, closeSpan);
    if (base.kind == OperandKind::error) {
        return Operand::broken(causeOf(base), span);
    }
    if (typeOf(base) && context.program.types.isList(base.type)) {
        if (base.resizedBy) {
            return Operand::broken(reportResized(base), span);
        }
        const bool isWindow = isWindowEnds(inside);
        const bool callsUnknown = use == ElementUse::read && callsUnknownOnRow(base);
        // A window keeps its list waiting only while nothing is reached through it.
        const bool reads = use == ElementUse::read || (isWindow && use != ElementUse::asked);
        const bool reachesInside = !isWindow && use != ElementUse::replaced;
        const std::optional<ErrorCause> told = callsUnknown    ? std::nullopt
                                               : reads         ? readWaiting(base, span)
                                               : reachesInside ? changeInside(base, span)
                                                               : std::nullopt;
        if (told) {
            return Operand::broken(*told, span);
        }
        const Type elementType = context.program.types.shape(base.type).element;
        if (use != ElementUse::replaced && isOfUnknownType(elementType)) {
            return Operand::broken(reportUnknownStruct(elementType, span), span);
        }
        if (isWindow) {
            return window(base, inside.front(), opening, span);
        }
        const Operand element = listElement(base, inside, opening, span);
        noteChangedElement(element);
        return element;
    }
    if (typeOf(base) && context.program.types.isTuple(base.type)) {
        return partAt(base, inside, span);
    }
    if (typeOf(base) && context.isPlaceholder(base.type)) {
        return Operand::broken(
            context.reportError(diagnostics::Kind::notAskedFor, span, context.doesntAsk(base.type, "`[ ]`")), span);
    }
    if (typeOf(base) && context.program.types.isStruct(base.type)) {
        const std::vector<base::NameId>& fields = context.program.types.shape(base.type).names;
        return Operand::broken(
            context.reportError(diagnostics::Kind::noSuchField, span,
                                std::format("a struct's field is read by its name, as in `{}.{}`",
                                            context.textOf(base.span),
                                            fields.empty() ? "x" : context.names.text(fields.front()))),
            span);
    }
    if (base.kind == OperandKind::structWithBlanks) {
        std::vector<LabelPart> parts;
        for (const Operand& part : inside) {
            const Operand type = annotation(part);
            parts.push_back(type.kind == OperandKind::annotation
                                ? LabelPart{.type = part.type, .span = part.span}
                                : LabelPart{.span = part.span, .brokenBy = causeOf(type)});
        }
        const TypeRead kind = context.writtenKind(base.id, base.span, parts);
        return kind ? Operand{.kind = OperandKind::type, .span = span, .type = *kind}
                    : Operand::broken(kind.error(), span);
    }
    if (base.kind == OperandKind::type) {
        return Operand::broken(context.reportNoBlank(base.span), span);
    }
    if (base.kind != OperandKind::box) {
        return Operand::broken(context.reportError(diagnostics::Kind::notBuiltYet, span, "indexing isn't built yet"),
                               span);
    }
    std::vector<LabelPart> parts;
    for (const Operand& part : inside) {
        parts.push_back({.type = part.kind == OperandKind::type ? std::optional(part.type) : std::nullopt,
                         .span = part.span,
                         .brokenBy = part.kind == OperandKind::error ? std::optional(causeOf(part)) : std::nullopt});
    }
    const TypeRead type = context.boxType(static_cast<program::BuiltKind>(base.id), base.span, parts);
    if (!type) {
        return Operand::broken(type.error(), span);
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
    const bool onSomething = callee.kind == OperandKind::method || callee.kind == OperandKind::listMethod;
    const base::Span span =
        joined(onSomething ? callee.writtenParts.front().span : callee.span, context.nodeSpan(node));
    Operand result;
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
    case OperandKind::windowFunction:
        result = callWindowFunction(callee, arguments, span);
        break;
    case OperandKind::listMethod:
        result = callListMethod(callee, arguments, span);
        break;
    case OperandKind::function:
    case OperandKind::method:
        callAt = node;
        result = callFunction(callee, withReceiver(callee, std::move(arguments)), span);
        break;
    case OperandKind::error:
        result = unknownCallBroken(callee, arguments, causeOf(callee));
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
        result = unknownCallBroken(callee, arguments,
                                   context.reportError(diagnostics::Kind::notCallable, callee.span,
                                                       "this can't be called; it isn't a function", std::move(help)));
        break;
    }
    if (callee.givesNoValue && result.kind != OperandKind::error) {
        result = {.kind = OperandKind::nothing};
    } else if (callee.gives && result.kind == OperandKind::nothing && context.program.types.isNothing(*callee.gives)) {
        // A function giving nothing, called as a `T` that is nothing (docs/design/function-values.md): held.
        result = valueOperand(makeTuple({}, *callee.gives), *callee.gives, span);
    } else if (callee.gives && result.kind != OperandKind::error && !givenLook(result)) {
        // The function was checked against its written type where it was given.
        const Type gives = *callee.gives;
        if (callee.signature && context.program.types.shape(*callee.signature).givesSeveral && isOneThing(result)) {
            result = listOf({result}, span);
        }
        if (!meets(result, gives)) {
            throw std::logic_error("a function given with a written type gave another");
        }
        result = valueOperand(widened(result, gives, span), gives, span);
    }
    result.span = span;
    return result;
}

diagnostics::Reported BodyChecker::reportNoParameter(std::string_view function, const Operand& argument) {
    const std::string_view name = context.names.text(*argument.argumentName);
    // From the name up to its value: `x = ` in `sqrt(x = 1)`.
    const base::Span label = {.start = argument.argumentNameSpan.start,
                              .length = argument.span.start.value - argument.argumentNameSpan.start.value};
    return context.reportError(diagnostics::Kind::unknownParameter, argument.argumentNameSpan,
                               std::format("`{}` has no parameter `{}`", function, name),
                               {{.text = std::format("take out `{} =`", name),
                                 .fix = diagnostics::Fix{.edits = {{.span = label, .text = ""}}}}});
}

std::expected<void, ErrorCause> BodyChecker::unnamedArguments(std::string_view name, const Operand& callee,
                                                              const std::vector<Operand>& arguments, std::size_t count,
                                                              bool mayBeEmptyList) {
    if (arguments.size() != count) {
        return std::unexpected(context.reportError(diagnostics::Kind::wrongArgumentCount, callee.span,
                                                   std::format("`{}` takes {} argument{}, but was given {}", name,
                                                               count, count == 1 ? "" : "s", arguments.size())));
    }
    for (const Operand& argument : arguments) {
        if (argument.argumentName) {
            return std::unexpected(reportNoParameter(name, argument));
        }
    }
    for (const Operand& argument : arguments) {
        if (mayBeEmptyList && hasNoType(argument)) {
            continue;
        }
        if (const std::expected<void, ErrorCause> value = isValue(argument); !value) {
            return value;
        }
    }
    return {};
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
            const Type settled = context.replaced(*signature, Context::placeholdersOf(called), *blanks);
            if (!typeOf(argument) || !context.program.types.isFunction(argument.type) ||
                context.holdsBlank(called, settled)) {
                return std::nullopt;
            }
            key.push_back(context.withSignature(argument.type, settled));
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
TypeRead BodyChecker::returnTypeOf(std::uint32_t called) {
    CopyInfo& copied = context.copies[called];
    const std::uint32_t whole = copied.fills.value_or(called);
    if (copied.state == BodyState::open && context.copies[whole].returnWaits) {
        if (whole != copy) {
            return std::unexpected(holdRecursion(called));
        }
        // Its own call: not kept, as a later line may settle it.
        const CopyInfo& own = context.copies[whole];
        return asSettled(own.returnType ? *own.returnType : own.returnGuess.value());
    }
    if (copied.state == BodyState::open && !context.functions[copied.definition].returnWritten && !copied.returnType) {
        CopyInfo& settled = context.copies[copied.fills.value_or(called)];
        if (!settled.returnType) {
            settled.returnType = settled.returnGuess;
        }
        if (!settled.returnType && context.blockGivesNothing(context.functions[copied.definition])) {
            settled.returnType = Type::nothing;
        }
        copied.returnType = settled.returnType;
        if (!copied.returnType) {
            return std::unexpected(holdRecursion(called));
        }
    }
    if (!copied.returnType) {
        throw std::logic_error("a return type asked of a copy not yet checked");
    }
    if (isBroken(*copied.returnType)) {
        return std::unexpected(context.brokenTypes.causeOf(*copied.returnType));
    }
    return *copied.returnType;
}

TypeRead BodyChecker::returnTypeOf(std::uint32_t called, const std::vector<Type>& types) {
    const TypeRead given = returnTypeOf(called);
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
diagnostics::Reported BodyChecker::reportWrongArgument(const FunctionInfo& called, std::size_t parameter,
                                                       const Operand& argument, Type type) {
    if (argument.clashes) {
        return context.holdsBlank(called, type) ? reportElementClash(argument.writtenParts)
                                                : reportElementMisfit(argument, type);
    }
    // Clashing tuple names are told as in assigning, the parameter taking the value.
    if (const std::optional<NamesClash> clash = context.namesClash(type, argument.type)) {
        return context.reportError(diagnostics::Kind::partNamesDiffer, argument.span,
                                   context.clashMessage(*clash, called.parameterSpans[parameter], argument.span));
    }
    const std::string_view name = context.nameOf(called);
    std::string wanted = called.takesSeveral(parameter) ? describeSeveral(type) : describe(type);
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
    return context.reportError(diagnostics::Kind::wrongArgumentType, argument.span,
                               std::format("{}, but this is {}", takes, describeOperand(argument)), std::move(help));
}

Operand BodyChecker::callFunction(const Operand& callee, const std::vector<Operand>& asWritten, base::Span callSpan) {
    // None for a call no one wrote, as a filler's.
    const std::optional<std::uint32_t> writtenAt = std::exchange(callAt, std::nullopt);
    const FunctionInfo& called = context.functions[callee.id];
    // A struct built by the fields its parts lend, `Ball(position = p)`, is given each part (docs/design/embedding.md).
    std::vector<Operand> withParts;
    if (called.builds && !called.lends.empty()) {
        std::expected<std::vector<Operand>, ErrorCause> built =
            withLentFieldsBuilt(called, callee, asWritten, callSpan);
        if (!built) {
            return Operand::broken(built.error());
        }
        withParts = std::move(*built);
    }
    const std::vector<Operand>& written = called.builds && !called.lends.empty() ? withParts : asWritten;
    const std::string_view name = context.nameOf(called);
    const std::size_t count = called.parameterTypes.size();
    if (const std::optional<Operand> named = reportedNamedForAsked(called, written)) {
        return *named;
    }
    std::expected<OrderedArguments, ErrorCause> matched = matchArguments(called, callee, written);
    if (!matched) {
        noteCallBroken(called, written, matched.error());
        return Operand::broken(matched.error());
    }
    OrderedArguments& arguments = *matched;
    const bool leavesDefaultOut = std::ranges::find(arguments.given, false) != arguments.given.end();
    if (called.builds && leavesDefaultOut) {
        checkLeftOut(callee.id, arguments.given);
    }
    if ((scriptConst || fillsConst) && !called.builds) {
        // No body is checked yet, so what the call gives may not be known: told here, never left to the const.
        const auto failed = std::ranges::find(arguments.values, OperandKind::error, &Operand::kind);
        return Operand::broken(failed != arguments.values.end() ? causeOf(*failed)
                                                                : reportCallInConst(callSpan, callee.span));
    }
    if (const auto failed = std::ranges::find(arguments.values, OperandKind::error, &Operand::kind);
        failed != arguments.values.end()) {
        noteCallBroken(called, written, causeOf(*failed));
    }
    settleArguments(called, arguments);
    if (!called.brokenSignature) {
        settleBlankLists(called, arguments);
        if (const Operand* unknown = unknownWithoutBlank(called, arguments)) {
            return Operand::broken(reportUnknownStruct(unknown->type, unknown->span));
        }
    }
    // The first mistake's cause; every argument's mistake is told.
    std::optional<ErrorCause> broken = called.brokenSignature;
    const auto note = [&](ErrorCause cause) { broken = broken.value_or(cause); };
    std::size_t next = 0;
    for (std::size_t index = 0; index < count; ++index) {
        if (!arguments.given[index]) {
            // A default whose check at the definition told a mistake: the calls leaving it out stay silent.
            if (called.brokenDefaults[index]) {
                note(*called.brokenDefaults[index]);
            }
            continue;
        }
        Operand& argument = arguments.values[next++];
        const std::optional<Type> parameterType = called.parameterTypes[index];
        const std::optional<Type> written = parameterType ? parameterType : called.parameterPatterns[index];
        if (typeFromBroken(argument, written)) {
            note(context.brokenTypes.causeOf(*written));
            continue;
        }
        const bool isEmpty = written && mayBecome(argument, *written);
        // A field, or a `keep` parameter, keeps what it is given; a filler hands on what its call gave it.
        const bool kept = called.builds || keptBy(called, index);
        const bool keeps = kept && !filledCalled;
        if (const std::expected<void, ErrorCause> value =
                isEmpty ? std::expected<void, ErrorCause>{} : isValue(argument);
            !value) {
            note(value.error());
        } else if (const std::optional<ErrorCause> told =
                       argument.isAlone ? (keeps ? mayOwn(argument.writtenParts.front(), "", std::nullopt)
                                                 : refuseLentAlone(argument.writtenParts.front(), name))
                       : keeps          ? mayOwn(argument, "", parameterType)
                       : !kept          ? mayLook(argument, parameterType, called.parameterMuts[index])
                                        : std::nullopt) {
            note(*told);
        } else if (!called.brokenSignature && parameterType && !takes(called, index, argument, *parameterType)) {
            const std::optional<ErrorCause> told =
                typeOf(argument) ? brokenForTuple(argument.type, *parameterType) : std::nullopt;
            note(told ? *told : reportWrongArgument(called, index, argument, *parameterType));
        } else if (!called.brokenSignature && !called.builds) {
            const std::optional<std::uint32_t> interface = called.parameterInterfaces[index];
            const std::optional<Type> signature = called.parameterSignatures[index];
            std::expected<void, ErrorCause> taken =
                interface ? takenByInterface(argument, *interface) : std::expected<void, ErrorCause>{};
            // One with a blank is checked once the blanks are settled (functionsFine).
            if (taken && signature && !context.holdsBlank(called, *signature)) {
                taken = takenBySignature(argument, *signature, called, index);
            }
            if (!taken) {
                note(taken.error());
            } else if (called.parameterMuts[index]) {
                if (const std::expected<std::uint32_t, ErrorCause> changed = changeableLocal(argument, name);
                    !changed) {
                    note(changed.error());
                } else if (const std::optional<ErrorCause> told =
                               holdsList(argument) ? refuseGivenInLoop(argument, name) : std::nullopt) {
                    note(*told);
                }
            }
        }
    }
    if (!broken) {
        if (const std::expected<void, ErrorCause> blanks = blanksFine(called, arguments); !blanks) {
            note(blanks.error());
        }
    }
    std::vector<ApartPair> mayMeet;
    if (called.builds && !called.blanks.empty()) {
        return broken ? Operand::broken(*broken) : buildKind(callee, arguments, written, callSpan);
    }
    if (!broken && !called.builds) {
        if (auto apart = mutArgumentsApart(called, arguments)) {
            mayMeet = std::move(*apart);
        } else {
            note(apart.error());
        }
    }
    if (!broken && !called.builds) {
        if (auto apart = listsLookedAtApart(called, arguments)) {
            mayMeet.append_range(std::move(*apart));
        } else {
            note(apart.error());
        }
    }
    if (broken) {
        noteCallBroken(called, written, *broken);
        return Operand::broken(*broken);
    }
    // An uncalled body makes no copy or filler: a call needing one gives a value whose type waits for a call.
    const bool needsCopy =
        leavesDefaultOut ||
        std::ranges::any_of(called.parameterTypes, [](const std::optional<Type>& type) { return !type.has_value(); });
    // A const's struct is worked out by a filler of its own, called or not.
    const bool forConst = inConst && called.builds && leavesDefaultOut;
    if (uncalledBody && needsCopy && !forConst) {
        return Operand::broken(unknown());
    }
    if (called.isAsked) {
        if (const std::optional<ErrorCause> told = refuseSliceAsked(called, callee, arguments)) {
            return Operand::broken(*told);
        }
        return callAsked(called, arguments.values, callSpan, writtenAt);
    }
    if (called.builds && !leavesDefaultOut) {
        return buildStruct(called, arguments.values, callee.span);
    }
    const std::vector<Type> key = copyKey(called, arguments).value();
    const std::vector<bool> filled = leavesDefaultOut ? arguments.given : std::vector<bool>{};
    const bool waits = waitsForTypes(key) || (called.builds && standInOf(*called.builds));
    if (waits && !called.returnWritten && !givesOneTypeForAny(called)) {
        const auto unknown = std::ranges::find_if(key, [&](Type type) { return standInOf(type).has_value(); });
        return Operand::broken(reportUnknownStruct(*unknown, callSpan));
    }
    const bool outer = std::exchange(context.checkingWritten, context.checkingWritten && !forConst);
    std::optional<std::uint32_t> made =
        waits ? std::nullopt
              : context.copyFor(callee.id, key, callSpan, copy ? copy : comparesFor, filled, false, forConst);
    context.checkingWritten = outer;
    if (forConst && made && context.copies[*made].state == BodyState::unchecked) {
        hideNames();
        checkConstFiller(context, *made);
        showNames();
    }
    if (!waits && !made) {
        // Each copy asks for a bigger one: a tuple growing at every call (docs/design/functions.md).
        return Operand::broken(context.reportError(diagnostics::Kind::copiesTooDeep, callSpan,
                                                   std::format("`{}` keeps asking for a bigger copy of itself: {} deep",
                                                               name, context.checkOptions.maxCopyDepth)));
    }
    // Defaults are checked before any body, and an uncalled body never pauses: its type waits for a call.
    if (uncalledBody && made && context.copies[*made].state == BodyState::unchecked && !called.returnWritten) {
        return Operand::broken(unknown());
    }
    const TypeRead given = waits ? returnWhileWaiting(callee.id, key, filled) : returnTypeOf(*made, key);
    if (!given) {
        return Operand::broken(given.error());
    }
    if (isOfUnknownType(*given)) {
        return Operand::broken(reportUnknownStruct(*given, callSpan));
    }
    const bool isChanged = writtenAt ? changesCall(*writtenAt, *given) : filledCalled && givesPlaces();
    const bool givesPlace =
        made && isChanged && mayGivePlace(*made) && !givesWindowBack(looksGivenBy(*made), arguments.values);
    if (givesPlace) {
        if (uncalledBody) {
            return Operand::broken(unknown());
        }
        if (context.copies[*made].state != BodyState::done && !called.returnsMut) {
            return Operand::broken(reportChangedInItself(name, callSpan, *given));
        }
        if (const std::optional<diagnostics::Reported> failed = context.copies[*made].failed) {
            return Operand::broken(*failed);
        }
        made = placeCopyOf(*made, callSpan);
    }
    if (made && !broken) {
        noteWindowCalls(called, callee, arguments, *made, callSpan);
    }
    std::vector<bool> muts;
    std::vector<bool> keeps;
    for (std::size_t index = 0; index < count; ++index) {
        if (arguments.given[index]) {
            muts.push_back(called.parameterMuts[index]);
            keeps.push_back(called.builds || keptBy(called, index));
        }
    }
    std::vector<ReadBeside> readsBeside;
    if (std::ranges::contains(muts, true)) {
        readWaitingVariables();
        readsBeside = noteListsChangedUnread(arguments, called);
    }
    // An element given to a `mut` parameter is reached where it lies in its list.
    std::vector<Operand> passed = arguments.values;
    for (std::size_t index = 0; index < passed.size(); ++index) {
        if (muts[index]) {
            passed[index] = lookedAt(passed[index]);
        }
    }
    // What its result may be: known from its copy, or while that waits for a type, from where it is written.
    const bool writtenOnly = called.builds || (called.returnWritten && !called.returnsPart());
    const std::uint32_t gives = made ? *made : writtenOnly ? 0 : context.copyWhereWritten(callee.id);
    std::vector<ListPlace> looksInto;
    if (!writtenOnly && (givesPlace || context.program.types.holdsList(*given))) {
        looksInto = looksGivenBy(gives, key, *given);
        keepForResult(looksInto, context.copies[gives].state == BodyState::open, key, passed, givesPlace);
    }
    const std::vector<program::InstructionId> values =
        valuesPassed(passed, key, muts, keeps, called.builds ? MovedInto::structure : MovedInto::kept, name);
    if (!mayMeet.empty()) {
        checkAllApart(mayMeet, passed, values, muts);
    }
    checkReadsApart(readsBeside, passed, values);
    for (std::size_t index = 0; index < passed.size(); ++index) {
        if (muts[index]) {
            noteChangedUnderNames(passed[index], passed[index].span);
        }
    }
    const auto firstArgument = static_cast<std::uint32_t>(context.program.arguments.size());
    context.program.arguments.insert(context.program.arguments.end(), values.begin(), values.end());
    const Type returns = *given;
    const program::InstructionId result = emit({.op = Op::call,
                                                .type = returns,
                                                .first = made ? context.copies[*made].function.value : 0,
                                                .second = firstArgument,
                                                .at = callee.span.start});
    if (waits) {
        WaitingCall call = {.use = called.builds ? WaitingCall::Use::builds : WaitingCall::Use::calls,
                            .made = result,
                            .definition = callee.id,
                            .key = key,
                            .span = callSpan,
                            .given = filled,
                            .looksInto = looksInto};
        if (called.builds) {
            call.key.insert(call.key.begin(), *called.builds);
        }
        waitingCalls.push_back(std::move(call));
    }
    // What it changed is checked now it has returned (docs/design/checks.md).
    for (std::size_t index = 0; index < passed.size(); ++index) {
        const Operand& argument = passed[index];
        if (muts[index]) {
            const std::uint32_t changed = argument.placeLocal.value_or(argument.id);
            // A window can't grow, so only looks into the lists among its elements are lost.
            if (holdsList(argument) && !isWindowOfNumbers(argument)) {
                const bool isWindow = !windowsOf(argument).empty();
                const Type changedType = isWindow ? context.program.types.shape(argument.type).element : argument.type;
                cutLooksInto(placeOfContents(argument).value(), FlowEvent::By::given, argument.span, name,
                             context.program.types.isList(changedType));
            }
            if (windowLook(argument) != nullptr) {
                checkHolder(argument, callee.span);
            } else {
                checkInside(argument, static_cast<std::uint32_t>(index), made, callee.span);
                checkChanged(changed, argument.placePath, true, callee.span);
            }
            // A change that gives something back, `counted.next()`, was of use.
            if (returns == Type::nothing) {
                noteChangedCopy(changed, argument.span);
            }
        }
    }
    if (returns == Type::nothing) {
        return {.kind = OperandKind::nothing};
    }
    return writtenOnly ? valueOperand(result, returns, {})
                       : resultOf(gives, looksInto, result, returns, passed, callSpan);
}

// What a call of `name` is given: an address to change, the value itself where it is kept, moved `into` it, or a look.
std::vector<program::InstructionId> BodyChecker::valuesPassed(const std::vector<Operand>& passed,
                                                              const std::vector<Type>& types,
                                                              const std::vector<bool>& muts,
                                                              const std::vector<bool>& keeps, MovedInto into,
                                                              std::string_view name) {
    // Those only looked at are still read by the call, so a list also handed over, `join(row, row)`, is told.
    const auto before = static_cast<std::ptrdiff_t>(operands.size());
    for (std::size_t index = 0; index < passed.size(); ++index) {
        if (!muts[index] && !keeps[index]) {
            operands.push_back(passed[index]);
        }
    }
    std::vector<program::InstructionId> values;
    for (std::size_t index = 0; index < passed.size(); ++index) {
        const Operand& argument = passed[index];
        if (muts[index]) {
            values.push_back(addressOf(argument));
        } else if (keeps[index]) {
            values.push_back(own(argument, types[index], into, std::string(name)));
        } else {
            values.push_back(widened(argument, types[index], argument.span));
        }
    }
    operands.erase(operands.begin() + before, operands.end());
    return values;
}

} // namespace check
