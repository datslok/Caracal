#include "check/checker.h"

#include <algorithm>
#include <format>
#include <map>
#include <set>

// `const`: a number, a tuple or a struct worked out while compiling, which each use becomes as if written there
// (docs/design/consts.md).

namespace check {

namespace {

using program::isUnsigned;
using program::isWhole;
using program::Op;
using program::Type;

// A known value as an operand of its type, a tuple or struct by its parts; none for an interval or a range.
std::optional<Operand> operandOf(const KnownValue& known) {
    switch (known.kind) {
    case KnownKind::whole:
        return Operand{.kind = OperandKind::wholeNumber, .type = known.type, .whole = known.whole};
    case KnownKind::decimal:
        return Operand{.kind = OperandKind::decimalNumber,
                       .type = known.type,
                       .decimal = known.decimal,
                       .decimalF32 = static_cast<float>(known.decimal)};
    case KnownKind::interval:
        return std::nullopt;
    case KnownKind::parts:
        break;
    }
    Operand made = {.kind = OperandKind::writtenTuple, .type = known.type};
    for (const KnownValue& part : known.parts) {
        const std::optional<Operand> held = operandOf(part);
        if (!held) {
            return std::nullopt;
        }
        made.writtenParts.push_back(*held);
    }
    return made;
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
 * Takes a const's formula back out of the program: its instructions from `formulaStart` on, and the numbers, tuple
 * parts and checks' arguments they added, the last of each list. A formula that isn't a const's may leave a call's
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
        if (instruction.op == Op::call) {
            const program::FunctionId called{.value = instruction.first};
            if (instruction.second + program.functions[called].parameterCount == program.arguments.size()) {
                program.arguments.resize(instruction.second);
            }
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
    info.value = value.kind == OperandKind::error ? value : workedOut(value, declared, node, binding);
    takeBack(binding.second);
}

// What the const holds, its formula's instructions following `binding`; an error operand once told why it can't.
Operand BodyChecker::workedOut(const Operand& value, std::optional<Type> declared, std::uint32_t node,
                               const Operand& binding) {
    const auto broken = [&](diagnostics::Reported told) { return Operand::broken(told, value.span); };
    const bool fits = !declared || meets(value, *declared);
    ConstFormula formula = workOutFrom(binding.second);
    std::optional<Operand> held = formula.stop ? std::nullopt : heldByConst(value, formula);
    if (!held) {
        return broken(reportNotConstant(value, node, formula));
    }
    if (!fits) {
        const std::string_view name = context.names.text({.value = binding.id});
        return broken(
            reportMisfit(value, *declared, binding.span,
                         std::format("`{}` is {}, but this is {}", name, describe(*declared), describeOperand(value))));
    }
    if (const std::optional<diagnostics::Reported> outside =
            declared ? reportPartsOutside(*held, *declared) : std::nullopt) {
        return broken(*outside);
    }
    // One still waiting for its kind is built as the kind it has here, for its checks alone.
    buildChecked(value, declared.value_or(value.type));
    const ConstFormula built = workOutFrom(binding.second);
    if (built.stop && built.stop->defaultOf) {
        return broken(reportDefaultStops(*built.stop, value.span));
    }
    noteConstChecks(built, value.span);
    return declared ? typedConst(*held, *declared) : *held;
}

ConstFormula BodyChecker::workOutFrom(std::uint32_t formulaStart) {
    ConstFormula formula = {.run = KnownRun(context.program, body(), context.names.find("check").value())};
    formula.stop = formula.run.run(formulaStart, nextInstruction());
    return formula;
}

// Each struct with checks the formula built, kept for runConstChecks, told where its name stands in it.
void BodyChecker::noteConstChecks(const ConstFormula& formula, base::Span whole) {
    for (const KnownChecks& met : formula.run.checks) {
        const std::string_view name = context.names.text(*context.program.functions[met.function].structName);
        const base::Span named = {.start = met.at, .length = static_cast<std::uint32_t>(name.size())};
        context.constChecks.push_back({.met = met, .built = context.textOf(named) == name ? named : whole});
    }
}

// The structs with checks, or with defaults left out, among these written parts, each made of its kind.
void BodyChecker::buildChecked(const Operand& value, Type type) {
    // One becoming a tuple is built as itself first.
    if (value.kind == OperandKind::writtenTuple && context.fieldsAsTuple(value.type, type)) {
        type = value.type;
    }
    // A const's was, where it is defined.
    if (value.kind != OperandKind::writtenTuple || (value.fromConst && type == value.type)) {
        return;
    }
    if (hasCheckLines(type) || !value.given.empty()) {
        materialize(value, type);
        return;
    }
    const std::vector<Type> parts = context.program.types.shape(type).parts;
    for (std::size_t part = 0; part < value.writtenParts.size(); ++part) {
        buildChecked(value.writtenParts[part], parts[part]);
    }
}

/*
 * What a const keeps of its formula's value, needing no instruction of it: a number, or a tuple or struct of such. A
 * number with no type keeps none; one given a type, as by `->`, has it in `type`. None when the program must run to
 * know it. The caller takes the formula's instructions back out of the program.
 */
std::optional<Operand> BodyChecker::heldByConst(const Operand& value, const ConstFormula& formula) {
    if (isConstant(value)) {
        return value;
    }
    if (value.kind == OperandKind::value) {
        const KnownValue* known = formula.run.valueOf(value.id);
        std::optional<Operand> held = known ? operandOf(*known) : std::nullopt;
        if (held) {
            held->span = value.span;
        }
        return held;
    }
    // One whose blank nothing says yet, `Stack()`, is no value to keep.
    if (value.kind != OperandKind::writtenTuple || (!value.given.empty() && context.holdsUnsaid(value.type))) {
        return std::nullopt;
    }
    Operand tuple = value;
    for (Operand& part : tuple.writtenParts) {
        const std::optional<Operand> held = heldByConst(part, formula);
        if (!held) {
            return std::nullopt;
        }
        part = *held;
    }
    return tuple;
}

// A const's value where its name stands, as if written there; what has a type is made there anew.
Operand BodyChecker::constUsed(const Operand& held, base::Span span) {
    Operand value = held;
    value.span = span;
    value.fromConst = true;
    if (held.kind == OperandKind::writtenTuple) {
        for (Operand& part : value.writtenParts) {
            part.inConstTuple = true;
            part = constUsed(part, span);
        }
        // One leaving a default out is built where it meets its kind.
        return !value.given.empty() || std::ranges::any_of(value.writtenParts, isWritten)
                   ? value
                   : valueOperand(makeTuple(value.writtenParts, held.type), held.type, span);
    }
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

// A default left out of a const's struct that can't be worked out: what the program would stop with there, or that only
// the program running can tell.
diagnostics::Reported BodyChecker::reportDefaultStops(const KnownStop& stop, base::Span span) {
    const std::string_view field = context.names.text(stop.defaultOf.value());
    if (stop.kind) {
        return context.reportError(*stop.kind, span, std::format("`{}`'s default stops here: {}", field, stop.said));
    }
    return context.reportError(
        diagnostics::Kind::notConstant, span,
        std::format("a const is worked out while compiling, but `{}`'s default needs the program running", field));
}

/*
 * A const's struct still waiting for its kind, built where it stands as another than its own: its defaults and checks
 * tried for that kind too. The program builds it as one written there, so these instructions are taken back out.
 */
void BodyChecker::tryDefaultsOfConst(const Operand& written, Type type) {
    const std::uint32_t begin = nextInstruction();
    inConst = true;
    materialize(written, type);
    inConst = false;
    const ConstFormula formula = workOutFrom(begin);
    if (formula.stop && formula.stop->kind && formula.stop->defaultOf) {
        reportDefaultStops(*formula.stop, written.span);
    } else {
        noteConstChecks(formula, written.span);
    }
    takeBack(begin);
}

// Why a const's formula isn't worked out: a default left out; what the program would stop with; the first function,
// variable or parameter it names; else in general.
diagnostics::Reported BodyChecker::reportNotConstant(const Operand& value, std::uint32_t definitionNode,
                                                     const ConstFormula& formula) {
    if (formula.stop && formula.stop->defaultOf) {
        return reportDefaultStops(*formula.stop, value.span);
    }
    if (formula.stop && formula.stop->kind) {
        return context.reportError(*formula.stop->kind, value.span, formula.stop->said);
    }
    const std::uint32_t bindingNode = shape->subtreeBegin(definitionNode);
    for (std::uint32_t node = bindingNode + 1; node < definitionNode; ++node) {
        const parse::NodeKind kind = context.node(node).kind;
        if (kind == parse::NodeKind::callStart && needsItsBody(node - 1)) {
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

// Whether this callee is a function or method with a body to run, no struct being built or built-in maths function.
bool BodyChecker::needsItsBody(std::uint32_t callee) const {
    if (context.node(callee).kind != parse::NodeKind::name) {
        return context.node(callee).kind == parse::NodeKind::dotName;
    }
    const BindingKind kind = context.scopes.find(context.nameAt(callee)).kind;
    return kind != BindingKind::maths && kind != BindingKind::wrap && kind != BindingKind::type &&
           kind != BindingKind::structWithBlanks;
}

// The const's whole numbers too small or too large for the type written after its name, each told: the first's receipt.
std::optional<diagnostics::Reported> BodyChecker::reportPartsOutside(const Operand& held, Type declared) {
    if (held.kind == OperandKind::wholeNumber) {
        return isWhole(declared) ? reportIfOutside(held, declared) : std::nullopt;
    }
    // A struct's fields took their types as it was built.
    if (held.kind == OperandKind::writtenTuple && context.fieldsAsTuple(held.type, declared)) {
        return std::nullopt;
    }
    std::optional<diagnostics::Reported> told;
    const std::vector<Type> parts =
        held.writtenParts.empty() ? std::vector<Type>{} : partTypesAs(held, declared).value();
    for (std::size_t part = 0; part < held.writtenParts.size(); ++part) {
        const std::optional<diagnostics::Reported> outside = reportPartsOutside(held.writtenParts[part], parts[part]);
        told = told ? told : outside;
    }
    return told;
}

// The const's value in the type written after its name, which it meets; a tuple's parts each in theirs, a struct
// leaving a default out, or becoming a tuple, built whole.
Operand BodyChecker::typedConst(const Operand& held, Type declared) {
    const bool becomesTuple = held.kind == OperandKind::writtenTuple && context.fieldsAsTuple(held.type, declared);
    if (!held.given.empty() || becomesTuple) {
        const std::uint32_t begin = nextInstruction();
        const program::InstructionId made = widened(held, declared, held.span);
        Operand whole = operandOf(*workOutFrom(begin).run.valueOf(made.value)).value();
        whole.span = held.span;
        return whole;
    }
    Operand typed = held;
    if (held.kind == OperandKind::writtenTuple) {
        const std::vector<Type> parts = context.program.types.shape(declared).parts;
        for (std::size_t part = 0; part < parts.size(); ++part) {
            typed.writtenParts[part] = typedConst(held.writtenParts[part], parts[part]);
        }
        typed.type = declared;
        return typed;
    }
    if (held.type == declared) {
        return held;
    }
    const std::uint32_t made = constant(held, declared).value;
    Operand number = operandOf(*workOutFrom(made).run.valueOf(made)).value();
    number.span = held.span;
    return number;
}

namespace {

// Structs built in each other's checks go no deeper: one whose check builds another of its own would without end.
constexpr std::size_t deepestChecks = 100;

// Why a const's struct can't have its checks worked out: the function they call, else in general.
std::string checksNeedRunning(const Context& context, std::string_view name, const KnownStop& stop) {
    if (stop.instruction.op == Op::call) {
        const auto called = std::ranges::find_if(context.copies, [&](const CopyInfo& made) {
            return !made.scratch && made.function.value == stop.instruction.first;
        });
        if (called != context.copies.end() && !called->checks) {
            return std::format("a const `{}` whose check calls `{}` isn't built yet", name,
                               context.nameOf(context.functions[called->definition]));
        }
    }
    return std::format("a const `{}` whose check needs the program running isn't built yet", name);
}

} // namespace

/*
 * The checks of each struct built in a const, on its fields, by the instructions the program would run: last, so they
 * are there whatever the order of the file. One met again, in a function's other copies, is told once. Grows with the
 * structs built in consts and the lines of their checks.
 */
void runConstChecks(Context& context) {
    struct Waiting {
        ConstChecks checks;
        std::size_t depth;
    };
    std::vector<Waiting> waiting;
    for (ConstChecks& checks : context.constChecks) {
        waiting.push_back({.checks = std::move(checks), .depth = 0});
    }
    context.constChecks.clear();
    std::map<std::uint32_t, const CopyInfo*> copies;
    for (const CopyInfo& made : context.copies) {
        if (!waiting.empty() && made.checks && !made.scratch) {
            copies.emplace(made.function.value, &made);
        }
    }
    std::set<std::pair<base::Position, base::Position>> told;
    for (std::size_t next = 0; next < waiting.size(); ++next) {
        const KnownChecks met = waiting[next].checks.met;
        const base::Span built = waiting[next].checks.built;
        const std::size_t depth = waiting[next].depth;
        const CopyInfo& made = *copies.at(met.function.value);
        if (made.failed || made.state != BodyState::done) {
            continue;
        }
        const program::Function& function = context.program.functions[met.function];
        KnownRun run(context.program, function, function.name, met.fields);
        const std::optional<KnownStop> stop = depth < deepestChecks
                                                  ? run.run(0, static_cast<std::uint32_t>(function.instructions.size()))
                                                  : std::optional(KnownStop{.instruction = {.op = Op::checkHolds}});
        for (KnownChecks& inside : run.checks) {
            waiting.push_back({.checks = {.met = std::move(inside), .built = built}, .depth = depth + 1});
        }
        if (!stop || !told.emplace(built.start, stop->instruction.at).second) {
            continue;
        }
        const std::string_view name = context.names.text(*function.structName);
        if (!stop->kind) {
            context.reportError(diagnostics::Kind::notBuiltYet, built, checksNeedRunning(context, name, *stop));
            continue;
        }
        const bool fails = *stop->kind == diagnostics::Kind::checkFails;
        // A condition on several lines is only shown, in the note.
        const std::string condition = stop->said.contains('\n') ? "" : std::format(": `{}`", stop->said);
        const std::string message = fails ? std::format("`{}`'s check fails here{}", name, condition)
                                          : std::format("`{}`'s check stops here: {}", name, stop->said);
        const std::uint32_t length = fails ? static_cast<std::uint32_t>(stop->said.size()) : 1;
        context.collector.report(
            {.kind = diagnostics::Kind::checkFails,
             .span = built,
             .message = message,
             .notes = {{.text = "the check", .span = base::Span{.start = stop->instruction.at, .length = length}}}});
    }
}

} // namespace check
