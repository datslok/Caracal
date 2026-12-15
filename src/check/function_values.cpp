#include "check/checker.h"

#include <algorithm>
#include <format>
#include <vector>

// Functions as values (docs/design/function-values.md). A function value's type says which function it is, so calling
// it is a direct call; the value itself holds only the variables an unnamed function uses, as they were when it was
// made. An unnamed function is a definition whose first parameter is that value, as a method's is `self`
// (docs/architecture/function-values.md).

namespace check {

using program::MathsFunction;
using program::Op;
using program::Type;

namespace {

// A built-in function's number as a value's definition, past every definition of the file's.
constexpr std::uint32_t firstMathsDefinition = std::uint32_t{1} << 31;

// The longest an unnamed function is written whole in a message or a call stack.
constexpr std::size_t longestWritten = 40;

std::string_view mathsName(std::uint32_t definition) {
    const auto function = static_cast<MathsFunction>(definition - firstMathsDefinition);
    return std::ranges::find(mathsNames(), function, &MathsName::function)->text;
}

std::string counted(std::size_t count) {
    return std::format("{} argument{}", count, count == 1 ? "" : "s");
}

Fit misfit(std::string why) {
    return {.misfits = {{.asked = nullptr, .why = std::move(why)}}};
}

} // namespace

// A function value's function by its name, or an unnamed one as it is written.
std::string_view Context::functionName(Type function) const {
    const std::uint32_t definition = program.types.shape(function).definition;
    return definition >= firstMathsDefinition ? mathsName(definition) : nameOf(functions[definition]);
}

// "the function `sin`", or "a function f64 -> f64" where only that is known of it.
std::string Context::describeFunction(Type type) const {
    const program::BuiltType& shape = program.types.shape(type);
    if (shape.kind == program::BuiltKind::signature || shape.element != Type::nothing) {
        return "a function " + program.types.name(type, names, static_cast<std::size_t>(checkOptions.maxTypeDepth));
    }
    return std::format("the function `{}`", functionName(type));
}

// A function's type taken as a parameter's written one, so its calls convert what goes in and out.
Type Context::withSignature(Type function, Type signature) {
    program::BuiltType shape = program.types.shape(function);
    shape.element = signature;
    return program.types.intern(std::move(shape));
}

// Any function of a written type, for checking a function taking one where it is written: only its types are known.
Type Context::anyFunction(Type signature) {
    const auto [known, isNew] = anyFunctions.try_emplace(signature, Type::nothing);
    if (isNew) {
        const program::BuiltType wanted = program.types.shape(signature);
        FunctionInfo asked = {.written = program.types.name(signature, names),
                              .isAsked = true,
                              .nodes = {},
                              .name = {},
                              .nameSpan = {},
                              .returnWritten = true,
                              .returnsLook = wanted.givesLook,
                              .writtenReturnType = wanted.element};
        for (const Type input : wanted.parts) {
            addParameter(asked, {}, {}, input);
        }
        const Type any = program.types.intern(
            {.kind = program::BuiltKind::function, .definition = static_cast<std::uint32_t>(functions.size())});
        known->second = withSignature(any, signature);
        functions.push_back(std::move(asked));
    }
    return known->second;
}

// The types an unnamed function's body rests on: of each variable it kept, then of each `T` and const.
std::vector<Type> Context::typesUsed(const FunctionInfo& unnamed) const {
    std::vector<Type> types = program.types.shape(*unnamed.parameterTypes.front()).parts;
    for (const auto& [name, binding] : unnamed.keptMeanings) {
        if (binding.kind == BindingKind::type) {
            types.push_back(static_cast<Type>(binding.id));
        } else if (binding.kind == BindingKind::constant) {
            types.push_back(constants[binding.id].type.value_or(Type::nothing));
        }
    }
    return types;
}

/*
 * A function value with each of `from` made its `to`: a generic function's `x => k * x`, checked where it is written
 * with `T`s, at a call whose types are others. That is a definition of its own, as its body means something else, made
 * once for the types it uses, so two ways to the same function give one type.
 */
Type Context::replacedInFunction(Type type, const std::vector<Type>& from, const std::vector<Type>& to) {
    const program::BuiltType value = program.types.shape(type);
    if (value.definition >= firstMathsDefinition || !functions[value.definition].isUnnamed) {
        return type;
    }
    const std::uint32_t origin = functions[value.definition].madeFrom.value_or(value.definition);
    std::vector<Type> types = typesUsed(functions[value.definition]);
    for (Type& used : types) {
        used = replaced(used, from, to);
    }
    if (types == typesUsed(functions[origin])) {
        return withSignature(*functions[origin].parameterTypes.front(), value.element);
    }
    if (const auto known = functionsMadeFrom.find({origin, types}); known != functionsMadeFrom.end()) {
        return withSignature(known->second, value.element);
    }
    FunctionInfo made = functions[origin];
    made.madeFrom = origin;
    made.copies.clear();
    made.failedWhereWritten = std::nullopt;
    const auto keptEnd = types.begin() + static_cast<std::ptrdiff_t>(value.parts.size());
    const Type own = program.types.intern({.kind = program::BuiltKind::function,
                                           .parts = std::vector<Type>(types.begin(), keptEnd),
                                           .definition = static_cast<std::uint32_t>(functions.size())});
    made.parameterTypes.front() = own;
    auto next = keptEnd;
    for (auto& [name, binding] : made.keptMeanings) {
        if (binding.kind == BindingKind::type) {
            binding.id = static_cast<std::uint32_t>(*next++);
        } else if (binding.kind == BindingKind::constant) {
            const Type constType = *next++;
            if (constType != constants[binding.id].type.value_or(Type::nothing)) {
                ConstInfo constant = constants[binding.id];
                constant.type = constType;
                binding.id = static_cast<std::uint32_t>(constants.size());
                constants.push_back(std::move(constant));
            }
        }
    }
    functions.push_back(std::move(made));
    functionsMadeFrom.emplace(std::pair(origin, std::move(types)), own);
    return withSignature(own, value.element);
}

diagnostics::Reported Context::reportFunctionType(base::Span span) {
    return reportError(diagnostics::Kind::notBuiltYet, span,
                       "so far a function's type goes only after a parameter's name, as in `f: f64 -> f64`");
}

// A parameter of a definition made here, not read from a first line.
void Context::addParameter(FunctionInfo& info, base::NameId name, base::Span span, std::optional<Type> type) {
    info.parameterNames.push_back(name);
    info.parameterSpans.push_back(span);
    info.parameterTokens.emplace_back();
    info.parameterMuts.push_back(false);
    info.parameterKeeps.push_back(false);
    info.parameterTypes.push_back(type);
    info.parameterInterfaces.emplace_back();
    info.parameterSignatures.emplace_back();
    info.parameterPatterns.emplace_back();
    info.defaults.emplace_back();
    info.brokenDefaults.emplace_back();
}

// A function named where a value goes, as a value; anything else as it is.
Operand BodyChecker::asValue(Operand operand) {
    const bool isMaths = operand.kind == OperandKind::maths;
    if (!isMaths && operand.kind != OperandKind::function) {
        return operand;
    }
    operand.type = context.program.types.intern(
        {.kind = program::BuiltKind::function, .definition = operand.id + (isMaths ? firstMathsDefinition : 0)});
    operand.kind = OperandKind::value;
    operand.id = makeTuple({}, operand.type).value;
    return operand;
}

/*
 * The names an unnamed function uses that its own inputs don't give, each once, in order, with the parts of it read:
 * `ball.mass` uses only `mass`, so moving the ball changes nothing the function uses.
 */
std::vector<BodyChecker::UsedName> BodyChecker::namesUsed(std::uint32_t start, std::uint32_t end) const {
    // The inputs in reach, each with the node its function ends at.
    std::vector<std::pair<base::NameId, std::uint32_t>> inputs;
    std::vector<std::uint32_t> ends;
    std::vector<UsedName> used;
    for (std::uint32_t node = start; node < end; ++node) {
        const parse::NodeKind kind = context.node(node).kind;
        if (kind == parse::NodeKind::unnamedStart) {
            ends.push_back(shape->closingOf(node));
        } else if (kind == parse::NodeKind::unnamedFunction) {
            std::erase_if(inputs, [&](const auto& input) { return input.second == node; });
            ends.pop_back();
        } else if (kind == parse::NodeKind::bindingName) {
            inputs.emplace_back(context.nameAt(node), ends.back());
        }
        if (kind != parse::NodeKind::name) {
            continue;
        }
        const base::NameId name = context.nameAt(node);
        if (std::ranges::any_of(inputs, [&](const auto& input) { return input.first == name; })) {
            continue;
        }
        auto found = std::ranges::find(used, name, &UsedName::name);
        if (found == used.end()) {
            used.push_back({.name = name, .span = context.nodeSpan(node), .parts = {}});
            found = std::prev(used.end());
        }
        std::vector<base::NameId>& parts = found->parts.emplace_back();
        for (std::uint32_t part = node + 1; context.node(part).kind == parse::NodeKind::dotName; ++part) {
            parts.push_back(context.nameAt(part));
        }
    }
    return used;
}

// The place in a variable that named parts lead to, as far as they are fields or parts.
std::vector<std::uint32_t> BodyChecker::pathOf(Type type, const std::vector<base::NameId>& parts) const {
    std::vector<std::uint32_t> path;
    for (const base::NameId part : parts) {
        if (!context.program.types.hasParts(type)) {
            break;
        }
        const program::BuiltType& whole = context.program.types.shape(type);
        const auto found = std::ranges::find(whole.names, part);
        if (found == whole.names.end()) {
            break;
        }
        path.push_back(static_cast<std::uint32_t>(found - whole.names.begin()));
        type = whole.parts[path.back()];
    }
    return path;
}

// Where an unnamed function is written, from its first token to its body's last.
base::Span BodyChecker::spanOfUnnamed(std::uint32_t start) const {
    std::uint32_t end = 0;
    for (std::uint32_t node = start; node < shape->closingOf(start); ++node) {
        const base::Span span = context.nodeSpan(node);
        end = std::max(end, span.start.value + span.length);
    }
    const base::Position first = context.nodeSpan(start).start;
    return {.start = first, .length = end - first.value};
}

/*
 * `x => k * x`, at its first node: a definition of its own for each body it is made in, so the types it keeps are
 * known. Every name it uses is looked up here, where it is written, so a mistake in one is told once, whatever the
 * calls. A variable's value is kept; a const or a `T` keeps its meaning. Its body is checked as its calls come.
 */
Operand BodyChecker::makeUnnamed(std::uint32_t start) {
    const std::uint32_t closing = shape->closingOf(start);
    const base::Span first = context.nodeSpan(start);
    const base::Span arrow = context.nodeSpan(closing);
    const base::Span span = spanOfUnnamed(start);
    std::string written(context.textOf(span));
    if (written.contains('\n') || written.size() > longestWritten) {
        written = std::string(context.textOf(joined(first, arrow))) + " ...";
    }
    FunctionInfo made = {.isUnnamed = true,
                         .written = std::move(written),
                         .madeInCopy = copy,
                         .nodes = {.begin = start, .end = closing + 1},
                         .bodyBegin = shape->subtreeBegin(closing - 1),
                         .bodyStart = arrow.start,
                         .name = {},
                         .nameSpan = first,
                         .bound = true};
    std::vector<Operand> kept;
    std::vector<KeptVariable> from;
    for (const UsedName& used : namesUsed(start, closing)) {
        const Binding binding = context.scopes.find(used.name);
        switch (binding.kind) {
        case BindingKind::constant:
        case BindingKind::type:
            made.keptMeanings.emplace_back(used.name, binding);
            continue;
        case BindingKind::local:
        case BindingKind::none:
        case BindingKind::partial:
        case BindingKind::broken:
            break;
        default:
            // The file's, or built in: in reach everywhere.
            continue;
        }
        const Operand value = resolve(used.name, used.span);
        if (value.kind == OperandKind::error) {
            made.keptMeanings.emplace_back(used.name, Binding::broken(causeOf(value), used.span.start));
            continue;
        }
        if (const std::optional<ErrorCause> told = listNotBuiltYet(value, "keeping ", " in an unnamed function")) {
            made.keptMeanings.emplace_back(used.name, Binding::broken(*told, used.span.start));
            continue;
        }
        made.keptNames.push_back(used.name);
        made.keptSpans.push_back(used.span);
        kept.push_back(valueOperand(materialize(value, value.type), value.type, used.span));
        for (const std::vector<base::NameId>& parts : used.parts) {
            // A look at a field keeps the field.
            std::vector<std::uint32_t> path = value.placePath;
            path.append_range(pathOf(value.type, parts));
            from.push_back({.local = value.placeLocal.value_or(value.id), .path = std::move(path)});
        }
    }
    program::BuiltType built = {.kind = program::BuiltKind::function,
                                .definition = static_cast<std::uint32_t>(context.functions.size())};
    for (const Operand& value : kept) {
        built.parts.push_back(value.type);
    }
    const Type type = context.program.types.intern(std::move(built));
    // The function value itself, which no name finds.
    Context::addParameter(made, {.value = Context::noDefinition}, first, type);
    for (std::uint32_t node = start; node < made.bodyBegin; ++node) {
        if (context.node(node).kind == parse::NodeKind::bindingName) {
            Context::addParameter(made, context.nameAt(node), context.nodeSpan(node), std::nullopt);
        }
    }
    context.functions.push_back(std::move(made));
    const program::InstructionId value = makeTuple(kept, type);
    keptFrom[value.value] = std::move(from);
    return valueOperand(value, type, span);
}

// In an unnamed function's body: what it kept, brought in reach by name.
void BodyChecker::defineKept() {
    if (!info->isUnnamed) {
        return;
    }
    for (const auto& [name, binding] : info->keptMeanings) {
        // The script's consts and the built-in types are in reach already.
        if (context.scopes.find(name).kind == BindingKind::none) {
            context.scopes.define(name, binding);
        }
    }
    const std::vector<Type> types = context.program.types.shape(*info->parameterTypes.front()).parts;
    for (std::uint32_t index = 0; index < types.size(); ++index) {
        const base::NameId name = info->keptNames[index];
        const program::InstructionId part =
            emit({.op = Op::readPlace, .type = types[index], .first = 0, .second = addPath({index})});
        const program::LocalId local = newLocal(name, types[index], info->keptSpans[index].start, LocalRole::kept);
        emit({.op = Op::writeLocal, .first = local.value, .second = part.value});
    }
}

/*
 * Before a call is checked: functions given to it become values, and a call through a function value becomes one of
 * the function it is, its arguments first made what a written type asks for. Run again when a paused body goes on, it
 * finds nothing left to do.
 */
void BodyChecker::prepareCall(std::uint32_t node) {
    if (context.node(node).kind != parse::NodeKind::call) {
        return;
    }
    const auto start = std::ranges::find(operands.rbegin(), operands.rend(), OperandKind::callStart, &Operand::kind);
    const auto firstArgument = static_cast<std::size_t>(operands.rend() - start);
    const std::size_t calleeAt = firstArgument - 2;
    const OperandKind kind = operands[calleeAt].kind;
    const bool throughValue = typeOf(operands[calleeAt]) && context.program.types.isFunction(operands[calleeAt].type);
    const bool isStruct = kind == OperandKind::type || kind == OperandKind::structWithBlanks;
    if (kind != OperandKind::function && kind != OperandKind::method && !isStruct && !throughValue) {
        return;
    }
    for (std::size_t index = firstArgument; index < operands.size(); ++index) {
        operands[index] = asValue(operands[index]);
    }
    if (throughValue) {
        operands[calleeAt] = calledThrough(operands[calleeAt], firstArgument);
    }
}

// Each argument made what a written type asks for, in its place; or the cause of one that can't be.
std::expected<void, ErrorCause> BodyChecker::takeInputs(const Operand& value, const std::vector<Type>& inputs,
                                                        std::size_t firstArgument) {
    const std::size_t count = operands.size() - firstArgument;
    const std::string_view name = context.textOf(value.span);
    if (inputs.size() != count) {
        return std::unexpected(
            context.reportError(diagnostics::Kind::wrongArgumentCount, value.span,
                                std::format("`{}` takes {}, but was given {}", name, counted(inputs.size()), count)));
    }
    for (std::size_t index = 0; index < count; ++index) {
        const Operand argument = operands[firstArgument + index];
        if (const std::expected<void, ErrorCause> fine = isValue(argument); !fine) {
            return fine;
        }
        if (!meets(argument, inputs[index])) {
            return std::unexpected(
                context.reportError(diagnostics::Kind::wrongArgumentType, argument.span,
                                    std::format("`{}` takes {} here, but this is {}", name, describe(inputs[index]),
                                                describeOperand(argument))));
        }
        operands[firstArgument + index] =
            valueOperand(widened(argument, inputs[index], argument.span), inputs[index], argument.span);
    }
    return {};
}

// The function a value is, as a call's callee; an error operand after telling a mistake in the arguments.
Operand BodyChecker::calledThrough(const Operand& value, std::size_t firstArgument) {
    const program::BuiltType called = context.program.types.shape(value.type);
    for (std::size_t index = firstArgument; index < operands.size(); ++index) {
        if (operands[index].argumentName) {
            return Operand::broken(
                context.reportError(diagnostics::Kind::notBuiltYet, operands[index].argumentNameSpan,
                                    "naming an argument isn't built yet when a function is called through a variable"),
                value.span);
        }
    }
    std::optional<Type> gives;
    if (called.element != Type::nothing) {
        const program::BuiltType signature = context.program.types.shape(called.element);
        if (const std::expected<void, ErrorCause> taken = takeInputs(value, signature.parts, firstArgument); !taken) {
            return Operand::broken(taken.error(), value.span);
        }
        gives = signature.element;
    }
    if (called.definition >= firstMathsDefinition) {
        return {.kind = OperandKind::maths,
                .span = value.span,
                .id = called.definition - firstMathsDefinition,
                .gives = gives};
    }
    const FunctionInfo& function = context.functions[called.definition];
    Operand callee = {.kind = OperandKind::function, .span = value.span, .id = called.definition, .gives = gives};
    const std::size_t count = operands.size() - firstArgument;
    if (function.isUnnamed) {
        callee.kind = OperandKind::method;
        const Type own = context.withSignature(value.type, Type::nothing);
        callee.writtenParts = {valueOperand(materialize(value, value.type), own, value.span)};
    } else if (count < function.defaults.size() && function.defaults[count]) {
        return Operand::broken(
            context.reportError(diagnostics::Kind::notBuiltYet, value.span,
                                std::format("leaving out `{}` isn't built yet when `{}` is called through a variable",
                                            context.names.text(function.parameterNames[count]),
                                            context.nameOf(function))),
            value.span);
    }
    return callee;
}

namespace {

// What a built-in function of one number gives for this type, as callMaths does; none for another type.
std::optional<Type> mathsGives(MathsFunction function, Type type) {
    if (!program::isNumber(type)) {
        return std::nullopt;
    }
    if (function == MathsFunction::floor || function == MathsFunction::round || function == MathsFunction::truncate) {
        return program::isWhole(type) ? type : Type::i64;
    }
    return program::isDecimal(type) ? type : Type::f64;
}

} // namespace

// What a built-in function gives for these inputs, in `given`; or why it can't be called with them.
Fit BodyChecker::mathsFit(Type function, const std::vector<Type>& inputs, Given& given) const {
    const std::string_view name = context.functionName(function);
    const auto maths =
        static_cast<MathsFunction>(context.program.types.shape(function).definition - firstMathsDefinition);
    if (maths == MathsFunction::clamp || maths == MathsFunction::fastPower) {
        return misfit(std::format("`{0}` can't be given by name yet; write `(a, b) => {0}(a, b)`", name));
    }
    if (inputs.size() != 1) {
        return misfit(std::format("`{}` takes 1 argument, not {}", name, inputs.size()));
    }
    given.type = mathsGives(maths, inputs.front());
    return given.type ? Fit{} : misfit(std::format("`{}` takes a number, not {}", name, describe(inputs.front())));
}

// The same for a function of the file's, whose body may have to be checked first.
Fit BodyChecker::calledFit(const Operand& value, const std::vector<Type>& inputs, Given& given) {
    const std::uint32_t definition = context.program.types.shape(value.type).definition;
    const FunctionInfo& called = context.functions[definition];
    if (called.brokenSignature) {
        return {.unknown = called.brokenSignature};
    }
    const std::string_view name = context.nameOf(called);
    OrderedArguments arguments = {.values = {}, .given = std::vector<bool>(called.parameterTypes.size(), true)};
    if (called.isUnnamed) {
        arguments.values.push_back(value);
    }
    const std::size_t unwritten = arguments.values.size();
    for (const Type input : inputs) {
        arguments.values.push_back({.kind = OperandKind::value, .span = value.span, .type = input});
    }
    if (arguments.values.size() != arguments.given.size()) {
        return misfit(
            std::format("`{}` takes {}, not {}", name, counted(arguments.given.size() - unwritten), inputs.size()));
    }
    for (std::size_t index = unwritten; index < arguments.values.size(); ++index) {
        const std::string_view parameter = context.names.text(called.parameterNames[index]);
        if (called.parameterMuts[index]) {
            return misfit(std::format("`{}` changes `{}`, which a function given here can't", name, parameter));
        }
        if (keptBy(called, index)) {
            return misfit(std::format("`{}` keeps `{}`, which a function given here can't yet", name, parameter));
        }
        if (called.parameterTypes[index] &&
            !takes(called, index, arguments.values[index], *called.parameterTypes[index])) {
            return misfit(std::format("`{}` takes {} for `{}`, not {}", name, describe(*called.parameterTypes[index]),
                                      parameter, describe(arguments.values[index].type)));
        }
    }
    if (!solvedBlanks(called, arguments)) {
        return misfit(std::format("`{}` can't take what it would be given", name));
    }
    const Fit inner = argumentsFit(called, arguments);
    if (inner.needs || inner.unknown) {
        return {.needs = inner.needs, .unknown = inner.unknown};
    }
    const std::optional<std::vector<Type>> key = inner.fits() ? copyKey(called, arguments) : std::nullopt;
    if (!key) {
        return misfit(std::format("`{}` can't take what it would be given", name));
    }
    // Told here, as a copy that can't be made would leave the answer unknown in silence.
    if (!uncalledBody && !called.returnWritten && !context.copyFor(definition, *key, value.span, copy)) {
        return misfit(std::format("`{}` keeps asking for a bigger copy of itself: {} deep", name,
                                  context.checkOptions.maxCopyDepth));
    }
    given = givenBy(definition, *key, value.span);
    return {};
}

// What a function value given without a type gives for these inputs, built-in or the file's.
Fit BodyChecker::calledWith(const Operand& value, const std::vector<Type>& inputs, Given& given) {
    return context.program.types.shape(value.type).definition >= firstMathsDefinition
               ? mathsFit(value.type, inputs, given)
               : calledFit(value, inputs, given);
}

// Whether the value is a function that takes what a written type gives it, and gives what it asks for; or a body to
// check first, to know what it gives.
Fit BodyChecker::signatureFit(const Operand& value, Type signature) {
    if (!typeOf(value) || !context.program.types.isFunction(value.type)) {
        return misfit("this is " + describeOperand(value));
    }
    const program::BuiltType function = context.program.types.shape(value.type);
    if (function.element == signature) {
        return {};
    }
    const program::BuiltType wanted = context.program.types.shape(signature);
    if (function.element != Type::nothing) {
        // A function given on: one giving a new list fits a type asking for a look, not the other way round.
        program::BuiltType had = context.program.types.shape(function.element);
        had.givesLook = wanted.givesLook;
        if (context.program.types.intern(std::move(had)) == signature) {
            return wanted.givesLook ? Fit{} : looksOnly(value, signature);
        }
        return misfit("this is " + describe(value.type));
    }
    Given given;
    Fit fit = calledWith(value, wanted.parts, given);
    if (!fit.fits()) {
        return fit;
    }
    if (given.needs) {
        return {.needs = given.needs};
    }
    if (!given.type) {
        return {.unknown = given.unknown.value()};
    }
    const Type gives = *given.type == Type::nothing ? context.program.types.nothingValue() : *given.type;
    if (!meets({.kind = OperandKind::value, .type = gives}, wanted.element)) {
        return misfit(std::format("`{}` gives {}, not {}", context.functionName(value.type), describe(*given.type),
                                  describe(wanted.element)));
    }
    return given.isLook && !wanted.givesLook ? looksOnly(value, signature) : Fit{};
}

namespace {

// `List[f64] -> look List[f64]`: a function's type as it would be written giving a look.
std::string withLookWritten(Context& context, Type signature) {
    program::BuiltType withLook = context.program.types.shape(signature);
    withLook.givesLook = true;
    return context.program.types.name(context.program.types.intern(std::move(withLook)), context.names,
                                      static_cast<std::size_t>(context.checkOptions.maxTypeDepth));
}

} // namespace

// A function giving a look where the written type asks for a list of the caller's own (docs/design/returned-lists.md).
Fit BodyChecker::looksOnly(const Operand& value, Type signature) {
    return {.misfits = {
                {.asked = nullptr,
                 .why = std::format("`{}` gives {} only to look at, not the caller's own", context.textOf(value.span),
                                    describe(context.program.types.shape(signature).element)),
                 .hint = withLookWritten(context, signature)}}};
}

// The same, told if it doesn't fit; `parameter` is the one taking it, its type `written` where it holds a blank.
std::expected<void, ErrorCause> BodyChecker::takenBySignature(const Operand& value, Type signature,
                                                              base::NameId parameter, std::optional<Type> written) {
    const Fit fit = signatureFit(value, signature);
    if (!fit.misfits.empty()) {
        const Misfit& misfit = fit.misfits.front();
        const std::string_view name = context.names.text(parameter);
        std::vector<diagnostics::Help> help;
        if (!misfit.hint.empty()) {
            const std::string shown = written ? withLookWritten(context, *written) : misfit.hint;
            help.push_back({.text = std::format("if looking is enough, write `{}: {}`", name, shown)});
        }
        return std::unexpected(context.reportError(
            diagnostics::Kind::wrongArgumentType, value.span,
            std::format("`{}` is {}, but {}", name, describe(signature), misfit.why), std::move(help)));
    }
    if (fit.unknown) {
        return std::unexpected(*fit.unknown);
    }
    if (fit.needs) {
        throw std::logic_error("a fit waiting on a body where none may wait");
    }
    return {};
}

} // namespace check
