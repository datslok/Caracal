#include "check/checker.h"

#include <algorithm>
#include <array>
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

std::string_view mathsName(std::uint32_t definition) {
    const auto function = static_cast<MathsFunction>(definition - firstMathsDefinition);
    return std::ranges::find(mathsNames(), function, &MathsName::function)->text;
}

std::string counted(std::size_t count) {
    return std::format("{} argument{}", count, count == 1 ? "" : "s");
}

// What a const's value has of a type: `nothing` for a number that has none yet, or one that couldn't be worked out.
Type constType(const ConstInfo& constant) {
    return constant.value ? constant.value->type : Type::nothing;
}

// Gives a const's value another type of the same shape; a number with no type keeps none.
void giveType(const program::TypeTable& types, Operand& held, Type type) {
    if (held.kind != OperandKind::writtenTuple) {
        held.type = held.type == Type::nothing ? Type::nothing : type;
        return;
    }
    held.type = type;
    for (std::size_t part = 0; part < held.writtenParts.size(); ++part) {
        giveType(types, held.writtenParts[part], types.shape(type).parts[part]);
    }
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
    program::BuiltType shape = program.types.shape(keepingAs(function, signature));
    shape.element = signature;
    return program.types.intern(std::move(shape));
}

// A first line for a function's written type. It has the name of the parameter taking it, so a call through it is told
// as `f`'s; its inputs have none.
FunctionInfo Context::askedBy(const program::BuiltType& signature, base::NameId parameter) {
    FunctionInfo asked = {.isAsked = true,
                          .nodes = {},
                          .name = parameter,
                          .nameSpan = {},
                          .returnWritten = true,
                          .returnsLook = signature.givenBack == program::GivenBack::look,
                          .returnsMut = program::isToChange(signature.givenBack),
                          .returnsSlice = signature.givenBack == program::GivenBack::sliceToChange,
                          .writtenReturnType = signature.element};
    for (const Type input : signature.parts) {
        addParameter(asked, {}, {}, input);
        asked.parameterKeeps.back() = signature.keepsInput(asked.parameterKeeps.size() - 1);
        asked.parameterMuts.back() = signature.mutsInput(asked.parameterMuts.size() - 1);
    }
    return asked;
}

// Any function of a written type, for checking a function taking one where it is written: only its types are known.
Type Context::anyFunction(Type signature, base::NameId parameter) {
    const auto [known, isNew] = anyFunctions.try_emplace({signature, parameter}, Type::nothing);
    if (isNew) {
        const Type any = program.types.intern(
            {.kind = program::BuiltKind::function, .definition = static_cast<std::uint32_t>(functions.size())});
        // Added first, as taking it as the signature looks it up.
        functions.push_back(askedBy(program.types.shape(signature), parameter));
        known->second = withSignature(any, signature);
    }
    return known->second;
}

// A parameter as a message names it: `xs`, or for an input of a function's type, which has no name, "its first
// input".
std::string Context::inputName(const FunctionInfo& info, std::size_t parameter) const {
    if (info.parameterNames[parameter] != base::NameId{}) {
        return std::format("`{}`", names.text(info.parameterNames[parameter]));
    }
    static constexpr std::array<std::string_view, 5> ordinals = {"first", "second", "third", "fourth", "fifth"};
    return parameter < ordinals.size() ? std::format("its {} input", ordinals[parameter])
                                       : std::format("its input {}", parameter + 1);
}

// The types an unnamed function's body rests on: of each variable it kept, then of each `T` and const.
std::vector<Type> Context::typesUsed(const FunctionInfo& unnamed) const {
    std::vector<Type> types = program.types.shape(*unnamed.parameterTypes.front()).parts;
    for (const auto& [name, binding] : unnamed.keptMeanings) {
        if (binding.kind == BindingKind::type) {
            types.push_back(static_cast<Type>(binding.id));
        } else if (binding.kind == BindingKind::constant) {
            types.push_back(constType(constants[binding.id]));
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
    return madeUnnamed({.origin = origin,
                        .types = std::move(types),
                        .keeps = functions[value.definition].parameterKeeps,
                        .muts = functions[value.definition].parameterMuts,
                        .dropsAnswer = functions[value.definition].returnWritten},
                       value.element);
}

// An unnamed function keeps and changes what the type it is taken as says, never saying so itself, and drops its
// call's answer where that asks for nothing, as if it said `-> nothing` (the user's choices,
// docs/design/function-values.md): a definition of its own, as its body then owns or changes that input or gives
// nothing. Any other as it is.
Type Context::keepingAs(Type function, Type signature) {
    const std::uint32_t definition = program.types.shape(function).definition;
    if (signature == Type::nothing || definition >= firstMathsDefinition || !functions[definition].isUnnamed) {
        return function;
    }
    const program::BuiltType& wanted = program.types.shape(signature);
    // The first parameter is the function value itself.
    std::vector<bool> keeps(functions[definition].parameterKeeps.size());
    std::vector<bool> muts(keeps.size());
    if (keeps.size() != wanted.parts.size() + 1) {
        return function;
    }
    for (std::size_t input = 0; input < wanted.parts.size(); ++input) {
        keeps[input + 1] = wanted.keepsInput(input);
        muts[input + 1] = wanted.mutsInput(input);
    }
    const bool dropsAnswer =
        wanted.givesNoValue && node(functions[definition].nodes.end - 2).kind == parse::NodeKind::call;
    if (keeps == functions[definition].parameterKeeps && muts == functions[definition].parameterMuts &&
        dropsAnswer == functions[definition].returnWritten) {
        return function;
    }
    return madeUnnamed({.origin = functions[definition].madeFrom.value_or(definition),
                        .types = typesUsed(functions[definition]),
                        .keeps = std::move(keeps),
                        .muts = std::move(muts),
                        .dropsAnswer = dropsAnswer},
                       Type::nothing);
}

// Whether a definition dropping its answer was made from this one. Grows with the definitions made from it.
bool Context::isGivenToDrop(std::uint32_t unnamed) const {
    const auto madeOf = [&](std::uint32_t origin) {
        return functionsMadeFrom.lower_bound(
            {.origin = origin, .types = {}, .keeps = {}, .muts = {}, .dropsAnswer = false});
    };
    return std::any_of(madeOf(unnamed), madeOf(unnamed + 1), [](const auto& made) { return made.first.dropsAnswer; });
}

// Whether a function value of one type is the same value as one of the other: the same function, or an unnamed one that
// keeps other inputs, then taken as a written type, or given on as one differing only in what it keeps or looks at.
bool Context::isSameFunction(const program::BuiltType& from, const program::BuiltType& to) const {
    if (from.parts != to.parts) {
        return false;
    }
    if (from.definition != to.definition) {
        if (from.definition >= firstMathsDefinition || to.definition >= firstMathsDefinition) {
            return false;
        }
        const FunctionInfo& one = functions[from.definition];
        const FunctionInfo& other = functions[to.definition];
        if (!one.isUnnamed || !other.isUnnamed ||
            one.madeFrom.value_or(from.definition) != other.madeFrom.value_or(to.definition) ||
            typesUsed(one) != typesUsed(other)) {
            return false;
        }
    }
    if (from.element == Type::nothing || from.element == to.element) {
        return true;
    }
    if (to.element == Type::nothing) {
        return false;
    }
    const program::BuiltType& had = program.types.shape(from.element);
    const program::BuiltType& wanted = program.types.shape(to.element);
    return had.parts == wanted.parts && (had.element == wanted.element || wanted.givesNoValue || wanted.givesSeveral);
}

// The one made from `origin` with these types and kept inputs, made once, taken as `signature`.
Type Context::madeUnnamed(UnnamedMade wanted, Type signature) {
    const auto taken = [&](Type own) {
        program::BuiltType shape = program.types.shape(own);
        shape.element = signature;
        return program.types.intern(std::move(shape));
    };
    const std::uint32_t origin = wanted.origin;
    const std::vector<Type>& types = wanted.types;
    if (types == typesUsed(functions[origin]) && wanted.keeps == functions[origin].parameterKeeps &&
        wanted.muts == functions[origin].parameterMuts && !wanted.dropsAnswer) {
        return taken(*functions[origin].parameterTypes.front());
    }
    if (const auto known = functionsMadeFrom.find(wanted); known != functionsMadeFrom.end()) {
        return taken(known->second);
    }
    FunctionInfo made = functions[origin];
    made.madeFrom = origin;
    made.copies.clear();
    made.failedWhereWritten = std::nullopt;
    made.parameterKeeps = wanted.keeps;
    made.parameterMuts = wanted.muts;
    if (wanted.dropsAnswer) {
        made.returnWritten = true;
        made.writtenReturnType = Type::nothing;
    }
    const std::size_t keptCount = program.types.shape(*made.parameterTypes.front()).parts.size();
    const auto keptEnd = types.begin() + static_cast<std::ptrdiff_t>(keptCount);
    const Type own = program.types.intern({.kind = program::BuiltKind::function,
                                           .parts = std::vector<Type>(types.begin(), keptEnd),
                                           .definition = static_cast<std::uint32_t>(functions.size())});
    made.parameterTypes.front() = own;
    auto next = keptEnd;
    for (auto& [name, binding] : made.keptMeanings) {
        if (binding.kind == BindingKind::type) {
            binding.id = static_cast<std::uint32_t>(*next++);
        } else if (binding.kind == BindingKind::constant) {
            const Type type = *next++;
            if (type != constType(constants[binding.id])) {
                ConstInfo constant = constants[binding.id];
                giveType(program.types, *constant.value, type);
                binding.id = static_cast<std::uint32_t>(constants.size());
                constants.push_back(std::move(constant));
            }
        }
    }
    functions.push_back(std::move(made));
    functionsMadeFrom.emplace(std::move(wanted), own);
    return taken(own);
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
    // The inputs in reach, each with how many functions it is inside. Counted here, not read from `shape`, as a
    // default's names are asked for before its range is started (bindBlanksBefore).
    std::vector<std::pair<base::NameId, std::uint32_t>> inputs;
    std::uint32_t inside = 0;
    std::vector<UsedName> used;
    for (std::uint32_t node = start; node < end; ++node) {
        const parse::NodeKind kind = context.node(node).kind;
        if (kind == parse::NodeKind::unnamedStart) {
            ++inside;
        } else if (kind == parse::NodeKind::unnamedFunction) {
            std::erase_if(inputs, [&](const auto& input) { return input.second == inside; });
            --inside;
        } else if (kind == parse::NodeKind::bindingName) {
            inputs.emplace_back(context.nameAt(node), inside);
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
        if (context.scopes.findTaken(name).kind == BindingKind::none) {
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
    const bool takesCondition =
        kind == OperandKind::listMethod && operands[calleeAt].id == static_cast<std::uint32_t>(ListMethod::removeWhere);
    if (kind != OperandKind::function && kind != OperandKind::method && !isStruct && !throughValue && !takesCondition) {
        return;
    }
    for (std::size_t index = firstArgument; index < operands.size(); ++index) {
        operands[index] = asValue(operands[index]);
    }
    if (throughValue) {
        operands[calleeAt] = calledThrough(operands[calleeAt], firstArgument);
    }
    if (takesCondition) {
        // Its elements' type says what the condition is given.
        if (const std::optional<ErrorCause> told = settleWhole(operands[calleeAt].writtenParts.front())) {
            operands[calleeAt] = Operand::broken(*told, operands[calleeAt].span);
        }
    }
}

// Each argument made what a written type asks for, in its place; or the cause of one that can't be.
std::expected<void, ErrorCause> BodyChecker::takeInputs(const Operand& value, const program::BuiltType& signature,
                                                        std::size_t firstArgument) {
    const std::vector<Type>& inputs = signature.parts;
    const std::size_t count = operands.size() - firstArgument;
    const std::string_view name = context.textOf(value.span);
    if (inputs.size() != count) {
        return std::unexpected(
            context.reportError(diagnostics::Kind::wrongArgumentCount, value.span,
                                std::format("`{}` takes {}, but was given {}", name, counted(inputs.size()), count)));
    }
    for (std::size_t index = 0; index < count; ++index) {
        Operand& argument = operands[firstArgument + index];
        if (const std::expected<void, ErrorCause> fine = isValue(argument); !fine) {
            return fine;
        }
        if (!meets(argument, inputs[index])) {
            return std::unexpected(
                context.reportError(diagnostics::Kind::wrongArgumentType, argument.span,
                                    std::format("`{}` takes {} here, but this is {}", name, describe(inputs[index]),
                                                describeOperand(argument))));
        }
        if (signature.keepsInput(index)) {
            if (const std::optional<ErrorCause> told = mayOwn(argument, "", inputs[index])) {
                return std::unexpected(*told);
            }
        } else if (!signature.mutsInput(index)) {
            // Asked here, as the value that replaces the argument below no longer says what changed it.
            if (const std::optional<ErrorCause> told = refuseChangedUnread(argument)) {
                return std::unexpected(*told);
            }
        }
    }
    // Handed over before the others are read, so one that is the same list is told as read after its move.
    for (std::size_t index = 0; index < count; ++index) {
        if (signature.keepsInput(index) && holdsList(operands[firstArgument + index])) {
            handOver(firstArgument + index, inputs[index], std::string(name));
        }
    }
    for (std::size_t index = 0; index < count; ++index) {
        const Operand argument = operands[firstArgument + index];
        if (signature.mutsInput(index)) {
            continue;
        }
        if (!signature.keepsInput(index) || !holdsList(argument)) {
            operands[firstArgument + index] =
                valueOperand(widened(argument, inputs[index], argument.span), inputs[index], argument.span);
        }
    }
    return {};
}

// An argument its function's type says is kept goes into a nameless variable: a function that keeps it takes it from
// there, and one that only looks leaves it to be freed after the call.
void BodyChecker::handOver(std::size_t argument, Type type, const std::string& to) {
    const Operand given = operands[argument];
    // Not among what the line still reads.
    operands[argument] = {.kind = OperandKind::nothing, .span = given.span};
    const program::InstructionId value = own(given, type, MovedInto::kept, to);
    const program::LocalId local = addLocal({}, type, LocalRole::variable);
    emit({.op = Op::writeLocal, .first = local.value, .second = value.value});
    noteListMade({.local = local.value}, given.span);
    operands[argument] = {.kind = OperandKind::local, .span = given.span, .type = type, .id = local.value};
}

// The function a value is, as a call's callee; an error operand after telling a mistake in the arguments.
bool BodyChecker::isJoinedFilesFunction(const Operand& value) const {
    const std::uint32_t definition = context.program.types.shape(value.type).definition;
    return definition < firstMathsDefinition &&
           context.files.fileAt(context.functions[definition].nameSpan.start) != context.tokens.file;
}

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
    bool givesNoValue = false;
    std::optional<Type> asked;
    if (called.element != Type::nothing) {
        const program::BuiltType signature = context.program.types.shape(called.element);
        if (const std::expected<void, ErrorCause> taken = takeInputs(value, signature, firstArgument); !taken) {
            return Operand::broken(taken.error(), value.span);
        }
        gives = signature.element;
        givesNoValue = signature.givesNoValue;
        asked = called.element;
    }
    if (called.definition >= firstMathsDefinition) {
        return {.kind = OperandKind::maths,
                .span = value.span,
                .id = called.definition - firstMathsDefinition,
                .gives = gives,
                .givesNoValue = givesNoValue,
                .signature = asked};
    }
    const FunctionInfo& function = context.functions[called.definition];
    Operand callee = {.kind = OperandKind::function,
                      .span = value.span,
                      .id = called.definition,
                      .gives = gives,
                      .givesNoValue = givesNoValue,
                      .signature = asked};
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

// What a function of the file's is called with for these inputs: first itself, if unnamed, as it holds what it kept.
OrderedArguments BodyChecker::argumentsOf(const Operand& value, const std::vector<Type>& inputs) const {
    const FunctionInfo& called = context.functions[context.program.types.shape(value.type).definition];
    OrderedArguments arguments = {.values = {}, .given = std::vector<bool>(called.parameterTypes.size(), true)};
    if (called.isUnnamed) {
        arguments.values.push_back(value);
    }
    for (const Type input : inputs) {
        arguments.values.push_back({.kind = OperandKind::value, .span = value.span, .type = input});
    }
    // More or fewer inputs than it takes is told by the caller.
    if (arguments.values.size() == arguments.given.size()) {
        takeOneAsSeveral(called, arguments);
    }
    return arguments;
}

// "to take a slice too, write `mut xs: slice List[f64]`", where its own first line may say it: its type a list.
std::optional<diagnostics::Help> saySliceHelp(const Context& context, const FunctionInfo& called,
                                              std::size_t parameter) {
    const std::optional<Type> own =
        called.parameterTypes[parameter] ? called.parameterTypes[parameter] : called.parameterPatterns[parameter];
    if (!own || !context.program.types.isList(*own)) {
        return std::nullopt;
    }
    // After the name and its colon.
    const base::Span type = context.spanOf({.value = called.parameterTokens[parameter].value + 2});
    const std::string list =
        context.program.types.name(*own, context.names, static_cast<std::size_t>(context.checkOptions.maxTypeDepth));
    return diagnostics::Help{.text = std::format("to take a slice too, write `mut {}: slice {}`",
                                                 context.names.text(called.parameterNames[parameter]), list),
                             .fix = diagnostics::Fix{.sureness = diagnostics::Sureness::maybe,
                                                     .edits = {{.span = {.start = type.start}, .text = "slice "}}}};
}

// Why a function whose first line takes only a whole list doesn't fit where `mut slice` is asked, the first such input
// (docs/design/slices-as-inputs.md). One with no type written is told by its body (noteTakesSlices).
std::optional<Misfit> BodyChecker::wholeListMisfit(const FunctionInfo& called, std::size_t unwritten,
                                                   const program::BuiltType& wanted) const {
    std::vector<bool> takes = wanted.slices;
    std::optional<std::size_t> first;
    for (std::size_t input = 0; input < takes.size(); ++input) {
        const std::size_t index = input + unwritten;
        if (takes[input] && called.takesOnlyWhole(index)) {
            takes[input] = false;
            first = first.value_or(index);
        }
    }
    if (!first) {
        return std::nullopt;
    }
    const std::string_view parameter = context.names.text(called.parameterNames[*first]);
    return Misfit{.asked = nullptr,
                  .why = std::format("`{}` takes only a whole list for `{}`", context.nameOf(called), parameter),
                  .slices = std::move(takes),
                  .saySlice = saySliceHelp(context, called, *first)};
}

// The same for a function of the file's, whose body may have to be checked first.
Fit BodyChecker::calledFit(const Operand& value, const program::BuiltType& wanted, Given& given) {
    const std::vector<Type>& inputs = wanted.parts;
    const std::uint32_t definition = context.program.types.shape(value.type).definition;
    const FunctionInfo& called = context.functions[definition];
    if (called.brokenSignature) {
        return {.unknown = called.brokenSignature};
    }
    const std::string_view name = context.nameOf(called);
    const OrderedArguments arguments = argumentsOf(value, inputs);
    const std::size_t unwritten = arguments.values.size() - inputs.size();
    if (arguments.values.size() != arguments.given.size()) {
        return misfit(
            std::format("`{}` takes {}, not {}", name, counted(arguments.given.size() - unwritten), inputs.size()));
    }
    for (std::size_t index = unwritten; index < arguments.values.size(); ++index) {
        const std::string_view parameter = context.names.text(called.parameterNames[index]);
        // One that only looks fits where `mut` is asked (the user's choice, docs/design/function-values.md).
        if (called.parameterMuts[index] && !wanted.mutsInput(index - unwritten)) {
            Fit lent = misfit(std::format("`{}` changes `{}`, which is only lent to it", name, parameter));
            for (std::size_t input = 0; input < inputs.size(); ++input) {
                lent.misfits.front().muts.push_back(wanted.mutsInput(input) || called.parameterMuts[input + unwritten]);
            }
            return lent;
        }
        // A small value is copied, so keeping one takes nothing that is only lent.
        if (keptBy(called, index) && !wanted.keepsInput(index - unwritten) && holdsList(arguments.values[index])) {
            Fit lent = misfit(std::format("`{}` keeps `{}`, which is only lent to it", name, parameter));
            for (std::size_t input = 0; input < inputs.size(); ++input) {
                const bool takes = keptBy(called, input + unwritten) && context.program.types.holdsList(inputs[input]);
                lent.misfits.front().keeps.push_back(wanted.keepsInput(input) || takes);
            }
            return lent;
        }
        const bool isLentAlone =
            arguments.values[index].isAlone && holdsList(arguments.values[index].writtenParts.front());
        if (called.parameterTypes[index] &&
            (isLentAlone || !takes(called, index, arguments.values[index], *called.parameterTypes[index]))) {
            const Type taken = *called.parameterTypes[index];
            return misfit(
                std::format("`{}` takes {} for `{}`, not {}", name,
                            called.takesSeveral(index) && !isLentAlone ? describeSeveral(taken) : describe(taken),
                            parameter, describe(inputs[index - unwritten])));
        }
    }
    if (std::optional<Misfit> whole = wholeListMisfit(called, unwritten, wanted)) {
        return {.misfits = {std::move(*whole)}};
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
    given = givenBy(definition, *key, value.span, program::isToChange(wanted.givenBack));
    return {};
}

// What a function value given without a type gives for the inputs of a written one, built-in or the file's.
Fit BodyChecker::calledWith(const Operand& value, Type signature, Given& given) {
    const program::BuiltType wanted = context.program.types.shape(signature);
    Operand taken = value;
    taken.type = context.keepingAs(value.type, signature);
    return context.program.types.shape(taken.type).definition >= firstMathsDefinition
               ? mathsFit(taken.type, wanted.parts, given)
               : calledFit(taken, wanted, given);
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
        // A function given on: by its type alone.
        program::BuiltType had = context.program.types.shape(function.element);
        const Given gives = givenAs(had.element, had.givenBack);
        const std::vector<bool> keeps = had.keeps;
        const std::vector<bool> muts = had.muts;
        const std::vector<bool> slices = had.slices;
        had.givenBack = wanted.givenBack;
        had.keeps = wanted.keeps;
        had.muts = wanted.muts;
        had.slices = wanted.slices;
        had.givesNoValue = wanted.givesNoValue;
        // One giving a thing, or a list, fits where either is asked, not the other way round.
        if (wanted.givesSeveral || wanted.givesNoValue) {
            had.givesSeveral = wanted.givesSeveral;
        }
        if (wanted.givesSeveral && had.element == context.program.types.shape(wanted.element).element) {
            had.element = wanted.element;
        }
        // Where nothing is asked, any answer is dropped, a look too.
        had.element = wanted.givesNoValue ? wanted.element : had.element;
        if (context.program.types.intern(std::move(had)) == signature) {
            // One that only looks fits where `keep` is asked (the user's choice, docs/design/parameters.md), not the
            // other way round.
            std::vector<bool> either(wanted.parts.size());
            bool keepsLent = false;
            for (std::size_t input = 0; input < either.size(); ++input) {
                const bool kept = input < keeps.size() && keeps[input];
                either[input] = kept || wanted.keepsInput(input);
                keepsLent =
                    keepsLent || (kept && !wanted.keepsInput(input) && context.mayHoldLists(wanted.parts[input]));
            }
            if (keepsLent) {
                Fit lent = misfit(std::format("`{}` keeps what is only lent to it", context.textOf(value.span)));
                lent.misfits.front().keeps = std::move(either);
                return lent;
            }
            // One that may change fits only where `mut` is asked.
            std::vector<bool> eitherMut(wanted.parts.size());
            bool changesLent = false;
            for (std::size_t input = 0; input < eitherMut.size(); ++input) {
                const bool changed = input < muts.size() && muts[input];
                eitherMut[input] = changed || wanted.mutsInput(input);
                changesLent = changesLent || (changed && !wanted.mutsInput(input));
            }
            if (changesLent) {
                Fit lent = misfit(std::format("`{}` changes what is only lent to it", context.textOf(value.span)));
                lent.misfits.front().muts = std::move(eitherMut);
                return lent;
            }
            // One that may be given a slice fits where a whole list is given, not the other way round.
            std::vector<bool> takes = wanted.slices;
            for (std::size_t input = 0; input < takes.size(); ++input) {
                const bool changed = input < muts.size() && muts[input];
                takes[input] = takes[input] && (!changed || (input < slices.size() && slices[input]));
            }
            if (takes != wanted.slices) {
                return {.misfits = {{.asked = nullptr,
                                     .why = "the function given takes only a whole list",
                                     .slices = std::move(takes)}}};
            }
            return wanted.givesNoValue ? Fit{} : givenBackFit(value, gives, wanted);
        }
        return misfit("this is " + describe(value.type));
    }
    Given given;
    Fit fit = calledWith(value, signature, given);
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
    if (wanted.givesNoValue) {
        // Its answer is dropped, as on a line of its own (the user's choice, docs/design/function-values.md).
        return !context.program.types.isNothing(gives) && onlyWorksOut(value)
                   ? misfit(std::format("`{}` works out a value and does nothing with it",
                                        context.functionName(value.type)))
                   : Fit{};
    }
    // One changed where it lies is never turned into another type.
    const Operand answer = {.kind = OperandKind::value, .type = gives};
    const Operand result = wanted.givesSeveral && isOneThing(answer) ? asSeveral(answer) : answer;
    if (program::isToChange(wanted.givenBack) ? !fits(result, wanted.element) : !meets(result, wanted.element)) {
        if (const std::optional<ErrorCause> broken = brokenForTuple(gives, wanted.element)) {
            return {.unknown = broken};
        }
        return misfit(std::format("`{}` gives {}, not {}", context.functionName(value.type), describe(*given.type),
                                  wanted.givesSeveral ? describeSeveral(wanted.element) : describe(wanted.element)));
    }
    return givenBackFit(value, given, wanted);
}

namespace {

// `List[f64] -> look List[f64]`: a function's type as it would be written giving that instead.
std::string withGivenBackWritten(Context& context, Type signature, program::GivenBack given) {
    program::BuiltType other = context.program.types.shape(signature);
    other.givenBack = given;
    other.givesSeveral = false;
    return context.program.types.name(context.program.types.intern(std::move(other)), context.names,
                                      static_cast<std::size_t>(context.checkOptions.maxTypeDepth));
}

} // namespace

// Whether this is an unnamed function written right here whose body calls nothing, `x => x * 2`: alone on a line, its
// body would be a mistake too (checkValueUsed). One in a variable may be called on a line, so it may be given.
bool BodyChecker::onlyWorksOut(const Operand& value) const {
    const std::uint32_t definition = context.program.types.shape(value.type).definition;
    if (definition >= firstMathsDefinition || !context.functions[definition].isUnnamed) {
        return false;
    }
    const FunctionInfo& unnamed = context.functions[definition];
    const base::Position made = unnamed.nameSpan.start;
    const bool isWrittenHere = value.span.start <= made && made.value < value.span.start.value + value.span.length;
    return isWrittenHere && context.node(unnamed.nodes.end - 2).kind != parse::NodeKind::call;
}

// Whether what a function gives is what its written type says of it: the caller's own, or a part of what it was given,
// to look at or to change (docs/design/given-back-to-change.md).
Fit BodyChecker::givenBackFit(const Operand& value, const Given& given, const program::BuiltType& wanted) const {
    std::optional<GivenMisfit> wrong =
        givenMisfit(given, wanted.givenBack, std::format("`{}`", context.textOf(value.span)));
    if (!wrong) {
        return {};
    }
    // One thing only to look at makes no list to look at, so no other type fits it.
    const bool isAlone = wanted.givesSeveral && isOneThing({.kind = OperandKind::value, .type = *given.type});
    return {.misfits = {{.asked = nullptr,
                         .why = std::move(wrong->why),
                         .hint = std::move(wrong->whenEnough),
                         .givenBack = isAlone ? std::nullopt : std::optional(wrong->instead)}}};
}

// What to write for a function keeping what its type only lends, `f: keep List[f64] -> Curve`.
static std::string withKeepsWritten(Context& context, Type signature, const std::vector<bool>& keeps) {
    program::BuiltType keeping = context.program.types.shape(signature);
    keeping.keeps = keeps;
    return context.program.types.name(context.program.types.intern(std::move(keeping)), context.names,
                                      static_cast<std::size_t>(context.checkOptions.maxTypeDepth));
}

// What to write for a function changing what its type only lends, `f: mut List[f64] -> nothing`.
static std::string withMutsWritten(Context& context, Type signature, const std::vector<bool>& muts) {
    program::BuiltType changing = context.program.types.shape(signature);
    changing.muts = muts;
    return context.program.types.name(context.program.types.intern(std::move(changing)), context.names,
                                      static_cast<std::size_t>(context.checkOptions.maxTypeDepth));
}

// The type with `slice` before these inputs alone, `f: mut List[f64] -> nothing` where only whole lists are given.
static std::string withSlicesWritten(Context& context, Type signature, const std::vector<bool>& slices) {
    program::BuiltType whole = context.program.types.shape(signature);
    whole.slices = std::ranges::contains(slices, true) ? slices : std::vector<bool>{};
    return context.program.types.name(context.program.types.intern(std::move(whole)), context.names,
                                      static_cast<std::size_t>(context.checkOptions.maxTypeDepth));
}

// What says that a call's parameter takes only a whole list; none where it may be given a slice, or its body tells.
std::optional<WholeAsked> BodyChecker::wholeAsked(const FunctionInfo& called, const Operand& callee,
                                                  std::size_t parameter) {
    const WholeAsked asked = {.definition = callee.id, .parameter = parameter};
    if (!callee.signature) {
        return called.takesOnlyWhole(parameter) ? std::optional(asked) : std::nullopt;
    }
    // An unnamed function is first given itself, which its type doesn't say.
    const std::size_t unwritten = callee.writtenParts.size();
    const program::BuiltType& signature = context.program.types.shape(*callee.signature);
    if (parameter < unwritten || !signature.mutsInput(parameter - unwritten) ||
        signature.slicesInput(parameter - unwritten)) {
        return std::nullopt;
    }
    return WholeAsked{.definition = callee.id,
                      .parameter = parameter,
                      .signature = callee.signature,
                      .input = parameter - unwritten,
                      .callee = callee.span};
}

// `f: mut List[f64] -> nothing`, or the called function's name.
std::string wholeAsker(Context& context, const WholeAsked& whole) {
    if (!whole.signature) {
        return std::string(context.nameOf(context.functions[whole.definition]));
    }
    const std::vector<bool> slices = context.program.types.shape(*whole.signature).slices;
    return std::format("{}: {}", context.textOf(whole.callee), withSlicesWritten(context, *whole.signature, slices));
}

// What to write for it to take a slice too, if a word does it.
std::optional<diagnostics::Help> takeSliceHelp(Context& context, const WholeAsked& whole) {
    if (!whole.signature) {
        return saySliceHelp(context, context.functions[whole.definition], whole.parameter);
    }
    const program::BuiltType signature = context.program.types.shape(*whole.signature);
    std::vector<bool> slices = signature.slices;
    slices.resize(signature.parts.size());
    slices[whole.input] = true;
    return diagnostics::Help{.text = std::format("to give it a slice too, write `{}: {}`", context.textOf(whole.callee),
                                                 withSlicesWritten(context, *whole.signature, slices))};
}

// A function given to `parameter`, whose type `written` says it may be given a slice: with no type of its own for that
// input its body tells whether it can, once every body is checked, as for a slice given to it.
void BodyChecker::noteTakesSlices(const Operand& value, Type signature, base::NameId parameter, Type written) {
    Operand taken = value;
    taken.type = context.keepingAs(value.type, signature);
    const program::BuiltType function = context.program.types.shape(taken.type);
    const program::BuiltType wanted = context.program.types.shape(signature);
    if (wanted.slices.empty() || function.element != Type::nothing || function.definition >= firstMathsDefinition) {
        return;
    }
    const FunctionInfo& called = context.functions[function.definition];
    const OrderedArguments arguments = argumentsOf(taken, wanted.parts);
    const std::size_t unwritten = arguments.values.size() - wanted.parts.size();
    std::vector<std::size_t> toldByBody;
    for (std::size_t input = 0; input < wanted.parts.size(); ++input) {
        const std::size_t index = input + unwritten;
        if (wanted.slicesInput(input) && called.parameterMuts[index] && !called.typeIsWritten(index)) {
            toldByBody.push_back(input);
        }
    }
    // An uncalled body makes no copy; each call of the function around it asks again.
    const std::optional<std::vector<Type>> key =
        uncalledBody || toldByBody.empty() ? std::nullopt : copyKey(called, arguments);
    const std::optional<std::uint32_t> made =
        key ? context.copyFor(function.definition, *key, value.span, copy) : std::nullopt;
    if (!made) {
        return;
    }
    const std::string_view name = context.names.text(parameter);
    for (const std::size_t input : toldByBody) {
        std::vector<bool> others = wanted.slices;
        others[input] = false;
        context.windowCalls.given.push_back(
            {.to = {.copy = *made, .parameter = static_cast<std::uint32_t>(input + unwritten)},
             .argument = value.span,
             .asked = std::format("{}: {}", name, withSlicesWritten(context, written, wanted.slices)),
             .wholeHelp = std::format("to give it only whole lists, write `{}: {}`", name,
                                      withSlicesWritten(context, written, others))});
    }
}

// The same, told if it doesn't fit; `parameter` is the one taking it, its type `written` where it holds a blank.
std::expected<void, ErrorCause> BodyChecker::takenBySignature(const Operand& value, Type signature,
                                                              const FunctionInfo& called, std::size_t index,
                                                              std::optional<Type> written) {
    const base::NameId parameter = called.parameterNames[index];
    const Fit fit = signatureFit(value, signature);
    if (!fit.misfits.empty()) {
        const Misfit& misfit = fit.misfits.front();
        const std::string_view name = context.names.text(parameter);
        // Nobody can rewrite a line of animate.car's.
        const bool isPrograms = context.files.fileAt(called.nameSpan.start) == context.tokens.file;
        std::vector<diagnostics::Help> help;
        if (isPrograms && misfit.givenBack) {
            help.push_back(
                {.text = std::format("{}, write `{}: {}`", misfit.hint, name,
                                     withGivenBackWritten(context, written.value_or(signature), *misfit.givenBack))});
        }
        if (isPrograms && !misfit.keeps.empty()) {
            help.push_back({.text = std::format("to hand it over, write `{}: {}`", name,
                                                withKeepsWritten(context, written.value_or(signature), misfit.keeps))});
        }
        if (isPrograms && !misfit.muts.empty()) {
            help.push_back({.text = std::format("to let it change it, write `{}: {}`", name,
                                                withMutsWritten(context, written.value_or(signature), misfit.muts))});
        }
        if (misfit.saySlice) {
            help.push_back(*misfit.saySlice);
        }
        if (isPrograms && misfit.slices) {
            help.push_back(
                {.text = std::format("to give it only whole lists, write `{}: {}`", name,
                                     withSlicesWritten(context, written.value_or(signature), *misfit.slices))});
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
    noteTakesSlices(value, signature, parameter, written.value_or(signature));
    return {};
}

} // namespace check
