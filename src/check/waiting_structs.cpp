// `s := Stack()`, its `T` said by a later line (the user's choices, docs/design/lists.md). Until then `T` is a stand-in
// type of its own, so `s` is a struct as any other and every check works on it. Each instruction and variable made with
// the stand-in is noted, and once a use says the type they are given it in place, so the cost grows with what uses the
// struct, never with the body.

#include "check/checker.h"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

namespace check {

using program::Op;
using program::Type;

// The stand-ins a type holds that this body made, settled or not.
void BodyChecker::findStandIns(Type type, std::vector<Type>& found) const {
    const program::TypeTable& types = context.program.types;
    if (standIns.contains(type)) {
        found.push_back(type);
        return;
    }
    if (!program::isBuilt(type)) {
        return;
    }
    const program::BuiltType& shape = types.shape(type);
    if (types.isList(type)) {
        findStandIns(shape.element, found);
    } else if (types.isTuple(type)) {
        for (const Type part : shape.parts) {
            findStandIns(part, found);
        }
    } else if (types.isStruct(type)) {
        for (const Type blank : shape.blankTypes) {
            findStandIns(blank, found);
        }
    }
}

std::optional<Type> BodyChecker::standInOf(Type type) const {
    if (standIns.empty()) {
        return std::nullopt;
    }
    std::vector<Type> found;
    findStandIns(type, found);
    return found.empty() ? std::nullopt : std::optional(found.front());
}

// The type with every stand-in settled since made what it was settled as.
Type BodyChecker::asSettled(Type type) {
    while (!standIns.empty()) {
        std::vector<Type> found;
        findStandIns(type, found);
        const auto settled =
            std::ranges::find_if(found, [&](Type standIn) { return standIns.at(standIn).is.has_value(); });
        if (settled == found.end()) {
            return type;
        }
        type = context.replaced(type, {*settled}, {*standIns.at(*settled).is});
    }
    return type;
}

void BodyChecker::takeSettledTypes(Operand& operand) {
    if (standIns.empty()) {
        return;
    }
    // A waiting list moved into a struct has another type than when the line named it.
    operand.type = operand.kind == OperandKind::local ? typeOfLocal(operand.id) : asSettled(operand.type);
    for (Operand& part : operand.writtenParts) {
        takeSettledTypes(part);
    }
}

// Whether a value of this type would itself be of a type not known, as an element of an empty stack: a stand-in, also
// in a tuple or a field, but not what a list in it holds.
bool BodyChecker::isOfUnknownType(Type type) const {
    if (standIns.empty()) {
        return false;
    }
    if (standIns.contains(type)) {
        return true;
    }
    const program::TypeTable& types = context.program.types;
    return program::isBuilt(type) && (types.isTuple(type) || types.isStruct(type)) &&
           std::ranges::any_of(types.shape(type).parts, [&](Type part) { return isOfUnknownType(part); });
}

// An instruction or a variable with a type not known yet, given it once it is.
void BodyChecker::noteStandIns(Type type, std::optional<program::InstructionId> made,
                               std::optional<std::uint32_t> local) {
    if (standIns.empty()) {
        return;
    }
    std::vector<Type> found;
    findStandIns(type, found);
    for (const Type each : found) {
        StandIn& standIn = standIns.at(each);
        if (made) {
            standIn.instructions.push_back(*made);
        }
        if (local) {
            standIn.locals.push_back(*local);
        }
    }
}

Type BodyChecker::newStandIn(const Blank& blank) {
    // It fits what the struct asks of its blank; what it is settled as is checked then.
    const Type type = context.placeholderFitting(blank.name, blank.interfaces);
    standIns.emplace(type, StandIn{.interfaces = blank.interfaces});
    return type;
}

// `s := Stack()`: the struct made here, each blank nothing says a stand-in.
Operand BodyChecker::makeWaitingStruct(const Operand& written, base::Span name) {
    const program::BuiltType shape = context.program.types.shape(written.type);
    const std::vector<Blank> blanks = context.functions[shape.definition].blanks;
    std::vector<Type> types = shape.blankTypes;
    WaitingStruct waiting = {.name = name};
    for (std::size_t index = 0; index < types.size(); ++index) {
        if (types[index] == context.unsaid) {
            types[index] = newStandIn(blanks[index]);
            waiting.standIns.push_back(types[index]);
        }
    }
    waiting.saidWhenMade = waiting.standIns.size() < types.size();
    const Type kind = context.kindOf(shape.definition, std::move(types));
    waiting.help = std::format("write its type, as in `{0}: {1} = {2}`", context.textOf(name),
                               context.exampleKind(shape.definition), context.textOf(written.span));
    waitingStructs.push_back(std::move(waiting));
    return valueOperand(materialize(written, kind), kind, written.span);
}

// `return Stack()`, in a function whose type isn't written: another `return` says what it holds.
Operand BodyChecker::returnedWaitingStruct(const Operand& written) {
    const Operand made = makeWaitingStruct(written, written.span);
    WaitingStruct& waiting = waitingStructs.back();
    waiting.isReturned = true;
    waiting.help = std::format("write what it gives after `->`, as in `-> {}`",
                               context.exampleKind(context.program.types.shape(written.type).definition));
    return made;
}

// `Stack(xs)`, `xs` an empty list waiting itself: both wait for one type.
void BodyChecker::waitWithStruct(const FunctionInfo& structure, Operand& list, Type pattern) {
    std::vector<Type> types = Context::placeholdersOf(structure);
    const std::vector<Type> placeholders = types;
    const std::vector<Blank> blanks = structure.blanks;
    const WaitingList& waits = waitingLists.at(list.id);
    WaitingStruct waiting = {.name = waits.name,
                             .help =
                                 std::format("write its type, as in `{}: List[f64] = []`", context.textOf(waits.name))};
    for (std::size_t index = 0; index < blanks.size(); ++index) {
        if (context.replaced(pattern, {placeholders[index]}, {Type::boolean}) != pattern) {
            types[index] = newStandIn(blanks[index]);
            waiting.standIns.push_back(types[index]);
        }
    }
    waitingStructs.push_back(std::move(waiting));
    settleList(list.id, context.replaced(pattern, placeholders, types), list.span);
    list.type = typeOfLocal(list.id);
}

// Two types that must be one: each stand-in in either becomes what the other has there.
void BodyChecker::settleTogether(Type one, Type other, base::Span at) {
    one = asSettled(one);
    other = asSettled(other);
    if (one == other || (!standInOf(one) && !standInOf(other))) {
        return;
    }
    if (standIns.contains(one) || standIns.contains(other)) {
        const bool first = standIns.contains(one);
        settleStandIn(first ? one : other, first ? other : one, at);
        return;
    }
    const program::TypeTable& types = context.program.types;
    if (!program::isBuilt(one) || !program::isBuilt(other) || types.shape(one).kind != types.shape(other).kind) {
        return;
    }
    const program::BuiltType left = types.shape(one);
    const program::BuiltType right = types.shape(other);
    if (types.isList(one)) {
        settleTogether(left.element, right.element, at);
        return;
    }
    const bool isStruct = types.isStruct(one);
    const std::vector<Type>& leftParts = isStruct ? left.blankTypes : left.parts;
    const std::vector<Type>& rightParts = isStruct ? right.blankTypes : right.parts;
    if ((isStruct && left.definition != right.definition) || leftParts.size() != rightParts.size()) {
        return;
    }
    for (std::size_t part = 0; part < leftParts.size(); ++part) {
        settleTogether(leftParts[part], rightParts[part], at);
    }
}

// What was made with the stand-in takes the type; the calls waiting for it are made.
void BodyChecker::settleStandIn(Type standIn, Type type, base::Span at) {
    std::vector<Type> inside;
    findStandIns(type, inside);
    // A stack given to itself, `s.push(s)`: left for the call to tell.
    if (type == Type::nothing || std::ranges::contains(inside, standIn)) {
        return;
    }
    StandIn& settled = standIns.at(standIn);
    settled.is = type;
    settled.settledAt = at;
    for (const program::InstructionId made : std::exchange(settled.instructions, {})) {
        Type& had = body().instructions[made].type;
        had = asSettled(had);
        noteStandIns(had, made, std::nullopt);
    }
    for (const std::uint32_t local : std::exchange(settled.locals, {})) {
        Type& had = body().locals[program::LocalId{.value = local}].type;
        had = asSettled(had);
        noteStandIns(had, std::nullopt, local);
    }
    takeSettledStructs();
    for (Operand& operand : operands) {
        takeSettledTypes(operand);
    }
    std::vector<WaitingCall> waiting;
    for (WaitingCall& call : std::exchange(waitingCalls, {})) {
        for (Type& each : call.key) {
            each = asSettled(each);
        }
        if (std::ranges::any_of(call.key, [&](Type each) { return standInOf(each).has_value(); })) {
            waiting.push_back(std::move(call));
        } else {
            makeWaitingCall(call);
        }
    }
    waitingCalls.insert(waitingCalls.begin(), std::make_move_iterator(waiting.begin()),
                        std::make_move_iterator(waiting.end()));
}

// A call made before its types were known, now calling the copy for them.
void BodyChecker::makeWaitingCall(const WaitingCall& call) {
    std::optional<std::uint32_t> called;
    if (call.use == WaitingCall::Use::checks) {
        called = checksOf(call.key.front(), call.span);
    } else {
        const bool builds = call.use == WaitingCall::Use::builds;
        // A struct's own type goes first, before its fields'.
        const std::uint32_t definition = builds ? context.structDefinition(call.key.front()) : call.definition;
        const std::vector<Type> key(call.key.begin() + (builds ? 1 : 0), call.key.end());
        called = context.copyFor(definition, key, call.span, copy, call.given);
        if (!called) {
            context.reportError(diagnostics::Kind::copiesTooDeep, call.span,
                                std::format("`{}` keeps asking for a bigger copy of itself: {} deep",
                                            context.nameOf(context.functions[definition]),
                                            context.checkOptions.maxCopyDepth));
        }
    }
    if (called) {
        body().instructions[call.made].first = context.copies[*called].function.value;
        if (call.use == WaitingCall::Use::calls) {
            expectLooks(*called, {.span = call.span, .known = call.looksInto});
        }
    }
}

// A value given where a type is expected: what either doesn't know yet, the other says.
void BodyChecker::settleMeeting(Type wanted, Operand& value, base::Span at) {
    if (standIns.empty()) {
        return;
    }
    takeSettledTypes(value);
    const bool says = (typeOf(value) || isConstant(value)) && !holdsEmptyStruct(value);
    if (!says) {
        return;
    }
    std::vector<Type> open;
    findStandIns(asSettled(wanted), open);
    settleTogether(wanted, defaultType(value), at);
    takeSettledTypes(value);
    // What the struct asks of its blank, as for a type written there.
    for (const Type standIn : open) {
        const StandIn& settled = standIns.at(standIn);
        if (!settled.is || standInOf(*settled.is)) {
            continue;
        }
        for (const std::uint32_t interface : settled.interfaces) {
            context.writtenConditions.insert_or_assign(
                {value.span.start.value, interface},
                WrittenCondition{.type = asSettled(*settled.is), .span = value.span});
        }
    }
}

// A call's arguments say what the others' stand-ins are: `1.5` in `s.push(1.5)`, or a parameter's own type.
void BodyChecker::settleArguments(const FunctionInfo& called, OrderedArguments& arguments) {
    takeOneAsSeveral(called, arguments);
    if (standIns.empty() || called.brokenSignature) {
        return;
    }
    bool anyOpen = false;
    std::size_t next = 0;
    for (std::size_t index = 0; index < arguments.given.size(); ++index) {
        if (!arguments.given[index]) {
            continue;
        }
        Operand& value = arguments.values[next++];
        takeSettledTypes(value);
        if (called.parameterTypes[index] && typeOf(value)) {
            settleTogether(value.type, *called.parameterTypes[index], value.span);
            takeSettledTypes(value);
        }
        anyOpen = anyOpen || (typeOf(value) && standInOf(value.type));
    }
    if (!anyOpen) {
        return;
    }
    BlankArguments found;
    if (matchPatterns(called, arguments, found)) {
        return;
    }
    std::vector<std::pair<Type, BlankArgument>> settling;
    for (const std::vector<BlankArgument>& blank : found) {
        std::vector<BlankArgument> said;
        std::vector<BlankArgument> open;
        for (const BlankArgument& argument : blank) {
            (standInOf(argument.type) ? open : said).push_back(argument);
        }
        if (open.empty()) {
            continue;
        }
        // Where they clash, the first stands, and the call tells the clash.
        const Type type = said.empty() ? open.front().type : sharedType(said).value_or(said.front().type);
        for (const BlankArgument& argument : open) {
            settling.emplace_back(type, argument);
        }
    }
    for (const auto& [type, argument] : settling) {
        settleTogether(argument.type, type, argument.span);
    }
    for (Operand& value : arguments.values) {
        takeSettledTypes(value);
    }
}

// An argument not known yet given where no blank is: to an interface, a function's type, or `x` with no type.
const Operand* BodyChecker::unknownWithoutBlank(const FunctionInfo& called, const OrderedArguments& arguments) const {
    if (standIns.empty()) {
        return nullptr;
    }
    std::size_t next = 0;
    for (std::size_t index = 0; index < arguments.given.size(); ++index) {
        if (!arguments.given[index]) {
            continue;
        }
        const Operand& value = arguments.values[next++];
        if (!called.parameterTypes[index] && !called.parameterPatterns[index] && typeOf(value) &&
            standInOf(value.type)) {
            return &value;
        }
    }
    return nullptr;
}

// Whether what it gives is known from its blanks alone, so its body says it where it is written.
bool BodyChecker::givesOneTypeForAny(const FunctionInfo& called) {
    for (std::size_t index = 0; index < called.parameterTypes.size(); ++index) {
        if (!called.parameterTypes[index] && !called.parameterPatterns[index]) {
            return false;
        }
    }
    return true;
}

bool BodyChecker::waitsForTypes(const std::vector<Type>& key) const {
    return !standIns.empty() && std::ranges::any_of(key, [&](Type type) { return standInOf(type).has_value(); });
}

// What a call gives while a blank isn't known: its written return type, or what its body gives where it is written,
// for any `T`.
TypeRead BodyChecker::returnWhileWaiting(std::uint32_t definition, const std::vector<Type>& key,
                                         const std::vector<bool>& given) {
    const FunctionInfo& called = context.functions[definition];
    if (called.builds) {
        return *called.builds;
    }
    if (called.returnWritten) {
        const Type written = context.writtenReturn(called, key, given).value();
        return isBroken(written) ? TypeRead(std::unexpected(context.brokenTypes.causeOf(written))) : written;
    }
    const std::vector<Type> blanks = context.blankTypes(called, key, given);
    const TypeRead gives = returnTypeOf(context.copyWhereWritten(definition));
    return gives ? context.replaced(*gives, Context::placeholdersOf(context.functions[definition]), blanks) : gives;
}

// The struct with this stand-in, not known yet where its type is needed, told; its later uses are silent.
diagnostics::Reported BodyChecker::reportUnknownStruct(Type type, base::Span span) {
    const Type standIn = standInOf(asSettled(type)).value();
    const auto waiting = std::ranges::find_if(waitingStructs, [&](const WaitingStruct& one) {
        return std::ranges::any_of(one.standIns, [&](Type own) { return standInOf(asSettled(own)) == standIn; });
    });
    if (waiting == waitingStructs.end()) {
        throw std::logic_error("a stand-in of no waiting struct");
    }
    waiting->told = waiting->told ? waiting->told : waiting->givenBroken;
    if (!waiting->told) {
        const std::string_view name = context.textOf(waiting->name);
        const std::string message =
            someSaid(*waiting)
                ? std::format("nothing before this says what `{}` is in `{}`", nameOfStandIn(standIn), name)
                : std::format("`{}` is given nothing before this, so its type is unknown here", name);
        waiting->told =
            context.reportError(diagnostics::Kind::listTypeUnknown, span, message, {{.text = waiting->help}});
    }
    for (const Type own : waiting->standIns) {
        // Those of one that took another's place are that one's.
        const std::optional<Type> open = standInOf(asSettled(own));
        for (const std::uint32_t local : open ? standIns.at(*open).locals : std::vector<std::uint32_t>{}) {
            if (brokenLocals.emplace(local, *waiting->told).second) {
                roles[local] = LocalRole::broken;
            }
        }
    }
    return *waiting->told;
}

// The type was in a mistake just told, so that nothing said its blank isn't told too.
void BodyChecker::silenceWaitingStruct(Type type, diagnostics::Reported told) {
    const std::optional<Type> standIn = standInOf(asSettled(type));
    for (WaitingStruct& waiting : waitingStructs) {
        if (standIn && std::ranges::any_of(waiting.standIns, [&](Type own) { return asSettled(own) == *standIn; })) {
            waiting.told = waiting.told.value_or(told);
        }
    }
}

std::string_view BodyChecker::nameOfStandIn(Type standIn) const {
    return context.names.text(context.program.types.shape(standIn).structName);
}

// Whether some of its blanks are known, as a `Table`'s `K` after `t.keys.append(1)`.
bool BodyChecker::someSaid(const WaitingStruct& waiting) {
    return waiting.saidWhenMade ||
           std::ranges::any_of(waiting.standIns, [&](Type own) { return !standInOf(asSettled(own)); });
}

// "`s` became a Stack[i64] on line 3, but this is a decimal": what is given to a struct that waited and was settled by
// another line; none for any other.
std::optional<diagnostics::Reported> BodyChecker::reportedBecame(const BlankArgument& had, const BlankArgument& given) {
    const std::string_view name = context.textOf(had.span);
    // The latest of that name is the one in reach.
    const auto found = std::ranges::find_if(waitingStructs.rbegin(), waitingStructs.rend(), [&](const auto& one) {
        return context.textOf(one.name) == name && !one.told;
    });
    if (found == waitingStructs.rend() || !given.value) {
        return std::nullopt;
    }
    const auto settled = std::ranges::find_if(
        found->standIns, [&](Type own) { return standIns.at(own).is && asSettled(own) == had.type; });
    if (settled == found->standIns.end()) {
        return std::nullopt;
    }
    return context.reportError(diagnostics::Kind::mismatchedTypes, given.span,
                               std::format("`{}` in `{}` became {} on line {}, but this is {}", nameOfStandIn(*settled),
                                           name, describe(had.type),
                                           context.lineOf(standIns.at(*settled).settledAt.start),
                                           describeOperand(*given.value)),
                               {{.text = found->help}});
}

// At the body's end, a struct whose blank nothing said has no type. Two that must be one type are told once.
void BodyChecker::settleWaitingStructs() {
    std::vector<Type> told;
    for (WaitingStruct& waiting : waitingStructs) {
        std::optional<Type> open;
        for (const Type own : waiting.standIns) {
            open = open ? open : standInOf(asSettled(own));
        }
        if (!open || std::ranges::contains(told, *open)) {
            continue;
        }
        told.push_back(*open);
        // Another `return` was a mistake, told, and may have been the one to say it.
        if (waiting.told || waiting.givenBroken || (waiting.isReturned && brokenReturn)) {
            continue;
        }
        const std::string_view name = context.textOf(waiting.name);
        std::string message = std::format("`{}` is never given anything, so its type is unknown", name);
        if (someSaid(waiting)) {
            message = std::format("nothing says what `{}` is in `{}`", nameOfStandIn(*open), name);
        } else if (waiting.isReturned) {
            message = std::format("nothing says what the struct `{}` gives back holds, so its type is unknown",
                                  context.nameOf(*info));
        }
        waiting.told =
            context.reportError(diagnostics::Kind::listTypeUnknown, waiting.name, message, {{.text = waiting.help}});
    }
}

} // namespace check
