// What a function giving back a window tells its caller: which input the window lies in, and where the structs with
// checks around it lie (program::Function::toldHolders). It goes in a place the caller keeps in its frame for each
// call, so a call costs a store for each struct told of, however large what the window lies in.

#include "lower/body.h"

#include <algorithm>
#include <iterator>

namespace lower {

using program::Type;

// The current call's place, told of no struct yet.
llvm::Value* BodyLowerer::placeForTold(const program::Function& called) {
    llvm::Value* place = toldPlaces.at(current);
    for (const Type holder : *called.toldHolders) {
        builder.CreateStore(llvm::ConstantPointerNull::get(builder.getPtrTy()), toldPart(place, called, holder));
    }
    return place;
}

// Where the struct of the type is told; null if the function never tells of one.
llvm::Value* BodyLowerer::toldPart(llvm::Value* place, const program::Function& teller, Type holder) {
    const auto found = std::ranges::find(*teller.toldHolders, holder);
    if (found == teller.toldHolders->end()) {
        return nullptr;
    }
    const auto index = static_cast<unsigned>(std::distance(teller.toldHolders->begin(), found));
    return builder.CreateStructGEP(parts.types.told(teller), place, 1 + index);
}

void BodyLowerer::tellInput(const program::Instruction& instruction) {
    if (function.toldHolders) {
        builder.CreateStore(builder.getInt32(instruction.first), target->getArg(target->arg_size() - 1));
    }
}

void BodyLowerer::tellHolder(const program::Instruction& instruction) {
    if (!function.toldHolders) {
        return;
    }
    if (llvm::Value* told = toldPart(target->getArg(target->arg_size() - 1), function, instruction.type)) {
        builder.CreateStore(valueOf(instruction.first), told);
    }
}

void BodyLowerer::tellAsCall(const program::Instruction& instruction) {
    if (!function.toldHolders) {
        return;
    }
    llvm::Type* type = parts.types.told(function);
    builder.CreateStore(builder.CreateLoad(type, toldPlaces.at(instruction.first)),
                        target->getArg(target->arg_size() - 1));
}

llvm::Value* BodyLowerer::lookAtHolder(const program::Instruction& instruction) {
    const program::Function& called =
        calledBy(function.instructions[program::InstructionId{.value = instruction.second}]);
    const Type holder = function.locals[program::LocalId{.value = instruction.first}].type;
    llvm::Value* none = llvm::ConstantPointerNull::get(builder.getPtrTy());
    llvm::Value* told = called.toldHolders ? toldPart(toldPlaces.at(instruction.second), called, holder) : nullptr;
    slots[instruction.first] = told == nullptr ? none : builder.CreateLoad(builder.getPtrTy(), told);
    return builder.CreateICmpNE(slots[instruction.first], none);
}

llvm::Value* BodyLowerer::liesInInput(const program::Instruction& instruction) {
    const program::Function& called =
        calledBy(function.instructions[program::InstructionId{.value = instruction.first}]);
    if (!called.toldHolders) {
        return builder.getTrue();
    }
    llvm::Value* input = builder.CreateLoad(builder.getInt32Ty(), toldPlaces.at(instruction.first));
    return builder.CreateICmpEQ(input, builder.getInt32(instruction.second));
}

} // namespace lower
