// A struct with checks around a window a function gives back, `start(fleet, 1)[0] = 99` with `fleet[i].points[0 .. 1]`
// given: only the function knows which ship it is, so it tells its caller as it runs, and the caller checks that one
// after a change (docs/architecture/windows.md, "Given back by a function").

#include "check/checker.h"

#include <algorithm>

namespace check {

using program::Op;
using program::Type;

// Whether it has `check` lines, making no copy of them as hasChecks may.
bool BodyChecker::hasCheckLines(Type type) const {
    return context.program.types.isStruct(type) && !context.isPlaceholder(type) && !structInfo(type).checks.empty() &&
           !structInfo(type).brokenSignature;
}

// The structs with checks between an input and each of the places in it, the inner ones first: those only the function
// may know. The input itself, and what it lies in, the caller knows. No struct holds one of its own type, so each type
// stands for one struct around any one place. Grows with the places and how deep they lie.
std::vector<Type> BodyChecker::checkedAround(const std::vector<ListPlace>& places, const std::vector<Type>& inputs) {
    std::vector<Type> around;
    for (const ListPlace& place : places) {
        Type type = inputs[place.variable];
        for (std::size_t step = 0; step < place.path.size(); ++step) {
            if (step > 0 && hasCheckLines(type) && !std::ranges::contains(around, type)) {
                around.insert(std::ranges::find_if(
                                  around, [&](Type other) { return !context.placesLike(other, type, true).empty(); }),
                              type);
            }
            if (context.isPlaceholder(type)) {
                break;
            }
            const program::BuiltType& shape = context.program.types.shape(type);
            type = place.path[step] == ListPlace::anElement ? shape.element : shape.parts[place.path[step]];
        }
    }
    return around;
}

// What a `return` giving back a window tells the caller: the input it lies in, and each struct with checks around it.
// The walk is the one that checks them after a change.
void BodyChecker::tellHolders(const Operand& value) {
    if (!context.checksLists) {
        return;
    }
    tellsHolders = true;
    checkHolder(value, value.span);
    tellsHolders = false;
}

// One struct with checks around a change, its fields read where they lie: checked, or told to the caller.
void BodyChecker::checkOrTell(Type type, std::uint32_t local, std::vector<std::uint32_t> path, base::Span at) {
    if (tellsHolders) {
        const program::InstructionId place =
            emit({.op = Op::addressOf, .type = type, .first = local, .second = addPath(path)});
        emit({.op = Op::tellHolder, .type = type, .first = place.value});
        return;
    }
    // A copy: reading may move the shapes.
    const std::vector<Type> fieldTypes = context.program.types.shape(type).parts;
    path.push_back(0);
    std::vector<program::InstructionId> values;
    for (std::uint32_t field = 0; field < fieldTypes.size(); ++field) {
        path.back() = field;
        values.push_back(
            emit({.op = Op::readPlace, .type = fieldTypes[field], .first = local, .second = addPath(path)}));
    }
    callChecks(type, values, at);
}

// After a change through what a call gave back: the structs its function told of, then, of the arguments it may lie
// in, the one it does.
void BodyChecker::checkGivenHolders(const GivenLook& given, base::Span at) {
    // Copies: a check's copy made here may move them.
    const std::vector<Type> around = given.checkedAround;
    const std::vector<InputChanged> changed = given.changed;
    const std::uint32_t call = given.call.value;
    for (const Type type : around) {
        if (!hasChecks(type, at)) {
            continue;
        }
        const program::LocalId holder = addLocal({}, type, LocalRole::look);
        body().locals[holder].isLook = true;
        const program::InstructionId told =
            emit({.op = Op::lookAtHolder, .type = Type::boolean, .first = holder.value, .second = call});
        emit({.op = Op::ifStart, .first = told.value});
        checkOrTell(type, holder.value, {}, at);
        emit({.op = Op::ifEnd});
    }
    for (const InputChanged& argument : changed) {
        const bool isOneOfSeveral = changed.size() > 1;
        if (isOneOfSeveral) {
            const program::InstructionId lies =
                emit({.op = Op::liesInInput, .type = Type::boolean, .first = call, .second = argument.parameter});
            emit({.op = Op::ifStart, .first = lies.value});
        }
        const Operand& value = argument.value;
        if (context.program.types.isList(value.type)) {
            checkHolder(value, at);
        } else {
            checkChanged(value.placeLocal.value_or(value.id), value.placePath, !argument.isResult, at);
        }
        if (isOneOfSeveral) {
            emit({.op = Op::ifEnd});
        }
    }
}

// A call of itself given straight back: the caller is told what that call told, then what lies around the argument its
// window lies in.
void BodyChecker::tellHoldersOfItself(const EarlyCall& call, program::InstructionId made) {
    if (!context.checksLists) {
        return;
    }
    emit({.op = Op::tellAsCall, .first = made.value});
    GivenLook given = {.call = made};
    const std::vector<bool> muts = info->parameterMuts;
    for (std::uint32_t parameter = 0; parameter < call.passed.size(); ++parameter) {
        if (muts[parameter] && placeOfList(call.passed[parameter])) {
            given.changed.push_back({.parameter = parameter, .value = call.passed[parameter]});
        }
    }
    tellsHolders = true;
    checkGivenHolders(given, call.span);
    tellsHolders = false;
}

} // namespace check
