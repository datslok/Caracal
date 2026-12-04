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
    for (auto at = program.instructions.size(); at > formulaStart; --at) {
        const program::Instruction& instruction = program.instructions[program::InstructionId{.value = at - 1}];
        if (instruction.op == Op::integer && instruction.first + 1 == program.integers.size()) {
            program.integers.truncate(instruction.first);
        }
        if (instruction.op == Op::decimal && instruction.first + 1 == program.decimals.size()) {
            program.decimals.truncate(instruction.first);
        }
    }
    program.instructions.truncate(formulaStart);
}

// `const g := value` or `const h: T = value`; its formula's nodes are already checked, children first.
void BodyChecker::defineConst(std::uint32_t node) {
    statementReturns(false);
    const Operand value = pop();
    std::optional<Type> declared;
    bool brokenType = false;
    if (context.node(node).kind == parse::NodeKind::typedConstDefinition) {
        const Operand annotation = pop();
        brokenType = annotation.kind != OperandKind::annotation;
        if (!brokenType) {
            declared = annotation.type;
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
    info.workedOut = true;
    if (brokenType) {
        takeBack(binding.second);
        return;
    }
    Operand number = constNumber(value, binding.second, info.type);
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
Operand BodyChecker::constNumber(const Operand& value, std::uint32_t formulaStart, std::optional<Type>& type) {
    const Operand broken = {.kind = OperandKind::error, .span = value.span};
    if (value.kind == OperandKind::error) {
        return broken;
    }
    const std::size_t emitted = context.program.instructions.size() - formulaStart;
    if (isConstant(value) && emitted == 0) {
        return value;
    }
    if (value.kind == OperandKind::value && emitted == 1 && value.id == formulaStart) {
        const program::Instruction& only = context.program.instructions[program::InstructionId{.value = value.id}];
        if (isNumberInstruction(only)) {
            type = only.type;
            Operand number = numberHeldBy(context.program, only);
            number.span = value.span;
            return number;
        }
    }
    context.report(diagnostics::Kind::notConstant, value.span,
                   "a const is worked out while compiling, from numbers and other consts only");
    return broken;
}

// A const's number given the type written after its name, checked as a written number meeting that type is.
Operand BodyChecker::typedConstNumber(const Operand& number, std::optional<Type> numberType, Type declared,
                                      const Operand& binding) {
    const std::string_view name = context.names.text({.value = binding.id});
    const bool agrees = numberType ? *numberType == declared : fits(number, declared);
    if (!agrees) {
        context.report(diagnostics::Kind::mismatchedTypes, number.span,
                       std::format("`{}` is {}, but this is {}", name, describe(declared),
                                   numberType ? describe(*numberType) : describeOperand(number)));
        return {.kind = OperandKind::error, .span = number.span};
    }
    if (numberType) {
        return number;
    }
    if (isWhole(declared) && reportIfOutside(number, declared)) {
        return {.kind = OperandKind::error, .span = number.span};
    }
    const program::InstructionId typed = constant(number, declared);
    return numberHeldBy(context.program, context.program.instructions[typed]);
}

} // namespace check
