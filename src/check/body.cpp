#include "check/checker.h"

#include <algorithm>
#include <cassert>
#include <cmath>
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

// Whether the name at this token is a const's: `const` stands before it.
bool isAfterConst(const Context& context, lex::TokenIndex name) {
    return name.value > 0 &&
           context.tokens.tokens[lex::TokenIndex{.value = name.value - 1}].kind() == lex::TokenKind::constKeyword;
}

// A decimal's text, kept by the lexer until now, with its underscores left out.
std::string decimalDigits(std::string_view text) {
    std::string digits;
    std::ranges::copy_if(text, std::back_inserter(digits), [](char letter) { return letter != '_'; });
    return digits;
}

} // namespace

// A written decimal: its nearest f64, and its nearest f32 in case it meets one.
Operand BodyChecker::writtenDecimal(base::Span span) {
    const std::string digits = decimalDigits(context.textOf(span));
    const double value = nearestF64(digits);
    if (std::isinf(value)) {
        return Operand::broken(reportTooLarge(span, Type::f64), span);
    }
    Operand number = {
        .kind = OperandKind::decimalNumber, .span = span, .decimal = value, .decimalF32 = nearestF32(digits)};
    if (std::isinf(number.decimalF32)) {
        number.tooLargeForF32 = span;
    }
    return number;
}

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
    uncalledBody = context.copies[*copy].makesNoCopies;
    defineBlanks(context.blankTypes(*info, context.copies[*copy].parameterTypes, context.copies[*copy].given));
    checking = context.copies[*copy].checks;
    if (context.copies[*copy].given.empty()) {
        defineParameters(context.copies[*copy].parameterTypes);
        defineKept();
    } else {
        fillsConst = context.copies[*copy].forConst;
        inConst = fillsConst;
        startFilling();
    }
}

BodyChecker::BodyChecker(Context& context, UncalledDefinition uncalled)
    : context(context), info(&context.functions[uncalled.definition]), uncalledBody(true) {
    scratch.emplace();
    context.scopes.open();
    blocks.push_back({.owner = BlockOwner::body});
    defineBlanks({});
    std::vector<Type> types;
    for (const std::optional<Type>& type : info->parameterTypes) {
        types.push_back(type.value_or(Type::nothing));
    }
    defineParameters(types);
    defineKept();
}

// A parameter of a broken type was written wrong, its first line's mistake told; one of type nothing is one left out in
// an uncalled body, unknown.
void BodyChecker::defineParameters(const std::vector<Type>& types) {
    std::vector<std::size_t> kept;
    for (std::size_t index = 0; index < info->parameterNames.size(); ++index) {
        const base::NameId name = info->parameterNames[index];
        const Type type = types[index];
        const bool isMut = info->parameterMuts[index];
        if (info->isUnnamed && index == 0) {
            addLocal({}, type, LocalRole::parameter);
            continue;
        }
        const base::Span span = info->parameterSpans[index];
        // A struct's field sharing the script's name is out of its checks' reach, as of its defaults'.
        if (info->builds) {
            const BindingKind existing = context.scopes.find(name).kind;
            if (existing != BindingKind::none && existing != BindingKind::partial) {
                fieldsOutOfReach.push_back(name);
                addLocal(name, type, LocalRole::parameter);
                continue;
            }
        }
        if (const std::expected<void, ErrorCause> may = mayBeParameter(index); !may) {
            // A second parameter of one name still takes its place, so the others keep theirs.
            clashingParameters.emplace_back(name, may.error());
            addBrokenLocal(name, type, may.error());
            continue;
        }
        if (isBroken(type)) {
            newBrokenLocal(name, type, span.start, context.brokenTypes.causeOf(type));
            continue;
        }
        if (type == Type::nothing) {
            newBrokenLocal(name, type, span.start, unknown());
            continue;
        }
        if (isKept(index)) {
            addLocal({}, type, LocalRole::parameter);
            kept.push_back(index);
            continue;
        }
        // One the function may change is a variable to it, the caller's own; one saying `slice` is reached only through
        // a window over it, which takes the name.
        const LocalRole role = isMut ? LocalRole::variable : LocalRole::parameter;
        const program::LocalId local =
            info->sliceOf(index) ? addLocal(name, type, role) : newLocal(name, type, span.start, role);
        body().locals[local].byAddress = isMut;
    }
    defineSliceInputs();
    defineKeptParameters(kept);
}

// What a `keep` parameter is given is the function's own (docs/design/parameters.md): a variable of its own, owning
// the list from the start, so it may change, be moved, or be freed after its last use as any variable is. The
// parameter itself stays nameless, holding what the caller handed over; parameters are the first locals, so these
// come after them all.
void BodyChecker::defineKeptParameters(const std::vector<std::size_t>& kept) {
    for (const std::size_t index : kept) {
        const auto given = static_cast<std::uint32_t>(index);
        const Type type = body().locals[program::LocalId{.value = given}].type;
        const program::InstructionId value = emit({.op = Op::readLocal, .type = type, .first = given});
        const program::LocalId own =
            newLocal(info->parameterNames[index], type, info->parameterSpans[index].start, LocalRole::variable);
        emit({.op = Op::writeLocal, .first = own.value, .second = value.value});
        if (context.program.types.holdsList(type)) {
            noteListMade({.local = own.value}, info->parameterSpans[index]);
        }
    }
}

bool BodyChecker::isKept(std::size_t parameter) const {
    return keptBy(*info, parameter);
}

bool BodyChecker::keptBy(const FunctionInfo& called, std::size_t parameter) {
    return parameter < called.parameterKeeps.size() && called.parameterKeeps[parameter];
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
            if (filling) {
                bindGivenBefore(fillingParameters[nextRange]);
            }
            startRange(range);
        }
        for (; cursor < range.end; ++cursor) {
            followChoices();
            prepareCall(cursor);
            if (const std::optional<std::uint32_t> needed = bodyNeededAt(cursor)) {
                return needed;
            }
            while (nextStart < shortCircuitStarts.size() && shortCircuitStarts[nextStart].first < cursor) {
                ++nextStart;
            }
            if (nextStart < shortCircuitStarts.size() && shortCircuitStarts[nextStart].first == cursor) {
                startShortCircuit(shortCircuitStarts[nextStart].second);
            }
            const parse::NodeKind kind = context.node(cursor).kind;
            if (kind == parse::NodeKind::unnamedStart) {
                operands.push_back(makeUnnamed(cursor));
                cursor = shape->closingOf(cursor);
                continue;
            }
            const std::string_view definition = kind == parse::NodeKind::functionStart    ? "a function"
                                                : kind == parse::NodeKind::structStart    ? "a struct"
                                                : kind == parse::NodeKind::interfaceStart ? "an interface"
                                                                                          : "";
            if (!definition.empty()) {
                context.report(diagnostics::Kind::notBuiltYet, context.nodeSpan(cursor),
                               std::format("{} inside a block isn't built yet", definition));
                cursor = shape->closingOf(cursor);
                continue;
            }
            visit(cursor);
        }
        rangeStarted = false;
        if (filling) {
            takeDefault(fillingParameters[nextRange]);
        }
        if (checking) {
            takeCheck();
        }
    }
    if (filling) {
        return callFilled();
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
    choices.clear();
    elementUses.clear();
    changedCalls.clear();
    assignedAt.clear();
    for (auto node = static_cast<std::uint32_t>(range.begin); node < range.end; ++node) {
        if (isLogic(context, node)) {
            shortCircuitStarts.emplace_back(shape->subtreeBegin(node - 1), node);
        }
        if (context.node(node).kind == parse::NodeKind::assignment) {
            const std::uint32_t target = shape->subtreeBegin(node - 1) - 1;
            assignedAt.push_back(context.nodeSpan(shape->subtreeBegin(target)).start);
            noteChangedCall(target);
        }
        if (context.node(node).kind == parse::NodeKind::assignment &&
            context.tokenKind(node) == lex::TokenKind::equal) {
            // The target's subtree ends just before the value's begins.
            noteElementUse(shape->subtreeBegin(node - 1) - 1, ElementUse::replaced);
        }
        if (context.node(node).kind == parse::NodeKind::dotName) {
            const std::string_view method = context.names.text(context.nameAt(node));
            if (changesItsList(method)) {
                noteElementUse(node - 1, ElementUse::changedInside);
            } else if (asksItsLength(method)) {
                noteElementUse(node - 1, ElementUse::asked);
            }
        }
        if (context.node(node).kind == parse::NodeKind::callStart) {
            notePrintedElements(node);
        }
        if (context.node(node).kind == parse::NodeKind::targetPlace) {
            noteElementUse(node - 1, ElementUse::replaced);
            noteChangedCall(node - 1);
        }
        noteRangeInterval(node);
        noteChoice(node);
        if (context.node(node).kind == parse::NodeKind::returnValue && returnsPlaces()) {
            noteReturnedPlace(node - 1);
        }
        const parse::NodeKind kind = context.node(node).kind;
        const bool isDefinition = kind == parse::NodeKind::definition || kind == parse::NodeKind::typedDefinition;
        if (isDefinition) {
            noteNamedChoice(node);
        }
        if (isDefinition && context.tokenAfter(node) == lex::TokenKind::mutKeyword) {
            noteChangedCall(node - 1);
        }
    }
    // The one expression of `cell(mut u, i) := u[i]`.
    if (returnsPlaces() && !filling && range.begin == info->bodyBegin &&
        context.node(info->bodyBegin).kind != parse::NodeKind::blockStart) {
        noteReturnedPlace(static_cast<std::uint32_t>(range.end) - 1);
    }
    for (const ChoiceNodes& choice : choices) {
        if (choice.firstMut) {
            noteChangedCall(choice.second - 1);
        }
        if (choice.secondMut) {
            noteChangedCall(choice.node - 1);
        }
    }
    std::ranges::sort(shortCircuitStarts);
    std::ranges::sort(rangeIntervals);
    std::ranges::sort(choices, {}, &ChoiceNodes::condition);
    std::ranges::sort(elementUses);
    cursor = static_cast<std::uint32_t>(range.begin);
    nextStart = 0;
    nextChoice = 0;
    rangeStarted = true;
}

// Each `[ ]` on the way to what is changed or asked at `node`: both in `grid[0][1] = v`, the one in
// `points[0].x = v`.
void BodyChecker::noteElementUse(std::uint32_t node, ElementUse use) {
    const bool isAsked = use == ElementUse::asked;
    while (true) {
        const parse::NodeKind kind = context.node(node).kind;
        if (kind == parse::NodeKind::index) {
            elementUses.emplace_back(node, use);
            // Past the position, to the `[`, whose one child is what is indexed.
            --node;
            while (context.node(node).kind != parse::NodeKind::indexStart) {
                node = shape->subtreeBegin(node) - 1;
            }
        } else if (kind != parse::NodeKind::dotName) {
            return;
        }
        --node;
        use = isAsked ? ElementUse::askedInside : ElementUse::changedInside;
    }
}

// `print(grid[0])` needs no type for the row, as `print(grid)` needs none.
void BodyChecker::notePrintedElements(std::uint32_t callStart) {
    const std::uint32_t callee = callStart - 1;
    if (context.node(callee).kind != parse::NodeKind::name ||
        context.scopes.find(context.nameAt(callee)).kind != BindingKind::print) {
        return;
    }
    for (const std::uint32_t argument : argumentsOf(callStart)) {
        noteElementUse(argument, ElementUse::asked);
    }
}

ElementUse BodyChecker::elementUse(std::uint32_t node) const {
    const auto found = std::ranges::lower_bound(elementUses, node, {}, &std::pair<std::uint32_t, ElementUse>::first);
    return found != elementUses.end() && found->first == node ? found->second : ElementUse::read;
}

/*
 * At a call of a copy whose return type is left out and whose body no one has started: that copy, made here if it is
 * the first call with these types, which must be checked before this call can be. A checker with no copy of its own
 * never waits: a const can't call anything, and says so; an uncalled body makes no copies.
 */
std::optional<std::uint32_t> BodyChecker::bodyNeededAt(std::uint32_t node) {
    if ((scratch && !copy) || uncalledBody) {
        return std::nullopt;
    }
    if (context.node(node).kind != parse::NodeKind::call) {
        // A const's defaults call no operator of the program's own.
        return fillsConst ? std::nullopt : operatorNeededAt(node);
    }
    const auto start = std::ranges::find(operands.rbegin(), operands.rend(), OperandKind::callStart, &Operand::kind);
    if (start == operands.rend() || std::next(start) == operands.rend()) {
        return std::nullopt;
    }
    const Operand& callee = *std::next(start);
    if (callee.kind == OperandKind::listMethod && callee.id == static_cast<std::uint32_t>(ListMethod::removeWhere)) {
        return conditionNeeds(callee, std::vector<Operand>(start.base(), operands.end()));
    }
    const bool buildsKind = callee.kind == OperandKind::structWithBlanks;
    if (callee.kind != OperandKind::function && callee.kind != OperandKind::method && !buildsKind) {
        return std::nullopt;
    }
    const FunctionInfo& called = context.functions[callee.id];
    if (called.isAsked || (fillsConst && !called.builds)) {
        return std::nullopt;
    }
    std::optional<OrderedArguments> arguments =
        argumentsInOrder(called, withReceiver(callee, std::vector<Operand>(start.base(), operands.end())));
    if (!arguments) {
        return std::nullopt;
    }
    settleArguments(called, *arguments);
    if (unknownWithoutBlank(called, *arguments)) {
        return std::nullopt;
    }
    arguments = waitingAsWritten(called, std::move(*arguments));
    if (called.builds) {
        checkLeftOut(callee.id, arguments->given);
    }
    bool leavesDefaultOut = false;
    bool leavesBrokenOut = false;
    for (std::size_t index = 0; index < arguments->given.size(); ++index) {
        leavesDefaultOut = leavesDefaultOut || !arguments->given[index];
        leavesBrokenOut = leavesBrokenOut || (!arguments->given[index] && called.brokenDefaults[index]);
    }
    // One that doesn't fit its parameter's interface makes no copy: the call reports it.
    if (const Fit fit = argumentsFit(called, *arguments); !fit.fits()) {
        return fillsConst ? std::nullopt : fit.needs;
    }
    if (buildsKind) {
        return std::nullopt;
    }
    const std::optional<std::vector<Type>> key = copyKey(called, *arguments);
    // A broken default's calls stay silent, so no filler is made for them (callFunction).
    if (!key || leavesBrokenOut || (leavesDefaultOut && uncalledBody)) {
        return std::nullopt;
    }
    if (waitsForTypes(*key)) {
        if (called.returnWritten || !givesOneTypeForAny(called)) {
            return std::nullopt;
        }
        const std::uint32_t written = context.copyWhereWritten(callee.id);
        return context.copies[written].state == BodyState::unchecked ? std::optional(written) : std::nullopt;
    }
    // A copy too deep isn't made: the call reports it.
    const std::optional<std::uint32_t> needed =
        context.copyFor(callee.id, *key, joined(callee.span, context.nodeSpan(node)), copy,
                        leavesDefaultOut ? arguments->given : std::vector<bool>{}, false, fillsConst);
    // A const's is run where the call stands, so it is checked first, though its type is written.
    if (fillsConst && needed && context.copies[*needed].state == BodyState::unchecked) {
        return needed;
    }
    if (!needed || (called.returnWritten && !called.returnsMut) || context.copies[*needed].state == BodyState::open) {
        return std::nullopt;
    }
    const bool isDone = context.copies[*needed].state == BodyState::done;
    if (!isDone && !called.returnsMut) {
        return needed;
    }
    // Changed, it calls the copy giving back where its value lies, made once the first is known to have no mistake.
    const std::optional<Type> gives = context.copies[*needed].returnType;
    if (!mayGivePlace(*needed) || context.copies[*needed].failed || !changesCall(node, *gives)) {
        return std::nullopt;
    }
    if (!isDone) {
        return needed;
    }
    const std::uint32_t placed = placeCopyOf(*needed, joined(callee.span, context.nodeSpan(node)));
    return context.copies[placed].state == BodyState::unchecked ? std::optional(placed) : std::nullopt;
}

Operand BodyChecker::pop() {
    if (operands.empty()) {
        throw std::logic_error("the checker's operand stack ran out");
    }
    Operand top = operands.back();
    operands.pop_back();
    readOperands = std::min(readOperands, operands.size());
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
        operands.push_back(writtenDecimal(span));
        return;
    case parse::NodeKind::boolean:
        operands.push_back(boolOperand(context.tokenKind(node) == lex::TokenKind::trueKeyword, span));
        return;
    case parse::NodeKind::bindingName:
        inConst = inConst || isAfterConst(context, context.node(node).token);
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
    case parse::NodeKind::argumentName:
        operands.push_back({.kind = OperandKind::partName, .span = span, .id = context.nameAt(node).value});
        return;
    case parse::NodeKind::namedArgument: {
        Operand value = pop();
        const Operand name = pop();
        value.argumentName = base::NameId{.value = name.id};
        value.argumentNameSpan = name.span;
        operands.push_back(value);
        return;
    }
    case parse::NodeKind::callStart:
        if (operands.back().kind == OperandKind::wrap) {
            ++wrapDepth;
        }
        noteChangedArguments(node);
        operands.push_back({.kind = OperandKind::callStart, .span = span});
        return;
    case parse::NodeKind::indexStart:
        operands.push_back({.kind = OperandKind::indexStart, .span = span});
        return;
    case parse::NodeKind::listStart:
        operands.push_back({.kind = OperandKind::listStart, .span = span});
        return;
    case parse::NodeKind::list:
        operands.push_back(list(span));
        return;
    case parse::NodeKind::lastPosition:
    case parse::NodeKind::noEnd:
        operands.push_back(lastPosition(span));
        return;
    case parse::NodeKind::noStart:
        operands.push_back({.kind = OperandKind::wholeNumber, .span = span, .whole = base::BigInteger(0)});
        return;
    case parse::NodeKind::index:
        operands.push_back(index(span, elementUse(node)));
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
    case parse::NodeKind::choice:
        operands.push_back(endChoice(node));
        return;
    case parse::NodeKind::conversion: {
        const Operand target = pop();
        const Operand value = pop();
        operands.push_back(convert(span, value, target));
        return;
    }
    case parse::NodeKind::chainedComparison: {
        const Operand right = pop();
        const Operand left = pop();
        operands.push_back(chainedComparison(node, left, right));
        return;
    }
    case parse::NodeKind::expressionStatement: {
        checkValueUsed(node, pop());
        statementReturns(false);
        return;
    }
    case parse::NodeKind::typeAnnotation:
        operands.push_back(annotationAt(node));
        return;
    case parse::NodeKind::definition: {
        const Operand value = asValue(pop());
        const Operand binding = pop();
        if (value.kind == OperandKind::namedChoice) {
            statementReturns(false);
            return;
        }
        const lex::TokenIndex next = {.value = context.node(node).token.value + 1};
        const bool isLook = context.tokens.tokens[next].kind() == lex::TokenKind::mutKeyword;
        defineNamed(binding, value, isLook ? std::optional(context.spanOf(next).start) : std::nullopt, nullptr);
        return;
    }
    case parse::NodeKind::typedDefinition: {
        const Operand value = pop();
        const Operand declared = pop();
        const Operand binding = pop();
        const base::NameId name{.value = binding.id};
        if (value.kind == OperandKind::namedChoice) {
            statementReturns(false);
            if (const std::optional<ErrorCause> told = refusePickedLookWord(binding, declared)) {
                newBrokenLocal(name, Type::nothing, binding.span.start, *told);
            }
            keepLookWord(binding, declared);
            return;
        }
        if (declared.kind != OperandKind::annotation) {
            define(binding, Operand::broken(causeOf(declared), value.span), std::nullopt);
            return;
        }
        const lex::TokenIndex next = {.value = context.node(node).token.value + 1};
        const bool isLook = context.tokens.tokens[next].kind() == lex::TokenKind::mutKeyword;
        const Operand given = isLook ? asValue(value) : value;
        const BindingKind taken = context.scopes.find(name).kind;
        if (taken == BindingKind::none || taken == BindingKind::partial) {
            if (const std::optional<ErrorCause> told = refuseLookWord(binding, given, isLook, declared)) {
                statementReturns(false);
                newBrokenLocal(name, Type::nothing, binding.span.start, *told);
                return;
            }
            defineNamed(binding, given, isLook ? std::optional(context.spanOf(next).start) : std::nullopt, &declared);
            keepLookWord(binding, declared);
            return;
        }
        defineNamed(binding, given, isLook ? std::optional(context.spanOf(next).start) : std::nullopt, &declared);
        return;
    }
    case parse::NodeKind::constDefinition:
    case parse::NodeKind::typedConstDefinition:
        defineConst(node);
        inConst = false;
        return;
    case parse::NodeKind::assignment:
        assign(node);
        return;
    case parse::NodeKind::unpackStart:
        operands.push_back({.kind = OperandKind::unpackStart, .span = span});
        targetPlaces.clear();
        lineEvents = flowEvents.size();
        return;
    case parse::NodeKind::targetPlace:
        targetPlaces.emplace(node, pop());
        return;
    case parse::NodeKind::valuesStart:
        operands.push_back({.kind = OperandKind::valuesStart, .span = span});
        return;
    case parse::NodeKind::ignoredPart:
    case parse::NodeKind::targetName:
        // Read from the tree by the line's statement, or by a loop's `forStart`.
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
        noteReturnWord(span);
        return;
    case parse::NodeKind::returnNothing:
        returnNothing(span);
        return;
    case parse::NodeKind::breakStatement:
    case parse::NodeKind::continueStatement:
        loopJump(node);
        return;
    case parse::NodeKind::errorStatement:
        skipUnreadLine(node);
        return;
    case parse::NodeKind::invalidDefinition: {
        noteNamesUnread(context.node(node).token, context.tree.errorReceipts.at({.value = node}));
        const base::NameId name = context.nameAt(node);
        const BindingKind kind = context.scopes.find(name).kind;
        if (kind == BindingKind::none || kind == BindingKind::partial) {
            context.scopes.define(name, Binding::broken(context.tree.errorReceipts.at({.value = node}), span.start));
        }
        return;
    }
    case parse::NodeKind::blockStart:
        startBlock();
        return;
    case parse::NodeKind::block:
        if (const auto missing = context.tree.errorReceipts.find({.value = node});
            missing != context.tree.errorReceipts.end()) {
            noteMayHaveReturned(missing->second);
        }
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
        // The loop's variable, or `_`, comes right after its start.
        frames.push_back(
            {.kind = FrameKind::forLoop,
             .at = span.start,
             .ignoresElement = context.node(node + 1).kind == parse::NodeKind::ignoredPart,
             // `for`, the variable, `in`, then the `mut`.
             .changesElements = context.tokens.tokens[{.value = context.node(node).token.value + 3}].kind() ==
                                lex::TokenKind::mutKeyword});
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
            const std::expected<program::InstructionId, ErrorCause> value = condition(pop());
            emit({.op = Op::ifStart, .first = value ? value->value : 0});
            frame.awaitingCondition = false;
        }
        context.scopes.open();
        blocks.push_back({.owner = BlockOwner::branch});
        return;
    case FrameKind::whileLoop: {
        const std::expected<program::InstructionId, ErrorCause> value = condition(pop());
        emit({.op = Op::exitUnless, .first = value ? value->value : 0});
        break;
    }
    case FrameKind::forLoop: {
        Operand over = pop();
        context.scopes.open();
        TypeRead element = loopElement(over);
        if (element && frame.changesElements) {
            if (const std::expected<void, ErrorCause> fine = elementsChangeable(over); !fine) {
                element = std::unexpected(fine.error());
            }
        }
        const base::Span name = frame.ignoresElement ? base::Span() : operands.back().span;
        const std::uint32_t local = loopLocal(element, frame.ignoresElement);
        const bool overList = element && context.program.types.isList(over.type);
        // A list inside a list is looked at where it lies too, never copied (the user's rule, docs/design/memory.md).
        const bool isLook = element && (frame.changesElements || context.program.types.holdsList(*element));
        const std::optional<ListPlace> looped = overList ? placeOfList(over) : std::nullopt;
        if (isLook) {
            body().locals[program::LocalId{.value = local}].isLook = true;
            if (frame.changesElements) {
                roles[local] = LocalRole::variable;
            }
            if (looped) {
                ListPlace element = *looped;
                element.path.push_back(ListPlace::anElement);
                lookPlaces.emplace(local, std::move(element));
            }
            lookHolders.emplace(local, over);
        }
        loopedOver.emplace(local, over);
        frame.loopedList = looped;
        const std::uint32_t counter = overList ? addLocal({}, Type::i64, LocalRole::loopVariable).value : 0;
        const std::uint32_t values = element ? materialize(over, over.type).value : 0;
        emit({.op = Op::forStart,
              .type = element.value_or(Type::i64),
              .first = local,
              .second = values,
              .third = counter});
        if (isLook && overList) {
            loopRounds.emplace(local, emit({.op = Op::readLocal, .type = Type::i64, .first = counter}));
        }
        if (isLook) {
            startLook(local, {.local = local}, name);
        }
        if (overList) {
            noteLoopedOver(over);
        }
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
    for (const auto& [name, binding] : defined) {
        for (const Binding& one : bindingsOf(binding)) {
            if (one.kind == BindingKind::local) {
                openLooks.erase(one.id);
            }
        }
    }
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

// The `if` ends, and each name its branches defined lives on after it or doesn't.
void BodyChecker::endIf() {
    const Frame frame = frames.back();
    frames.pop_back();
    for (std::uint32_t index = 0; index <= frame.nestedIfs; ++index) {
        emit({.op = Op::ifEnd});
    }
    std::vector<base::NameId> seen;
    for (const auto& branch : frame.branches) {
        for (const auto& [name, binding] : branch) {
            if (!bindingsOf(binding).empty() && std::ranges::find(seen, name) == seen.end()) {
                seen.push_back(name);
                leaveAfterIf(name, frame);
            }
        }
    }
    statementReturns(frame.hasElse && frame.allBranchesReturn);
}

// The variables a name at a branch's end stands for, several where an `if` inside it left them to be joined; none for
// a name that is no variable there.
std::vector<Binding> BodyChecker::bindingsOf(const Binding& binding) const {
    if (binding.kind == BindingKind::partial) {
        return context.scopes.partial(binding.id).joinedWhenUsed;
    }
    const bool isVariable = binding.kind == BindingKind::local || binding.kind == BindingKind::broken;
    return isVariable ? std::vector{binding} : std::vector<Binding>{};
}

/*
 * A name defined in every branch with one type lives on after the `if` as one variable (docs/design/syntax.md); one
 * defined in only some, or with different types, stays behind with the reason, for the message if it is used. One
 * whose line is wrong in a branch, which has been told, stays wrong after it, so its uses are silent.
 *
 * Lists still waiting for their type share one (docs/design/lists.md). Where that would change the numbers written in
 * a branch, `[1, 2]` beside `[0.5]`, they are joined when the name is first used, as two lists only named alike have
 * nothing to do with each other.
 */
void BodyChecker::leaveAfterIf(base::NameId name, const Frame& ended) {
    std::size_t namedIn = 0;
    std::optional<Binding> wrong;
    std::vector<Binding> fine;
    for (const auto& branch : ended.branches) {
        const auto found = std::ranges::find_if(
            branch, [&](const auto& entry) { return entry.first == name && !bindingsOf(entry.second).empty(); });
        if (found == branch.end()) {
            continue;
        }
        ++namedIn;
        for (const Binding& one : bindingsOf(found->second)) {
            if (one.kind == BindingKind::broken || brokenLocals.contains(one.id)) {
                wrong = one;
            } else {
                fine.push_back(one);
            }
        }
    }
    const bool everywhere = ended.hasElse && namedIn == ended.branches.size();
    if (everywhere && wrong) {
        breakEmptyLists(fine, wrong->kind == BindingKind::broken ? wrong->cause.value() : brokenLocals.at(wrong->id));
        context.scopes.define(name, *wrong);
        return;
    }
    const std::optional<BranchesKind> together = everywhere ? kindOfBranches(fine) : std::nullopt;
    if (together && together->keepsNumbers) {
        context.scopes.define(name, joinBranches(name, ended.at, fine));
        return;
    }
    if (together) {
        // What changes a list looked into is noted from here on, not only once the name is used.
        for (const Binding& branch : fine) {
            if (looks.contains(branch.id)) {
                openLooks.insert(branch.id);
            }
        }
    }
    const base::Position definedAt = fine.empty() ? wrong->definedAt : fine.front().definedAt;
    const std::uint32_t partial =
        context.scopes.addPartial({.ifAt = ended.at,
                                   .typesDiffer = everywhere && !together,
                                   .joinedWhenUsed = together ? fine : std::vector<Binding>{}});
    context.scopes.define(name, {.kind = BindingKind::partial, .id = partial, .definedAt = definedAt});
}

// What the name means after the `if`: one variable, every branch's local sharing the first's storage, or a look at the
// place the branch that ran looked at.
Binding BodyChecker::joinBranches(base::NameId name, base::Position ifAt, const std::vector<Binding>& branches) {
    settleBranches(branches, kindOfBranches(branches).value());
    if (std::ranges::any_of(branches, [&](const Binding& branch) { return looks.contains(branch.id); })) {
        return pickLook(name, ifAt, branches);
    }
    for (const Binding& branch : branches) {
        body().locals[program::LocalId{.value = branch.id}].storage = {.value = branches.front().id};
    }
    return branches.front();
}

// An inner `if`'s branches point to its first one, which may itself point to an outer `if`'s first: each is pointed
// straight to the last, as what reads the finished body follows one step. That one always comes earlier, so one pass
// is enough.
void BodyChecker::shareStorage() {
    auto& locals = body().locals;
    for (std::uint32_t index = 0; index < locals.size(); ++index) {
        program::LocalId& storage = locals[program::LocalId{.value = index}].storage;
        storage = locals[storage].storage;
    }
}

// What a `for` loop's variable is: a list's elements, the whole numbers of an interval, or a range's points, in its
// type; reported otherwise. Looping over a waiting list reads it, which settles it.
TypeRead BodyChecker::loopElement(Operand& over) {
    if (const std::expected<void, ErrorCause> value = isValue(over); !value) {
        return std::unexpected(value.error());
    }
    const std::optional<Type> type = typeOf(over);
    if (type && context.program.types.isList(*type)) {
        if (const std::optional<ErrorCause> told = settleWhole(over)) {
            return std::unexpected(*told);
        }
        const Type element = context.program.types.shape(over.type).element;
        return isOfUnknownType(element) ? TypeRead(std::unexpected(reportUnknownStruct(element, over.span))) : element;
    }
    if (!type || !program::isBuilt(*type) || context.program.types.hasParts(*type)) {
        return std::unexpected(
            context.reportError(diagnostics::Kind::notBuiltYet, over.span,
                                "so far a `for` loop runs over an interval or a range, such as `0 ..< n`"));
    }
    const Type element = context.program.types.shape(*type).element;
    if (isDecimal(element)) {
        return std::unexpected(
            context.reportError(diagnostics::Kind::mismatchedTypes, over.span,
                                "an interval with decimal ends needs `by` to make a range to loop over"));
    }
    warnIfNoWholeInside(over);
    return element;
}

// `for p in mut ps`: `ps` is a list variable that may change.
std::expected<void, ErrorCause> BodyChecker::elementsChangeable(const Operand& over) {
    if (!context.program.types.isList(over.type)) {
        return std::unexpected(context.reportError(
            diagnostics::Kind::misplacedMut, over.span,
            std::format("`mut` is for changing a list's elements, but this is {}", describeOperand(over))));
    }
    return changeableLocal(over).transform([](std::uint32_t) {});
}

// The local a `for` loop counts in: its variable, or for `_` one that no name finds.
std::uint32_t BodyChecker::loopLocal(TypeRead element, bool ignored) {
    const Type type = element.value_or(Type::i64);
    const auto add = [&](base::NameId name, base::Position at) {
        return element ? newLocal(name, type, at, LocalRole::loopVariable)
                       : newBrokenLocal(name, type, at, element.error());
    };
    if (ignored) {
        return element ? addLocal({}, type, LocalRole::loopVariable).value
                       : addBrokenLocal({}, type, element.error()).value;
    }
    const Operand binding = pop();
    const base::NameId name{.value = binding.id};
    return mayDefine(name, binding.span, nullptr) ? add(name, binding.span.start).value : 0;
}

// The open loop running over the list, or over one inside it, if there is one. Two lists inside one list count as the
// same, as which they are is known only when the program runs.
const BodyChecker::Frame* BodyChecker::loopOver(const ListPlace& list) {
    const auto looping = std::ranges::find_if(
        frames, [&](const Frame& frame) { return frame.loopedList && mayHold(list, *frame.loopedList); });
    return looping == frames.end() ? nullptr : &*looping;
}

// What a loop runs over, after what can't change: that one, or one inside, by its name where it has one.
std::string BodyChecker::loopedText(const ListPlace& changed, const ListPlace& looped) {
    if (changed.inList()) {
        return "one";
    }
    if (changed == looped) {
        return "it";
    }
    return looped.inList() ? "a list inside it" : std::format("`{}`", nameOfPlace(looped));
}

// A list can't change size inside a loop over it (the user's rule, docs/design/lists.md): the loop keeps where its
// elements are and how many.
std::expected<void, ErrorCause> BodyChecker::refuseIfLooped(const ListPlace& list, base::Span span, SizeChange change) {
    const Frame* loop = loopOver(list);
    if (!loop) {
        return {};
    }
    const std::string name = nameOfPlace(list);
    const bool removes = change == SizeChange::removes;
    std::vector<diagnostics::Help> help = {
        {.text = removes ? "`removeWhere` takes out every element a condition holds for, with no loop"
                         : "add the new elements to another list, and append them after the loop"}};
    // A look an `if` picked may be looped over instead, where no position of this list is one.
    if (!loop->loopedList->inList() && loop->loopedList->variable == list.variable) {
        help.push_back(
            {.text = std::format("to {}, loop by position, as in `while i < {}.len()`",
                                 removes ? "take elements out on the way" : "visit the new elements too", name)});
    }
    return std::unexpected(
        context.reportError(diagnostics::Kind::resizedInLoop, span,
                            std::format("{}`{}` can't change size while the loop on line {} runs over {}",
                                        list.inList() ? "a list inside " : "", name, context.lineOf(loop->at),
                                        loopedText(list, *loop->loopedList)),
                            std::move(help)));
}

// A function given the list as `mut` may change its size or replace it, whatever it does today: only its first line is
// its promise (docs/design/parameters.md).
std::optional<ErrorCause> BodyChecker::refuseGivenInLoop(const Operand& list, std::string_view function) {
    const ListPlace place = placeOfList(list).value();
    const Frame* loop = loopOver(place);
    if (!loop) {
        return std::nullopt;
    }
    const std::string name = nameOfPlace(place);
    const std::string_view changed = !context.program.types.isList(list.type) ? "the lists in "
                                     : place.inList()                         ? "the size of a list inside "
                                                                              : "the size of ";
    return context.reportError(diagnostics::Kind::resizedInLoop, list.span,
                               std::format("`{}` may change {}`{}`, but the loop on line {} runs over {}", function,
                                           changed, name, context.lineOf(loop->at),
                                           loopedText(place, *loop->loopedList)),
                               {{.text = std::format("call `{}` after the loop", function)}});
}

// Replaced, the list the loop runs over would be freed under it. True if told.
bool BodyChecker::refuseIfReplacedInLoop(const ListPlace& list, base::Span span) {
    const Frame* loop = loopOver(list);
    if (!loop) {
        return false;
    }
    const std::string name = nameOfPlace(list);
    context.reportError(diagnostics::Kind::lookedInto, span,
                        std::format("{}`{}` can't be replaced while the loop on line {} runs over {}",
                                    list.inList() ? "a list inside " : "", name, context.lineOf(loop->at),
                                    loopedText(list, *loop->loopedList)),
                        {{.text = "keep the new list in a variable of its own, and replace it after the loop"}});
    return true;
}

void BodyChecker::endLoop() {
    emit({.op = Op::loopEnd});
    --loopDepth;
    frames.pop_back();
    statementReturns(false);
}

// `x := value`, or `x: T = value` when declared.
void BodyChecker::define(const Operand& binding, Operand value, std::optional<Type> declared) {
    statementReturns(false);
    const base::NameId name{.value = binding.id};
    if (!mayDefine(name, binding.span, &value)) {
        return;
    }
    const base::Position at = binding.span.start;
    if (!declared && leavesWaiting(value)) {
        makeWaitingList(name, binding.span, value);
        return;
    }
    if (!declared && value.kind == OperandKind::writtenTuple && hasNoType(value)) {
        value = makeWaitingStruct(value, binding.span);
    } else if (declared) {
        settleMeeting(*declared, value, value.span);
    }
    // `[]` or `Stack()` is a value where its type is expected; any other type tells it apart below.
    const bool emptyForDeclared = declared && (value.clashes ? mayBecome(value, *declared) : hasNoType(value));
    if (const std::expected<void, ErrorCause> isOne =
            emptyForDeclared ? std::expected<void, ErrorCause>{} : isValue(value);
        !isOne) {
        if (declared) {
            newLocal(name, *declared, at, LocalRole::variable);
        } else {
            newBrokenLocal(name, Type::nothing, at, isOne.error());
        }
        return;
    }
    if (holdsList(value) && (value.placeLocal || elementPlace(value))) {
        defineRow(binding, value, declared);
        return;
    }
    if (givenLook(value) && unnamedChoices.contains(value.id)) {
        nameGivenLook(binding, value, declared);
        return;
    }
    if (const std::optional<ErrorCause> told =
            mayOwn(value, std::format("{} :=", context.names.text(name)), declared)) {
        newBrokenLocal(name, Type::nothing, at, *told);
        return;
    }
    if (declared && !meets(value, *declared)) {
        reportMisfit(value, *declared, binding.span,
                     std::format("`{}` is {}, but this is {}", context.names.text(name), describe(*declared),
                                 describeOperand(value)));
        newLocal(name, *declared, at, LocalRole::variable);
        return;
    }
    const Type type = declared.value_or(defaultType(value));
    const program::InstructionId stored =
        own(value, type, MovedInto::definition, std::string(context.names.text(name)));
    const program::LocalId local = newLocal(name, type, at, LocalRole::variable);
    emit({.op = Op::writeLocal, .first = local.value, .second = stored.value});
    // In a branch, the name after the `if` may look elsewhere: what changed in a loop's last round is forgotten.
    if (context.program.types.holdsList(type) || blocks.back().owner == BlockOwner::branch) {
        noteListMade({.local = local.value}, binding.span);
    }
    if (type == value.type) {
        noteCopy(local.value, value);
    }
}

// Whether the name may be defined here: a name is defined once while it lives (docs/design/syntax.md).
std::expected<void, ErrorCause> BodyChecker::mayDefine(base::NameId name, base::Span span, const Operand* value) {
    const Binding& existing = context.scopes.find(name);
    const std::string_view text = context.names.text(name);
    switch (existing.kind) {
    case BindingKind::none:
    case BindingKind::partial:
        return {};
    case BindingKind::broken:
        return std::unexpected(existing.cause.value());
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
        return std::unexpected(
            context.reportError(diagnostics::Kind::alreadyDefined, span, std::move(message), std::move(help)));
    }
    case BindingKind::function:
    case BindingKind::constant:
        return std::unexpected(context.reportError(
            diagnostics::Kind::alreadyDefined, span,
            std::format("`{}` is already defined on line {}", text, context.lineOf(existing.definedAt))));
    default:
        if (!existing.builtIn) {
            // A struct.
            return std::unexpected(context.reportError(
                diagnostics::Kind::alreadyDefined, span,
                std::format("`{}` is already defined on line {}", text, context.lineOf(existing.definedAt))));
        }
        return std::unexpected(context.reportError(diagnostics::Kind::alreadyDefined, span,
                                                   std::format("`{}` is built in", text),
                                                   {{.text = "pick another name"}}));
    }
}

// The defaults' check told a taken name already; where it didn't run, it is told here.
std::expected<void, ErrorCause> BodyChecker::mayBeParameter(std::size_t index) {
    if (info->parameterClashes.empty()) {
        return mayDefine(info->parameterNames[index], info->parameterSpans[index], nullptr);
    }
    if (const std::optional<ErrorCause>& clash = info->parameterClashes[index]) {
        return std::unexpected(*clash);
    }
    return {};
}

program::LocalId BodyChecker::newLocal(base::NameId name, Type type, base::Position at, LocalRole role) {
    const program::LocalId id = addLocal(name, type, role);
    context.scopes.define(name, {.kind = BindingKind::local, .id = id.value, .definedAt = at});
    return id;
}

// A local not put in scope, so no name finds it yet.
program::LocalId BodyChecker::addLocal(base::NameId name, Type type, LocalRole role) {
    const auto id = program::LocalId{.value = static_cast<std::uint32_t>(body().locals.size())};
    body().locals.push({.name = name, .type = type, .storage = id});
    noteStandIns(type, std::nullopt, id.value);
    if (role == LocalRole::broken && !brokenLocals.contains(id.value)) {
        throw std::logic_error("a broken local with no cause");
    }
    roles.push_back(role);
    return id;
}

program::LocalId BodyChecker::newBrokenLocal(base::NameId name, Type type, base::Position at, ErrorCause cause) {
    brokenLocals.emplace(static_cast<std::uint32_t>(body().locals.size()), cause);
    return newLocal(name, type, at, LocalRole::broken);
}

program::LocalId BodyChecker::addBrokenLocal(base::NameId name, Type type, ErrorCause cause) {
    brokenLocals.emplace(static_cast<std::uint32_t>(body().locals.size()), cause);
    return addLocal(name, type, LocalRole::broken);
}

ErrorCause BodyChecker::unknown() const {
    if (!uncalledBody && !(copy && context.copies[*copy].scratch)) {
        throw std::logic_error("unknown outside a body nothing called or checked where written");
    }
    return Unknown();
}

ErrorCause BodyChecker::toldLater(const char* where) {
    throw std::logic_error(std::string("no receipt yet: ") + where);
}

// `x = value`, or `x += value` and the like.
void BodyChecker::assign(std::uint32_t node) {
    statementReturns(false);
    Operand value = pop();
    const Operand target = pop();
    if (target.kind == OperandKind::error) {
        return;
    }
    // `s += t` reads `s` too, so one holding a list may not have been moved away; `s = t` only names it.
    if (context.tokenKind(node) == lex::TokenKind::equal || !holdsList(target)) {
        noteTarget(target);
    }
    if (value.kind == OperandKind::error) {
        noteGivenBroken(target, causeOf(value));
    }
    const bool isWhole = isListVariable(target) || isListPart(target);
    const bool replacesList = isWhole && context.tokenKind(node) == lex::TokenKind::equal;
    if (!replacesList && isWhole && context.program.types.isList(target.type)) {
        listNotBuiltYet(target, "changing ", " as a whole with arithmetic");
        return;
    }
    if (const std::optional<ElementPlace> element = elementPlace(target)) {
        assignElement(node, target, *element, value);
        return;
    }
    if (replacesList && (windowLook(target) || pickedWindow(target))) {
        writeIntoWindow(node, target, std::move(value));
        return;
    }
    const std::expected<std::uint32_t, ErrorCause> changed = changeableLocal(target);
    if (!changed) {
        return;
    }
    const Place place = {.local = *changed, .path = target.placePath};
    if (replacesList) {
        noteSizeChange(target, SizeChange::replaces, target.span);
        if (const std::optional<GivenList> given = givenList(place, target, std::move(value))) {
            noteChangedUnderNames(target, target.span);
            writeTo(place, given->value);
            noteListGiven(place, target.span, given->movedFrom == *changed);
            checkChanged(place.local, place.path, false, target.span);
        }
        return;
    }
    const std::optional<program::InstructionId> stored = assignedValue(node, target, std::move(value));
    if (!stored) {
        return;
    }
    if (context.tokenKind(node) == lex::TokenKind::equal) {
        noteReplaced(place, target.span);
    }
    noteChangedUnderNames(target, target.span);
    writeTo(place, *stored);
    checkChanged(place.local, place.path, false, target.span);
    noteChangedCopy(place.local, target.span);
}

void BodyChecker::writeTo(const Place& place, program::InstructionId value) {
    if (place.path.empty()) {
        emit({.op = Op::writeLocal, .first = place.local, .second = value.value});
        return;
    }
    emit({.op = Op::writePlace, .first = place.local, .second = value.value, .third = addPath(place.path)});
}

// What an `=` or `+=` stores in a target that may change, widened to its type; none when that can't be, told.
std::optional<program::InstructionId> BodyChecker::assignedValue(std::uint32_t node, const Operand& target,
                                                                 Operand value) {
    const lex::TokenKind op = context.tokenKind(node);
    const std::string_view name = context.textOf(target.span);
    if (op == lex::TokenKind::atEqual) {
        context.report(diagnostics::Kind::notBuiltYet, context.nodeSpan(node), "`@=` isn't built yet");
        return std::nullopt;
    }
    const bool plain = op == lex::TokenKind::equal;
    if (plain && context.program.types.isFunction(target.type)) {
        value = asValue(value);
        if (typeOf(value) && context.program.types.isFunction(value.type) && !meets(value, target.type)) {
            context.report(diagnostics::Kind::notBuiltYet, target.span,
                           std::format("`{}` holds a function, and giving it another isn't built yet", name));
            return std::nullopt;
        }
    }
    const Operand result = plain ? value : arithmetic(op, context.nodeSpan(node), target, value);
    if (result.kind == OperandKind::error || !isValue(result)) {
        return std::nullopt;
    }
    if (!meets(result, target.type)) {
        Operand misfit = result;
        misfit.span = plain ? value.span : joined(target.span, value.span);
        reportMisfit(misfit, target.type, target.span,
                     std::format("`{}` is {}, but this {} {}", name, describe(target.type), plain ? "is" : "gives",
                                 describeOperand(result)));
        return std::nullopt;
    }
    return widened(result, target.type, value.span);
}

// The variable an `=` or `+=` changes, the target's own or the one holding its part; or why it can't change,
// reported, its cause.
std::expected<std::uint32_t, ErrorCause> BodyChecker::changeableLocal(const Operand& target, std::string_view changer) {
    if (target.constName) {
        const std::string_view name = context.textOf(*target.constName);
        if (changer.empty()) {
            return std::unexpected(context.reportError(diagnostics::Kind::constCantChange, target.span,
                                                       std::format("`{}` is a const, which can't change", name)));
        }
        return std::unexpected(
            context.reportError(diagnostics::Kind::constCantChange, target.span,
                                std::format("`{}` changes `{}`, a const, which can't change", changer, name),
                                {{.text = std::format("copy it into a variable first, such as `remaining := {}`",
                                                      context.textOf(target.span))}}));
    }
    if (target.placeLost) {
        return std::unexpected(reportResized(target));
    }
    if (target.movedAwayIn) {
        flowEvents.push_back({.at = nextInstruction(),
                              .kind = FlowEvent::Kind::uses,
                              .item = *target.movedAwayIn,
                              .span = target.span,
                              .sameLine = true,
                              .path = placeOfList(target).value().path});
    }
    // An element changes as its list does.
    if (const std::optional<ElementPlace> element = elementPlace(target)) {
        return changeableLocal(holderOf(*element, target.span), changer);
    }
    // A window changing its list, named or not, may change what the list's own permissions allow.
    if (const std::optional<Operand> list =
            target.kind == OperandKind::local ? windowChanging(target.id, target.span) : std::nullopt) {
        return changeableLocal(*list, changer);
    }
    // What a call gave back, or a part of it, changes as each argument it may lie in does.
    const std::uint32_t root = target.placeLocal.value_or(target.id);
    const bool isRooted = target.kind == OperandKind::local || target.placeLocal.has_value();
    const auto given = isRooted && unnamedChoices.contains(root) ? givenLooks.find(root) : givenLooks.end();
    if (given != givenLooks.end() && !given->second.changed.empty()) {
        // A copy: asking may add looks.
        for (const InputChanged& changed : std::vector<InputChanged>(given->second.changed)) {
            Operand argument = changed.value;
            argument.span = target.span;
            if (const std::expected<std::uint32_t, ErrorCause> changed = changeableLocal(argument, changer); !changed) {
                return changed;
            }
        }
        return root;
    }
    // A part of a variable's tuple or struct changes as the variable does (the user's rule, docs/design/tuples.md).
    const bool isPart = target.placeLocal.has_value();
    const bool hasVariable = (target.kind == OperandKind::local || isPart) &&
                             !unnamedChoices.contains(target.placeLocal.value_or(target.id));
    if (!hasVariable) {
        if (const std::optional<diagnostics::Reported> told = reportNoWayBack(target)) {
            return std::unexpected(*told);
        }
    }
    if (!hasVariable && !changer.empty()) {
        return std::unexpected(
            context.reportError(diagnostics::Kind::mutNeedsVariable, target.span,
                                std::format("`{}` changes this, so it needs a variable, or a part of one", changer)));
    }
    if (!hasVariable) {
        return std::unexpected(context.reportError(diagnostics::Kind::notAssignable, target.span,
                                                   "only a variable, or a part of one, can be changed"));
    }
    const std::uint32_t local = isPart ? *target.placeLocal : target.id;
    const base::NameId variableName = body().locals[program::LocalId{.value = local}].name;
    const std::string_view variable = context.names.text(variableName);
    // A struct's check only reads its fields (docs/design/checks.md): no copy or `mut` would help.
    if (checking && roles[local] == LocalRole::parameter) {
        return std::unexpected(context.reportError(
            diagnostics::Kind::parameterCantChange, target.span,
            std::format("`{}` changes `{}`, but a check only reads the fields", changer, variable)));
    }
    switch (roles[local]) {
    case LocalRole::parameter: {
        const char* copied = context.program.types.holdsList(typeOfLocal(local)) ? ".copy()" : "";
        std::vector<diagnostics::Help> help = {
            {.text = std::format("copy it into a variable first, such as `remaining := {}{}`", variable, copied)}};
        if (std::optional<diagnostics::Help> asMut = mutHelp(variableName)) {
            help.push_back(std::move(*asMut));
        }
        if (info->isUnnamed || (info->methodOf && variable == "self")) {
            // An unnamed function has no lines to copy it on; a method changing a copy of its own struct is rarely
            // meant.
            help.erase(help.begin());
        }
        return std::unexpected(context.reportError(
            diagnostics::Kind::parameterCantChange, target.span,
            changer.empty() ? std::format("`{}` is a parameter, which can't change", variable)
                            : std::format("`{}` changes `{}`, a parameter, which can't change", changer, variable),
            std::move(help)));
    }
    case LocalRole::kept:
        return std::unexpected(context.reportError(
            diagnostics::Kind::outerCantChange, target.span,
            std::format("`{}` changes `{}`, but an unnamed function only keeps its value", changer, variable)));
    case LocalRole::loopVariable:
        return std::unexpected(reportLoopVariable(local, target.span, changer));
    case LocalRole::look:
        return std::unexpected(reportLook(local, target.span, changer));
    case LocalRole::broken:
        return std::unexpected(brokenLocals.at(local));
    case LocalRole::variable:
        break;
    }
    return local;
}

// A loop's variable changes only with `mut`, in a list that may (the user's rule, docs/design/lists.md).
diagnostics::Reported BodyChecker::reportLoopVariable(std::uint32_t local, base::Span span, std::string_view changer) {
    const std::string_view name = context.names.text(body().locals[program::LocalId{.value = local}].name);
    const Operand& over = loopedOver.at(local);
    const bool overList = context.program.types.isList(over.type);
    const std::string why = overList ? std::format("the loop only looks at `{}`", context.textOf(over.span))
                                     : "the loop gives it its next value";
    diagnostics::Help help = {.text =
                                  std::format("give the new value a name of its own, as in `next := {} + 1`", name)};
    if (overList && changeableHolder(over)) {
        help = {.text = std::format("to change the list, write `for {} in mut {}`", name, context.textOf(over.span)),
                .fix = diagnostics::Fix{.edits = {{.span = {.start = over.span.start, .length = 0}, .text = "mut "}}}};
    } else if (overList) {
        help = {.text = std::format("copy it into a variable first, such as `changed := {}`", name)};
    }
    return context.reportError(diagnostics::Kind::loopVariableCantChange, span,
                               changer.empty()
                                   ? std::format("`{}` can't change here: {}", name, why)
                                   : std::format("`{}` changes `{}`, which can't change here: {}", changer, name, why),
                               {std::move(help)});
}

// A line that only works out a value is an error (the user's rule, docs/design/lines.md); a call may do something. The
// statement's node comes right after its expression's.
void BodyChecker::checkValueUsed(std::uint32_t statement, const Operand& alone) {
    const parse::NodeKind value = context.node(statement - 1).kind;
    if (value == parse::NodeKind::call && alone.kind == OperandKind::writtenTuple) {
        // A struct no one takes is still built, as its defaults may print.
        materialize(alone, alone.type);
    }
    // A choice of two calls giving nothing runs one, as a call does (docs/design/choices.md). A function's name, its
    // brackets forgotten, has a message of its own.
    if (value == parse::NodeKind::call || alone.kind == OperandKind::nothing || alone.kind == OperandKind::error ||
        !isValue(alone)) {
        return;
    }
    const lex::TokenKind first = context.tokenKind(statement);
    std::vector<diagnostics::Help> help;
    bool probablyGiven = false;
    if (value == parse::NodeKind::comparison && context.tokenKind(statement - 1) == lex::TokenKind::equalEqual) {
        help.push_back({.text = "to change a variable, write `=`"});
    } else if (first == lex::TokenKind::minus || first == lex::TokenKind::plus) {
        help.push_back({.text = "to go on from the line above, indent this line"});
    } else if (info != nullptr) {
        help.push_back({.text = "to give it back, write `return` before it"});
        probablyGiven = true;
    }
    const diagnostics::Reported told =
        context.reportError(diagnostics::Kind::unusedValue, context.nodeSpan(statement),
                            "this line works out a value and does nothing with it", std::move(help));
    if (probablyGiven) {
        // Probably what the function gives, so its calls stay silent.
        brokenReturn = brokenReturn.value_or(told);
    }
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

// Why a body's return type couldn't be worked out: its written one read wrong, its only returns mistakes, or a `T`
// not known here.
ErrorCause BodyChecker::unknownReturnCause() {
    const std::optional<Type> written = info->writtenReturnType;
    if (info->returnWritten && written && isBroken(*written)) {
        return context.brokenTypes.causeOf(*written);
    }
    return info->returnWritten ? unknown() : brokenReturn.value();
}

void BodyChecker::finish() {
    if (info != nullptr && !checking && !filling) {
        finishReturns();
    }
    settleWaitingLists();
    settleWaitingStructs();
    settleLooksInto();
    if (checking) {
        body().returnType = Type::nothing;
        body().parameterCount = static_cast<std::uint32_t>(info->parameterNames.size());
    } else if (filling) {
        // A filler gives what the definition's copy gives.
        context.copies[*copy].returnType =
            filledReturn ? *filledReturn : context.brokenTypes.make(filledUnknown.value());
        program::Function& filler = body();
        filler.returnType = filledReturn.value_or(Type::nothing);
        filler.parameterCount = static_cast<std::uint32_t>(context.copies[*copy].parameterTypes.size());
    } else if (info != nullptr) {
        takeSettledStructs();
        if (returnType && standInOf(*returnType)) {
            // Told already, at the struct or at another return.
            if (!brokenReturn) {
                breakReturn(reportUnknownStruct(*returnType, info->nameSpan));
            }
            returnType = std::nullopt;
        }
        const std::optional<Type> returns = info->returnWritten ? writtenReturn() : returnType;
        if (returns && *returns != Type::nothing && !blocks.front().returns) {
            context.report(diagnostics::Kind::missingReturn, info->nameSpan,
                           std::format("`{}` doesn't return a value on every path", context.nameOf(*info)));
        }
        if (copy) {
            context.copies[*copy].returnType = returns ? *returns : context.brokenTypes.make(unknownReturnCause());
            context.copies[*copy].baseCaseLine = baseCaseLine;
            body().returnType = returns.value_or(Type::nothing);
            body().parameterCount = static_cast<std::uint32_t>(info->parameterNames.size());
        }
    }
    shareStorage();
    checkLooks();
    warnOfChangesSinceMade();
    context.scopes.close();
}

// A one-line body's value is its return, and returns still waiting for a type take the one they share.
void BodyChecker::finishReturns() {
    takeSettledReturnType();
    const bool oneLine = context.node(info->bodyBegin).kind != parse::NodeKind::blockStart;
    if (oneLine) {
        const Operand value = pop();
        const bool saysNothing = info->returnWritten && writtenReturn() == Type::nothing;
        const auto functionNode = static_cast<std::uint32_t>(info->nodes.end - 1);
        if (saysNothing && context.node(functionNode - 1).kind == parse::NodeKind::call) {
            // Its answer is dropped, as on a line of its own (the user's choice, docs/design/functions.md).
            checkValueUsed(functionNode, value);
            returnType = Type::nothing;
        } else if (value.kind == OperandKind::nothing && (!info->returnWritten || saysNothing)) {
            returnType = Type::nothing;
        } else {
            returnValue(value);
        }
    }
    if (info->returnWritten || returnType) {
        return;
    }
    // Where its only returns were mistakes, already reported, its type stays unknown, so calls stay silent.
    if (pendingReturns.empty() && !brokenReturn) {
        returnType = Type::nothing;
    } else if (!pendingReturns.empty()) {
        if (const std::optional<Type> guess = pendingGuess()) {
            settleReturnType(*guess, pendingReturns.front().constant.span);
        } else {
            reportUntypedReturns();
        }
    }
}

program::Function& BodyChecker::body() {
    return scratch ? *scratch : context.program.functions[function];
}

} // namespace check
