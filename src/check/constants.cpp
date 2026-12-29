#include "check/checker.h"

#include <algorithm>
#include <format>

// `const`: a number or a tuple worked out while compiling, which each use becomes as if written there
// (docs/design/syntax.md).

namespace check {

namespace {

using program::isUnsigned;
using program::isWhole;
using program::Op;
using program::Type;

// The number an `integer` or `decimal` instruction holds, as a number operand with its type; an unsigned one past an
// i64's largest is held as its bits.
Operand numberHeldBy(const program::Program& program, const program::Instruction& instruction) {
    if (instruction.op == Op::integer) {
        const std::int64_t bits = program.integers[program::IntegerId{.value = instruction.first}];
        return {.kind = OperandKind::wholeNumber,
                .type = instruction.type,
                .whole = isUnsigned(instruction.type) ? base::BigInteger::fromUnsigned(static_cast<std::uint64_t>(bits))
                                                      : base::BigInteger(bits)};
    }
    const double value = program.decimals[program::DecimalId{.value = instruction.first}];
    return {.kind = OperandKind::decimalNumber,
            .type = instruction.type,
            .decimal = value,
            .decimalF32 = static_cast<float>(value)};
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
 * Takes a const's formula back out of the program: its instructions from `formulaStart` on, and the numbers and
 * tuple parts they added, the last of each list. A formula that isn't a const's may leave a call's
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
        if (instruction.op == Op::makeTuple &&
            instruction.first + program.types.shape(instruction.type).parts.size() == program.arguments.size()) {
            program.arguments.resize(instruction.first);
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
    if (value.kind == OperandKind::error) {
        info.value = value;
    } else if (const std::optional<Operand> held = needsRunning(binding.second) ? std::nullopt : heldByConst(value);
               !held) {
        info.value = Operand::broken(reportNotConstant(value, node), value.span);
    } else if (!declared) {
        info.value = *held;
    } else if (!meets(value, *declared)) {
        info.value =
            Operand::broken(reportMisfit(value, *declared, binding.span,
                                         std::format("`{}` is {}, but this is {}", context.names.text(info.name),
                                                     describe(*declared), describeOperand(value))),
                            value.span);
    } else if (const std::optional<diagnostics::Reported> outside = reportPartsOutside(*held, *declared)) {
        info.value = Operand::broken(*outside, value.span);
    } else {
        info.value = typedConst(*held, *declared);
    }
    takeBack(binding.second);
}

/*
 * What a const keeps of its formula's value, needing no instruction of it: a number, or a tuple of such. A number with
 * no type keeps none; one given a type, as by `->`, has it in `type`. None when the program must run to know it. The
 * caller takes the formula's instructions back out of the program.
 */
std::optional<Operand> BodyChecker::heldByConst(const Operand& value) {
    if (isConstant(value)) {
        return value;
    }
    if (value.kind == OperandKind::value) {
        std::optional<Operand> held = heldByInstruction({.value = value.id});
        if (held) {
            held->span = value.span;
        }
        return held;
    }
    if (value.kind != OperandKind::writtenTuple || !context.program.types.isTuple(value.type)) {
        return std::nullopt;
    }
    Operand tuple = value;
    for (Operand& part : tuple.writtenParts) {
        const std::optional<Operand> held = heldByConst(part);
        if (!held) {
            return std::nullopt;
        }
        part = *held;
    }
    return tuple;
}

// Whether the formula from `formulaStart` on does more than make numbers and tuples, and read their parts: also where
// its value doesn't show it, `(f(2), 1)[1]`, whose call would be lost.
bool BodyChecker::needsRunning(std::uint32_t formulaStart) {
    for (std::uint32_t at = formulaStart; at < body().instructions.size(); ++at) {
        const Op op = body().instructions[program::InstructionId{.value = at}].op;
        if (op != Op::integer && op != Op::decimal && op != Op::makeTuple && op != Op::tuplePart) {
            return true;
        }
    }
    return false;
}

std::optional<Operand> BodyChecker::heldByInstruction(program::InstructionId id) {
    const program::Instruction& instruction = body().instructions[id];
    if (instruction.op == Op::integer || instruction.op == Op::decimal) {
        return numberHeldBy(context.program, instruction);
    }
    if (instruction.op == Op::tuplePart) {
        const std::optional<Operand> tuple = heldByInstruction({.value = instruction.first});
        return tuple ? std::optional(tuple->writtenParts[instruction.second]) : std::nullopt;
    }
    if (instruction.op != Op::makeTuple || !context.program.types.isTuple(instruction.type)) {
        return std::nullopt;
    }
    Operand tuple = {.kind = OperandKind::writtenTuple, .type = instruction.type};
    for (std::size_t part = 0; part < context.program.types.shape(instruction.type).parts.size(); ++part) {
        const std::optional<Operand> held = heldByInstruction(context.program.arguments[instruction.first + part]);
        if (!held) {
            return std::nullopt;
        }
        tuple.writtenParts.push_back(*held);
    }
    return tuple;
}

// A const's value where its name stands, as if written there; what has a type is made there anew.
Operand BodyChecker::constUsed(const Operand& held, base::Span span) {
    Operand value = held;
    value.span = span;
    if (held.kind == OperandKind::writtenTuple) {
        for (Operand& part : value.writtenParts) {
            part.inConstTuple = true;
            part = constUsed(part, span);
        }
        return std::ranges::any_of(value.writtenParts, isWritten)
                   ? value
                   : valueOperand(makeTuple(value.writtenParts, held.type), held.type, span);
    }
    value.fromConst = true;
    if (value.tooLargeForF32) {
        value.tooLargeForF32 = span;
    }
    return held.type == Type::nothing ? value : valueOperand(constant(value, held.type), held.type, span);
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

// The const's whole numbers too small or too large for the type written after its name, each told: the first's receipt.
std::optional<diagnostics::Reported> BodyChecker::reportPartsOutside(const Operand& held, Type declared) {
    if (held.kind == OperandKind::wholeNumber) {
        return isWhole(declared) ? reportIfOutside(held, declared) : std::nullopt;
    }
    std::optional<diagnostics::Reported> told;
    for (std::size_t part = 0; part < held.writtenParts.size(); ++part) {
        const std::optional<diagnostics::Reported> outside =
            reportPartsOutside(held.writtenParts[part], context.program.types.shape(declared).parts[part]);
        told = told ? told : outside;
    }
    return told;
}

// The const's value in the type written after its name, which it meets; a tuple's parts each in theirs.
Operand BodyChecker::typedConst(const Operand& held, Type declared) {
    Operand typed = held;
    if (held.kind == OperandKind::writtenTuple) {
        const std::vector<Type> parts = context.program.types.shape(declared).parts;
        for (std::size_t part = 0; part < parts.size(); ++part) {
            typed.writtenParts[part] = typedConst(held.writtenParts[part], parts[part]);
        }
        typed.type = declared;
        return typed;
    }
    return held.type == declared ? held : numberHeldBy(context.program, body().instructions[constant(held, declared)]);
}

} // namespace check
