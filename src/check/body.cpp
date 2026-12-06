#include "check/checker.h"

#include <algorithm>
#include <charconv>
#include <format>
#include <limits>
#include <stdexcept>

namespace check {

namespace {

using program::Op;
using program::Type;

bool isLogic(const Context& context, std::uint32_t node) {
    const parse::NodeKind kind = context.node(node).kind;
    if (kind == parse::NodeKind::chainedComparison) {
        return true;
    }
    const lex::TokenKind token = context.tokenKind(node);
    return kind == parse::NodeKind::infixOperator &&
           (token == lex::TokenKind::andKeyword || token == lex::TokenKind::orKeyword);
}

// A decimal's text, kept by the lexer until now, with its underscores left out.
std::string decimalDigits(std::string_view text) {
    std::string digits;
    std::ranges::copy_if(text, std::back_inserter(digits), [](char letter) { return letter != '_'; });
    return digits;
}

// A written decimal: its nearest f64, and its nearest f32 in case it meets one.
Operand decimalOperand(std::string_view text, base::Span span) {
    const std::string digits = decimalDigits(text);
    double value = 0;
    std::from_chars(digits.data(), digits.data() + digits.size(), value);
    return {.kind = OperandKind::decimalNumber, .span = span, .decimal = value, .decimalF32 = nearestF32(digits)};
}

} // namespace

BodyChecker::BodyChecker(Context& context, std::optional<program::FunctionId> function,
                         std::optional<std::uint32_t> copy)
    : context(context), function(function.value_or(program::FunctionId{})), copy(copy) {
    if (!function) {
        scratch.emplace();
    }
    context.scopes.open();
    blocks.push_back({.owner = BlockOwner::body});
    if (!copy) {
        return;
    }
    info = &context.functions[context.copies[*copy].definition];
    defineParameters(context.copies[*copy].parameterTypes);
}

BodyChecker::BodyChecker(Context& context, UncalledDefinition uncalled)
    : context(context), info(&context.functions[uncalled.definition]), uncalledBody(true) {
    scratch.emplace();
    context.scopes.open();
    blocks.push_back({.owner = BlockOwner::body});
    std::vector<Type> types;
    for (const std::optional<Type>& type : info->parameterTypes) {
        types.push_back(type.value_or(Type::nothing));
    }
    defineParameters(types);
}

// A parameter of type nothing, as one left out in an uncalled body or written wrong, is taken as already reported.
void BodyChecker::defineParameters(const std::vector<Type>& types) {
    for (std::size_t index = 0; index < info->parameterNames.size(); ++index) {
        const base::NameId name = info->parameterNames[index];
        const Type type = types[index];
        const bool typed = type != Type::nothing;
        if (mayDefine(name, info->parameterSpans[index], nullptr)) {
            newLocal(name, type, info->parameterSpans[index].start, typed ? LocalRole::parameter : LocalRole::broken);
        } else {
            // A second parameter of one name still takes its place, so the others keep theirs.
            clashingParameters.push_back(name);
            const auto id = program::LocalId{.value = static_cast<std::uint32_t>(body().locals.size())};
            body().locals.push({.name = name, .type = type, .storage = id});
            roles.push_back(LocalRole::broken);
        }
    }
}

void BodyChecker::checkNodes(parse::NodeRange range) {
    queue(range);
    if (run()) {
        throw std::logic_error("a checker with no function of its own paused");
    }
}

void BodyChecker::queue(parse::NodeRange range) {
    queued.push_back(range);
}

std::optional<std::uint32_t> BodyChecker::run() {
    for (; nextRange < queued.size(); ++nextRange) {
        const parse::NodeRange range = queued[nextRange];
        if (!rangeStarted) {
            startRange(range);
        }
        for (; cursor < range.end; ++cursor) {
            if (const std::optional<std::uint32_t> needed = bodyNeededAt(cursor)) {
                return needed;
            }
            while (nextStart < shortCircuitStarts.size() && shortCircuitStarts[nextStart].first < cursor) {
                ++nextStart;
            }
            if (nextStart < shortCircuitStarts.size() && shortCircuitStarts[nextStart].first == cursor) {
                startShortCircuit(shortCircuitStarts[nextStart].second);
            }
            if (context.node(cursor).kind == parse::NodeKind::functionStart) {
                context.report(diagnostics::Kind::notBuiltYet, context.nodeSpan(cursor),
                               "a function inside a block isn't built yet");
                cursor = shape->closingOf(cursor);
                continue;
            }
            visit(cursor);
        }
        rangeStarted = false;
    }
    return std::nullopt;
}

void BodyChecker::hideNames() {
    hidden = context.scopes.hide();
}

void BodyChecker::showNames() {
    context.scopes.show(std::move(hidden));
    hidden = {};
}

void BodyChecker::startRange(parse::NodeRange range) {
    shape.emplace(context.tree, range);
    shortCircuitStarts.clear();
    rangeIntervals.clear();
    for (auto node = static_cast<std::uint32_t>(range.begin); node < range.end; ++node) {
        if (isLogic(context, node)) {
            shortCircuitStarts.emplace_back(shape->subtreeBegin(node - 1), node);
        }
        noteRangeInterval(node);
    }
    std::ranges::sort(shortCircuitStarts);
    std::ranges::sort(rangeIntervals);
    nextStart = 0;
    cursor = static_cast<std::uint32_t>(range.begin);
    rangeStarted = true;
}

/*
 * At a call of a copy whose return type is left out and whose body no one has started: that copy, made here if it is
 * the first call with these types, which must be checked before this call can be. The scratch checker for the
 * script's consts never waits: a const can't call anything, and says so.
 */
std::optional<std::uint32_t> BodyChecker::bodyNeededAt(std::uint32_t node) {
    if (scratch || context.node(node).kind != parse::NodeKind::call) {
        return std::nullopt;
    }
    const auto start = std::ranges::find(operands.rbegin(), operands.rend(), OperandKind::callStart, &Operand::kind);
    if (start == operands.rend() || std::next(start) == operands.rend()) {
        return std::nullopt;
    }
    const Operand& callee = *std::next(start);
    if (callee.kind != OperandKind::function) {
        return std::nullopt;
    }
    const FunctionInfo& called = context.functions[callee.id];
    const std::vector<Operand> arguments(start.base(), operands.end());
    const std::optional<std::vector<Type>> key = copyKey(called, arguments);
    if (!key) {
        return std::nullopt;
    }
    const std::uint32_t needed = context.copyFor(callee.id, *key, joined(callee.span, context.nodeSpan(node)), copy);
    if (called.returnWritten || context.copies[needed].state != BodyState::unchecked) {
        return std::nullopt;
    }
    return needed;
}

Operand BodyChecker::pop() {
    if (operands.empty()) {
        throw std::logic_error("the checker's operand stack ran out");
    }
    Operand top = operands.back();
    operands.pop_back();
    return top;
}

void BodyChecker::visit(std::uint32_t node) {
    const base::Span span = context.nodeSpan(node);
    switch (context.node(node).kind) {
    case parse::NodeKind::name:
        operands.push_back(resolve(context.nameAt(node), span));
        return;
    case parse::NodeKind::integer: {
        const lex::Token& token = context.tokens.tokens[context.node(node).token];
        // Whether it fits is settled once it meets a type (constant, expressions.cpp).
        operands.push_back({.kind = OperandKind::wholeNumber,
                            .span = span,
                            .whole = context.tokens.integers[lex::IntegerId{.value = token.payload()}]});
        return;
    }
    case parse::NodeKind::decimal:
        operands.push_back(decimalOperand(context.textOf(span), span));
        return;
    case parse::NodeKind::bindingName:
        // `second` marks where its value's instructions begin, so a const's can be taken back out.
        operands.push_back({.kind = OperandKind::binding,
                            .span = span,
                            .id = context.nameAt(node).value,
                            .second = static_cast<std::uint32_t>(body().instructions.size())});
        return;
    case parse::NodeKind::parenStart:
        operands.push_back({.kind = OperandKind::parenStart, .span = span});
        return;
    case parse::NodeKind::paren: {
        Operand inner = pop();
        const Operand start = pop();
        inner.span = joined(start.span, span);
        operands.push_back(inner);
        return;
    }
    case parse::NodeKind::tuple:
        operands.push_back(tuple(span));
        return;
    case parse::NodeKind::partName:
        operands.push_back({.kind = OperandKind::partName, .span = span, .id = context.nameAt(node).value});
        return;
    case parse::NodeKind::namedPart:
    case parse::NodeKind::typedPart: {
        Operand value = pop();
        const Operand name = pop();
        value.partName = base::NameId{.value = name.id};
        value.partNameSpan = name.span;
        value.partTyped = context.node(node).kind == parse::NodeKind::typedPart;
        operands.push_back(value);
        return;
    }
    case parse::NodeKind::dotName:
        operands.push_back(partNamed(node, pop()));
        return;
    case parse::NodeKind::callStart:
        operands.push_back({.kind = OperandKind::callStart, .span = span});
        return;
    case parse::NodeKind::indexStart:
        operands.push_back({.kind = OperandKind::indexStart, .span = span});
        return;
    case parse::NodeKind::index:
        operands.push_back(index(span));
        return;
    case parse::NodeKind::call:
        operands.push_back(call(node));
        return;
    case parse::NodeKind::prefixOperator:
        operands.push_back(prefix(node, pop()));
        return;
    case parse::NodeKind::infixOperator:
    case parse::NodeKind::comparison: {
        const Operand right = pop();
        const Operand left = pop();
        operands.push_back(isLogic(context, node) ? endShortCircuit(left, right) : infix(node, left, right));
        return;
    }
    case parse::NodeKind::conversion: {
        const Operand target = pop();
        const Operand value = pop();
        operands.push_back(convert(span, value, target));
        return;
    }
    case parse::NodeKind::chainedComparison: {
        const Operand right = pop();
        const Operand left = pop();
        operands.push_back(chainedComparison(context.tokenKind(node), span, left, right));
        return;
    }
    case parse::NodeKind::expressionStatement:
        pop();
        statementReturns(false);
        return;
    case parse::NodeKind::typeAnnotation:
        operands.push_back(annotation(pop()));
        return;
    case parse::NodeKind::definition: {
        const Operand value = pop();
        const Operand binding = pop();
        define(binding, value, std::nullopt);
        return;
    }
    case parse::NodeKind::typedDefinition: {
        const Operand value = pop();
        const Operand declared = pop();
        const Operand binding = pop();
        if (declared.kind != OperandKind::annotation) {
            define(binding, {.kind = OperandKind::error, .span = value.span}, std::nullopt);
            return;
        }
        define(binding, value, declared.type);
        return;
    }
    case parse::NodeKind::constDefinition:
    case parse::NodeKind::typedConstDefinition:
        defineConst(node);
        return;
    case parse::NodeKind::assignment:
        assign(node);
        return;
    case parse::NodeKind::unpackStart:
        operands.push_back({.kind = OperandKind::unpackStart, .span = span});
        return;
    case parse::NodeKind::valuesStart:
        operands.push_back({.kind = OperandKind::valuesStart, .span = span});
        return;
    case parse::NodeKind::ignoredPart:
    case parse::NodeKind::targetName:
        // Read from the tree by the line's statement.
        return;
    case parse::NodeKind::unpackGroup:
        // The unpacking reads its names from the tree, so the group only clears what its names pushed.
        while (pop().kind != OperandKind::parenStart) {
        }
        return;
    case parse::NodeKind::unpacking:
        unpack(node);
        return;
    case parse::NodeKind::severalChanged:
        changeSeveral(node);
        return;
    case parse::NodeKind::returnValue:
        if (info == nullptr) {
            context.report(diagnostics::Kind::returnOutsideFunction, span, "`return` is only for inside a function");
            pop();
            return;
        }
        returnValue(pop());
        return;
    case parse::NodeKind::returnNothing:
        returnNothing(span);
        return;
    case parse::NodeKind::breakStatement:
    case parse::NodeKind::continueStatement:
        loopJump(node);
        return;
    case parse::NodeKind::errorStatement:
        return;
    case parse::NodeKind::invalidDefinition: {
        const base::NameId name = context.nameAt(node);
        const BindingKind kind = context.scopes.find(name).kind;
        if (kind == BindingKind::none || kind == BindingKind::partial) {
            context.scopes.define(name, {.kind = BindingKind::broken, .definedAt = span.start});
        }
        return;
    }
    case parse::NodeKind::blockStart:
        startBlock();
        return;
    case parse::NodeKind::block:
        endBlock();
        return;
    case parse::NodeKind::ifStart:
        frames.push_back({.kind = FrameKind::ifChain, .at = span.start, .awaitingCondition = true});
        return;
    case parse::NodeKind::elifStart:
        emit({.op = Op::elseStart});
        ++frames.back().nestedIfs;
        frames.back().awaitingCondition = true;
        return;
    case parse::NodeKind::elseStart:
        emit({.op = Op::elseStart});
        frames.back().hasElse = true;
        return;
    case parse::NodeKind::elifClause:
    case parse::NodeKind::elseClause:
        return;
    case parse::NodeKind::ifStatement:
        endIf();
        return;
    case parse::NodeKind::whileStart:
        frames.push_back({.kind = FrameKind::whileLoop, .at = span.start, .awaitingCondition = true});
        emit({.op = Op::loopStart});
        return;
    case parse::NodeKind::forStart:
        frames.push_back({.kind = FrameKind::forLoop, .at = span.start});
        return;
    case parse::NodeKind::whileStatement:
    case parse::NodeKind::forStatement:
        endLoop();
        return;
    default:
        throw std::logic_error(std::string("the checker can't read a ") + parse::nameOf(context.node(node).kind) +
                               " inside a body");
    }
}

// A block opens: what it belongs to takes what was read before it, a condition or a loop's range.
void BodyChecker::startBlock() {
    if (frames.empty()) {
        context.scopes.open();
        blocks.push_back({.owner = BlockOwner::body});
        return;
    }
    Frame& frame = frames.back();
    switch (frame.kind) {
    case FrameKind::ifChain:
        if (frame.awaitingCondition) {
            const std::optional<program::InstructionId> value = condition(pop());
            emit({.op = Op::ifStart, .first = value ? value->value : 0});
            frame.awaitingCondition = false;
        }
        context.scopes.open();
        blocks.push_back({.owner = BlockOwner::branch});
        return;
    case FrameKind::whileLoop: {
        const std::optional<program::InstructionId> value = condition(pop());
        emit({.op = Op::exitUnless, .first = value ? value->value : 0});
        break;
    }
    case FrameKind::forLoop: {
        const Operand over = pop();
        const Operand binding = pop();
        context.scopes.open();
        const base::NameId name{.value = binding.id};
        const std::optional<Type> element = loopElement(over);
        const Type type = element.value_or(Type::i64);
        std::uint32_t local = 0;
        if (mayDefine(name, binding.span, nullptr)) {
            local =
                newLocal(name, type, binding.span.start, element ? LocalRole::loopVariable : LocalRole::broken).value;
        }
        const std::uint32_t interval = element ? materialize(over, over.type).value : 0;
        emit({.op = Op::forStart, .type = type, .first = local, .second = interval});
        ++loopDepth;
        blocks.push_back({.owner = BlockOwner::loop});
        return;
    }
    }
    context.scopes.open();
    ++loopDepth;
    blocks.push_back({.owner = BlockOwner::loop});
}

void BodyChecker::endBlock() {
    std::vector<std::pair<base::NameId, Binding>> defined = context.scopes.close();
    const Block block = blocks.back();
    blocks.pop_back();
    switch (block.owner) {
    case BlockOwner::branch:
        frames.back().branches.push_back(std::move(defined));
        frames.back().allBranchesReturn = frames.back().allBranchesReturn && block.returns;
        return;
    case BlockOwner::loop:
        return;
    case BlockOwner::body:
        statementReturns(block.returns);
        return;
    }
}

/*
 * The `if` ends. A name defined in every branch with one type lives on after it as one variable, every branch's
 * local sharing the first's storage (docs/design/syntax.md); a name defined in only some, or with different types,
 * stays behind with the reason, for the message if it is used.
 */
void BodyChecker::endIf() {
    const Frame frame = frames.back();
    frames.pop_back();
    for (std::uint32_t index = 0; index <= frame.nestedIfs; ++index) {
        emit({.op = Op::ifEnd});
    }
    std::vector<base::NameId> seen;
    for (const auto& branch : frame.branches) {
        for (const auto& [name, binding] : branch) {
            if (binding.kind != BindingKind::local || std::ranges::find(seen, name) != seen.end()) {
                continue;
            }
            seen.push_back(name);
            std::vector<program::LocalId> locals;
            bool typesDiffer = false;
            for (const auto& other : frame.branches) {
                const auto found = std::ranges::find_if(other, [&](const auto& entry) {
                    return entry.first == name && entry.second.kind == BindingKind::local;
                });
                if (found == other.end()) {
                    continue;
                }
                const program::LocalId local{.value = found->second.id};
                typesDiffer = typesDiffer ||
                              body().locals[local].type != body().locals[program::LocalId{.value = binding.id}].type;
                locals.push_back(local);
            }
            const bool everywhere = frame.hasElse && locals.size() == frame.branches.size();
            if (everywhere && !typesDiffer) {
                for (const program::LocalId local : locals) {
                    body().locals[local].storage = locals.front();
                }
                context.scopes.define(name, binding);
                continue;
            }
            const std::uint32_t partial = context.scopes.addPartial({.ifAt = frame.at, .typesDiffer = everywhere});
            context.scopes.define(name, {.kind = BindingKind::partial, .id = partial, .definedAt = binding.definedAt});
        }
    }
    statementReturns(frame.hasElse && frame.allBranchesReturn);
}

// What a `for` loop's variable is: the whole numbers of an interval, or a range's points, in its type; reported
// otherwise.
std::optional<Type> BodyChecker::loopElement(const Operand& over) {
    if (over.kind == OperandKind::error || !isValue(over)) {
        return std::nullopt;
    }
    const std::optional<Type> type = typeOf(over);
    if (!type || !program::isBuilt(*type) || context.program.types.isTuple(*type)) {
        context.report(diagnostics::Kind::notBuiltYet, over.span,
                       "so far a `for` loop runs over an interval or a range, such as `0 ..< n`");
        return std::nullopt;
    }
    const Type element = context.program.types.shape(*type).element;
    if (isDecimal(element)) {
        context.report(diagnostics::Kind::mismatchedTypes, over.span,
                       "an interval with decimal ends needs `by` to make a range to loop over");
        return std::nullopt;
    }
    warnIfNoWholeInside(over);
    return element;
}

void BodyChecker::endLoop() {
    emit({.op = Op::loopEnd});
    --loopDepth;
    frames.pop_back();
    statementReturns(false);
}

// `x := value`, or `x: T = value` when declared.
void BodyChecker::define(const Operand& binding, const Operand& value, std::optional<Type> declared) {
    statementReturns(false);
    const base::NameId name{.value = binding.id};
    if (!mayDefine(name, binding.span, &value)) {
        return;
    }
    const base::Position at = binding.span.start;
    if (value.kind == OperandKind::error || !isValue(value)) {
        newLocal(name, declared.value_or(Type::nothing), at, declared ? LocalRole::variable : LocalRole::broken);
        return;
    }
    if (declared && !fits(value, *declared)) {
        reportMisfit(value, *declared, binding.span,
                     std::format("`{}` is {}, but this is {}", context.names.text(name), describe(*declared),
                                 describeOperand(value)));
        newLocal(name, *declared, at, LocalRole::variable);
        return;
    }
    const Type type = declared.value_or(defaultType(value));
    const program::InstructionId stored = materialize(value, type);
    const program::LocalId local = newLocal(name, type, at, LocalRole::variable);
    emit({.op = Op::writeLocal, .first = local.value, .second = stored.value});
}

// Whether the name may be defined here: a name is defined once while it lives (docs/design/syntax.md).
bool BodyChecker::mayDefine(base::NameId name, base::Span span, const Operand* value) {
    const Binding& existing = context.scopes.find(name);
    const std::string_view text = context.names.text(name);
    switch (existing.kind) {
    case BindingKind::none:
    case BindingKind::partial:
        return true;
    case BindingKind::broken:
        return false;
    case BindingKind::local: {
        std::string message =
            std::format("`{}` is already defined on line {}", text, context.lineOf(existing.definedAt));
        const bool isVariable = roles[existing.id] == LocalRole::variable;
        std::vector<diagnostics::Help> help;
        if (value != nullptr && isVariable && value->kind != OperandKind::error) {
            const std::string change = std::format("{} = {}", text, context.textOf(value->span));
            help.push_back({.text = std::format("to change it, write `{}`", change),
                            .fix = diagnostics::Fix{.edits = {{.span = joined(span, value->span), .text = change}}}});
        }
        context.report(diagnostics::Kind::alreadyDefined, span, std::move(message), std::move(help));
        return false;
    }
    case BindingKind::function:
    case BindingKind::constant:
        context.report(diagnostics::Kind::alreadyDefined, span,
                       std::format("`{}` is already defined on line {}", text, context.lineOf(existing.definedAt)));
        return false;
    default:
        context.report(diagnostics::Kind::alreadyDefined, span, std::format("`{}` is built in", text),
                       {{.text = "pick another name"}});
        return false;
    }
}

program::LocalId BodyChecker::newLocal(base::NameId name, Type type, base::Position at, LocalRole role) {
    const auto id = program::LocalId{.value = static_cast<std::uint32_t>(body().locals.size())};
    body().locals.push({.name = name, .type = type, .storage = id});
    roles.push_back(role);
    context.scopes.define(name, {.kind = BindingKind::local, .id = id.value, .definedAt = at});
    return id;
}

// `x = value`, or `x += value` and the like.
void BodyChecker::assign(std::uint32_t node) {
    statementReturns(false);
    const Operand value = pop();
    const Operand target = pop();
    const lex::TokenKind op = context.tokenKind(node);
    if (target.kind == OperandKind::error) {
        return;
    }
    const std::uint32_t targetRoot = shape->subtreeBegin(node - 1) - 1;
    const bool namesConst = context.node(targetRoot).kind == parse::NodeKind::name &&
                            context.scopes.find(context.nameAt(targetRoot)).kind == BindingKind::constant;
    const std::optional<std::uint32_t> changed = changeableLocal(target, namesConst);
    if (!changed) {
        return;
    }
    const std::uint32_t local = *changed;
    const bool isPart = target.placeLocal.has_value();
    const std::string_view name = context.textOf(target.span);
    if (op == lex::TokenKind::atEqual) {
        context.report(diagnostics::Kind::notBuiltYet, context.nodeSpan(node), "`@=` isn't built yet");
        return;
    }
    const bool plain = op == lex::TokenKind::equal;
    const Operand result = plain ? value : arithmetic(op, context.nodeSpan(node), target, value);
    if (result.kind == OperandKind::error || !isValue(result)) {
        return;
    }
    if (!fits(result, target.type)) {
        Operand misfit = result;
        misfit.span = plain ? value.span : joined(target.span, value.span);
        reportMisfit(misfit, target.type, target.span,
                     std::format("`{}` is {}, but this {} {}", name, describe(target.type), plain ? "is" : "gives",
                                 describeOperand(result)));
        return;
    }
    program::InstructionId stored = materialize(result, target.type);
    if (isPart) {
        stored = withPartChanged(local, target.placePath, stored);
    }
    emit({.op = Op::writeLocal, .first = local, .second = stored.value});
}

// The variable an `=` or `+=` changes, the target's own or the one holding its part; or why it can't change,
// reported. `namesConst`: the target is a const's name.
std::optional<std::uint32_t> BodyChecker::changeableLocal(const Operand& target, bool namesConst) {
    if (namesConst) {
        context.report(diagnostics::Kind::constCantChange, target.span,
                       std::format("`{}` is a const, which can't change", context.textOf(target.span)));
        return std::nullopt;
    }
    // A part of a variable's tuple changes as the variable does (the user's rule, docs/design/tuples.md).
    const bool isPart = target.placeLocal.has_value();
    if (target.kind != OperandKind::local && !isPart) {
        context.report(diagnostics::Kind::notAssignable, target.span,
                       "only a variable, or a part of one, can be changed");
        return std::nullopt;
    }
    const std::uint32_t local = isPart ? *target.placeLocal : target.id;
    const std::string_view variable = context.names.text(body().locals[program::LocalId{.value = local}].name);
    switch (roles[local]) {
    case LocalRole::parameter:
        context.report(diagnostics::Kind::parameterCantChange, target.span,
                       std::format("`{}` is a parameter, which can't change", variable),
                       {{.text = std::format("copy it into a variable first, such as `remaining := {}`", variable)}});
        return std::nullopt;
    case LocalRole::loopVariable:
        context.report(diagnostics::Kind::notBuiltYet, target.span,
                       "changing a `for` loop's variable isn't built yet; it waits for a decision");
        return std::nullopt;
    case LocalRole::broken:
        return std::nullopt;
    case LocalRole::variable:
        break;
    }
    return local;
}

void BodyChecker::returnValue(const Operand& value) {
    statementReturns(true);
    if (value.kind == OperandKind::error || !isValue(value)) {
        brokenReturn = true;
        return;
    }
    if (context.program.types.isTuple(value.type)) {
        // Waits for its own step, with passing tuples in (ROADMAP.md).
        context.report(diagnostics::Kind::notBuiltYet, value.span, "returning a tuple isn't built yet");
        brokenReturn = true;
        return;
    }
    const std::string_view name = context.names.text(info->name);
    if (info->returnWritten) {
        if (!info->writtenReturnType) {
            return;
        }
        if (!fits(value, *info->writtenReturnType)) {
            context.report(diagnostics::Kind::mismatchedTypes, value.span,
                           std::format("`{}` returns {}, but this is {}", name, describe(*info->writtenReturnType),
                                       describeOperand(value)));
            return;
        }
        const program::InstructionId result = materialize(value, *info->writtenReturnType);
        emit({.op = Op::returnValue, .type = *info->writtenReturnType, .first = result.value});
        return;
    }
    takeSettledReturnType();
    const std::uint32_t line = context.lineOf(value.span.start);
    if (!returnType && (value.kind == OperandKind::wholeNumber || value.kind == OperandKind::decimalNumber)) {
        // Its type waits for a return that decides one: a written number takes the type it meets.
        const Type guess = defaultType(value);
        const program::InstructionId placeholder = materialize(value, guess);
        const program::InstructionId returned =
            emit({.op = Op::returnValue, .type = guess, .first = placeholder.value});
        pendingReturns.push_back({.constant = value, .value = placeholder, .returnInstruction = returned});
        if (copy) {
            // A decimal among them makes them all f64s, as when the body ends.
            std::optional<Type>& published = context.copies[*copy].returnGuess;
            published = published == Type::f64 ? Type::f64 : guess;
        }
        return;
    }
    if (!returnType) {
        returnTypeLine = line;
        settleReturnType(value.type);
    }
    if (!fits(value, *returnType)) {
        context.report(diagnostics::Kind::returnTypesDiffer, value.span,
                       std::format("`{}` returns {} on line {} but {} on line {}", name, describe(*returnType),
                                   returnTypeLine, describeOperand(value), line));
        return;
    }
    const program::InstructionId result = materialize(value, *returnType);
    emit({.op = Op::returnValue, .type = *returnType, .first = result.value});
}

void BodyChecker::returnNothing(base::Span span) {
    statementReturns(true);
    if (info == nullptr) {
        context.report(diagnostics::Kind::returnOutsideFunction, span, "`return` is only for inside a function");
        return;
    }
    takeSettledReturnType();
    const std::string_view name = context.names.text(info->name);
    const std::uint32_t line = context.lineOf(span.start);
    if (info->returnWritten) {
        if (info->writtenReturnType) {
            context.report(diagnostics::Kind::mismatchedTypes, span,
                           std::format("`{}` returns {}, so this `return` needs a value", name,
                                       describe(*info->writtenReturnType)));
        }
        return;
    }
    if (!returnType && !pendingReturns.empty()) {
        const Operand& first = pendingReturns.front().constant;
        context.report(diagnostics::Kind::returnTypesDiffer, span,
                       std::format("`{}` returns {} on line {} but nothing on line {}", name, describeOperand(first),
                                   context.lineOf(first.span.start), line));
        return;
    }
    if (!returnType) {
        returnType = Type::nothing;
        returnTypeLine = line;
        if (copy) {
            context.copies[*copy].returnType = Type::nothing;
        }
    }
    if (*returnType != Type::nothing) {
        context.report(diagnostics::Kind::returnTypesDiffer, span,
                       std::format("`{}` returns {} on line {} but nothing on line {}", name, describe(*returnType),
                                   returnTypeLine, line));
        return;
    }
    emit({.op = Op::returnValue});
}

// The return type is decided: the written numbers returned before now take it, and calls of itself below it.
void BodyChecker::settleReturnType(Type type) {
    returnType = type;
    if (copy) {
        context.copies[*copy].returnType = type;
    }
    for (const PendingReturn& pending : pendingReturns) {
        if (!fits(pending.constant, type)) {
            context.report(diagnostics::Kind::returnTypesDiffer, pending.constant.span,
                           std::format("`{}` returns {} on line {} but {} on line {}", context.names.text(info->name),
                                       describe(type), returnTypeLine, describeOperand(pending.constant),
                                       context.lineOf(pending.constant.span.start)));
            continue;
        }
        const std::size_t end = body().instructions.size();
        const program::InstructionId redone = materialize(pending.constant, type);
        body().instructions[pending.value] = body().instructions[redone];
        body().instructions.truncate(end);
        body().instructions[pending.returnInstruction].type = type;
    }
    pendingReturns.clear();
}

void BodyChecker::takeSettledReturnType() {
    // A written return type is the copy's from the start, with nothing pending.
    if (!copy || returnType || pendingReturns.empty() || !context.copies[*copy].returnType) {
        return;
    }
    returnTypeLine = context.lineOf(pendingReturns.front().constant.span.start);
    settleReturnType(*context.copies[*copy].returnType);
}

void BodyChecker::statementReturns(bool returns) {
    blocks.back().returns = blocks.back().returns || returns;
}

void BodyChecker::loopJump(std::uint32_t node) {
    statementReturns(false);
    const bool isBreak = context.node(node).kind == parse::NodeKind::breakStatement;
    if (loopDepth == 0) {
        context.report(diagnostics::Kind::outsideLoop, context.nodeSpan(node),
                       std::format("`{}` is only for inside a loop", isBreak ? "break" : "continue"));
        return;
    }
    emit({.op = isBreak ? Op::breakLoop : Op::continueLoop});
}

void BodyChecker::finish() {
    if (info != nullptr) {
        takeSettledReturnType();
        const bool oneLine = context.node(info->bodyBegin).kind != parse::NodeKind::blockStart;
        if (oneLine) {
            const Operand value = pop();
            if (value.kind == OperandKind::nothing && !info->returnWritten) {
                returnType = Type::nothing;
            } else {
                returnValue(value);
            }
        }
        if (!info->returnWritten && !returnType) {
            const bool anyDecimal = std::ranges::any_of(pendingReturns, [](const PendingReturn& pending) {
                return pending.constant.kind == OperandKind::decimalNumber;
            });
            if (pendingReturns.empty() && !brokenReturn) {
                returnType = Type::nothing;
            } else if (pendingReturns.empty()) {
                // Its only returns were mistakes, already reported: its type stays unknown, so calls stay silent.
            } else {
                returnTypeLine = context.lineOf(pendingReturns.front().constant.span.start);
                settleReturnType(anyDecimal ? Type::f64 : Type::i64);
            }
        }
        const std::optional<Type> returns = info->returnWritten ? info->writtenReturnType : returnType;
        if (returns && *returns != Type::nothing && !blocks.front().returns) {
            context.report(diagnostics::Kind::missingReturn, info->nameSpan,
                           std::format("`{}` doesn't return a value on every path", context.names.text(info->name)));
        }
        if (copy) {
            context.copies[*copy].returnType = returns;
            context.program.functions[function].returnType = returns.value_or(Type::nothing);
            context.program.functions[function].parameterCount =
                static_cast<std::uint32_t>(info->parameterNames.size());
        }
    }
    context.scopes.close();
}

program::Function& BodyChecker::body() {
    return scratch ? *scratch : context.program.functions[function];
}

} // namespace check
