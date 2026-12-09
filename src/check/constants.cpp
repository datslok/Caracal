#include "check/checker.h"

#include <format>

// `const`: a number worked out while compiling, which each use becomes as if written there (docs/design/syntax.md).

namespace check {

namespace {

using program::isUnsigned;
using program::isWhole;
using program::Op;
using program::Type;

bool isNumberInstruction(const program::Instruction& instruction) {
    return instruction.op == Op::integer || instruction.op == Op::decimal;
}

// The number an `integer` or `decimal` instruction holds, as a number operand; an unsigned one past an i64's largest
// is held as its bits.
Operand numberHeldBy(const program::Program& program, const program::Instruction& instruction) {
    if (instruction.op == Op::integer) {
        const std::int64_t bits = program.integers[program::IntegerId{.value = instruction.first}];
        return {.kind = OperandKind::wholeNumber,
                .whole = isUnsigned(instruction.type) ? base::BigInteger::fromUnsigned(static_cast<std::uint64_t>(bits))
                                                      : base::BigInteger(bits)};
    }
    const double value = program.decimals[program::DecimalId{.value = instruction.first}];
    return {.kind = OperandKind::decimalNumber, .decimal = value, .decimalF32 = static_cast<float>(value)};
}

} // namespace

std::string knownOnlyRunning(std::string_view name, std::string_view what) {
    return std::format("a const is worked out while compiling, but `{}` is {}, known only as the program runs", name,
                       what);
}

void BodyChecker::workOutScriptConst(std::uint32_t id) {
    scriptConst = id;
    checkNodes(context.constants[id].nodes);
    scriptConst.reset();
}

void BodyChecker::finishConsts() {
    context.scopes.close();
}

/*
 * Takes a const's formula back out of the program: its instructions from `formulaStart` on, and the numbers their
 * `integer` and `decimal` instructions added, the last of each list. A formula that isn't a const's may leave a call's
 * arguments; it was reported, so the program is never built.
 */
void BodyChecker::takeBack(std::uint32_t formulaStart) {
    program::Program& program = context.program;
    for (auto at = body().instructions.size(); at > formulaStart; --at) {
        const program::Instruction& instruction =
            body().instructions[program::InstructionId{.value = static_cast<std::uint32_t>(at - 1)}];
        if (instruction.op == Op::integer && instruction.first + 1 == program.integers.size()) {
            program.integers.truncate(instruction.first);
        }
        if (instruction.op == Op::decimal && instruction.first + 1 == program.decimals.size()) {
            program.decimals.truncate(instruction.first);
        }
    }
    body().instructions.truncate(formulaStart);
}

// `const g := value` or `const h: T = value`; its formula's nodes are already checked, children first.
void BodyChecker::defineConst(std::uint32_t node) {
    statementReturns(false);
    const Operand value = pop();
    std::optional<Type> declared;
    std::optional<ErrorCause> brokenType;
    if (context.node(node).kind == parse::NodeKind::typedConstDefinition) {
        const Operand annotation = pop();
        if (annotation.kind == OperandKind::annotation) {
            declared = annotation.type;
        } else {
            brokenType = causeOf(annotation);
        }
    }
    const Operand binding = pop();
    std::uint32_t id = scriptConst.value_or(0);
    if (!scriptConst) {
        // A function's own, or one in a block: seen from here to its block's end, as a variable is; its formula's
        // names were looked up before it, so it can't name itself.
        const base::NameId name{.value = binding.id};
        if (!mayDefine(name, binding.span, nullptr)) {
            takeBack(binding.second);
            return;
        }
        id = static_cast<std::uint32_t>(context.constants.size());
        context.constants.push_back({.name = name, .nameSpan = binding.span});
        context.scopes.define(name, {.kind = BindingKind::constant, .id = id, .definedAt = binding.span.start});
    }
    ConstInfo& info = context.constants[id];
    if (brokenType) {
        takeBack(binding.second);
        info.value = Operand::broken(*brokenType, value.span);
        return;
    }
    Operand number = constNumber(value, binding.second, node, info.type);
    if (declared && number.kind != OperandKind::error) {
        number = typedConstNumber(number, info.type, *declared, binding);
        info.type = declared;
    }
    takeBack(binding.second);
    info.value = number;
}

/*
 * The number a const's formula gave: a whole or decimal number with no type, as written; or, when `->` gave it one,
 * the number its one `integer` or `decimal` instruction holds, its type in `type`. Anything else needs the program
 * running, and is reported. The caller takes the formula's instructions back out of the program.
 */
Operand BodyChecker::constNumber(const Operand& value, std::uint32_t formulaStart, std::uint32_t definitionNode,
                                 std::optional<Type>& type) {
    if (value.kind == OperandKind::error) {
        return value;
    }
    const std::size_t emitted = body().instructions.size() - formulaStart;
    if (isConstant(value) && emitted == 0) {
        return value;
    }
    if (value.kind == OperandKind::value && emitted == 1 && value.id == formulaStart) {
        const program::Instruction& only = body().instructions[program::InstructionId{.value = value.id}];
        if (isNumberInstruction(only)) {
            type = only.type;
            Operand number = numberHeldBy(context.program, only);
            number.span = value.span;
            return number;
        }
    }
    return Operand::broken(reportNotConstant(value, definitionNode), value.span);
}

diagnostics::Reported BodyChecker::reportCallInConst(base::Span span, base::Span calleeName) {
    return context.reportError(diagnostics::Kind::notConstant, span,
                               std::format("a const is worked out from numbers and other consts, but this calls `{}`",
                                           context.textOf(calleeName)));
}

// Why a const's formula needs the program running: the first call, variable or parameter it names, else in general.
diagnostics::Reported BodyChecker::reportNotConstant(const Operand& value, std::uint32_t definitionNode) {
    const std::uint32_t bindingNode = shape->subtreeBegin(definitionNode);
    for (std::uint32_t node = bindingNode + 1; node < definitionNode; ++node) {
        const parse::NodeKind kind = context.node(node).kind;
        if (kind == parse::NodeKind::callStart) {
            return reportCallInConst(value.span, context.nodeSpan(node - 1));
        }
        if (kind != parse::NodeKind::name) {
            continue;
        }
        const Binding& binding = context.scopes.find(context.nameAt(node));
        if (binding.kind != BindingKind::local) {
            continue;
        }
        const bool parameter = roles[binding.id] == LocalRole::parameter;
        return context.reportError(
            diagnostics::Kind::notConstant, context.nodeSpan(node),
            knownOnlyRunning(context.textOf(context.nodeSpan(node)), parameter ? "a parameter" : "a variable"));
    }
    return context.reportError(diagnostics::Kind::notConstant, value.span,
                               "a const is worked out while compiling, from numbers and other consts only");
}

// A const's number given the type written after its name, checked as a written number meeting that type is.
Operand BodyChecker::typedConstNumber(const Operand& number, std::optional<Type> numberType, Type declared,
                                      const Operand& binding) {
    const std::string_view name = context.names.text({.value = binding.id});
    // A typed whole number takes a decimal type as a written one does, the nearest decimal.
    const bool agrees = numberType ? context.widens(*numberType, declared) : fits(number, declared);
    if (!agrees) {
        return Operand::broken(
            context.reportError(diagnostics::Kind::mismatchedTypes, number.span,
                                std::format("`{}` is {}, but this is {}", name, describe(declared),
                                            numberType ? describe(*numberType) : describeOperand(number))),
            number.span);
    }
    if (numberType == declared) {
        return number;
    }
    if (isWhole(declared)) {
        if (const std::optional<diagnostics::Reported> outside = reportIfOutside(number, declared)) {
            return Operand::broken(*outside, number.span);
        }
    }
    const program::InstructionId typed = constant(number, declared);
    return numberHeldBy(context.program, body().instructions[typed]);
}

} // namespace check
