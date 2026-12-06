// The built-in maths functions (docs/design/maths.md), each its own few machine instructions or a runtime call.

#include "lower/body.h"

#include <llvm/IR/Constants.h>
#include <llvm/IR/Intrinsics.h>

#include <stdexcept>

namespace lower {

using program::MathsFunction;

llvm::Value* BodyLowerer::maths(const program::Instruction& instruction) {
    llvm::Value* value = valueOf(instruction.first);
    const auto function = static_cast<MathsFunction>(instruction.second);
    switch (function) {
    case MathsFunction::squareRoot:
        // One instruction, exact by IEEE: a negative gives nan (the user's choice).
        return builder.CreateUnaryIntrinsic(llvm::Intrinsic::sqrt, value);
    case MathsFunction::sine:
        return parts.runtime.sine(builder, value);
    case MathsFunction::cosine:
        return parts.runtime.cosine(builder, value);
    case MathsFunction::floor:
    case MathsFunction::round:
    case MathsFunction::truncate:
        return madeWhole(instruction, value, function);
    }
    throw std::logic_error("an unknown maths function");
}

/*
 * Rounded by one SSE4.1 instruction, a tie to the even neighbour (the user's choice), then checked to fit an i64
 * before converting, since LLVM's conversion of one that doesn't is poison: from -2^63 up to below 2^63, both exact in
 * either decimal type. Ordered comparisons are false for nan, so nan stops the program too.
 */
llvm::Value* BodyLowerer::madeWhole(const program::Instruction& instruction, llvm::Value* value,
                                    MathsFunction function) {
    locate(instruction.at);
    const llvm::Intrinsic::ID rounding = function == MathsFunction::floor   ? llvm::Intrinsic::floor
                                         : function == MathsFunction::round ? llvm::Intrinsic::roundeven
                                                                            : llvm::Intrinsic::trunc;
    llvm::Value* rounded = builder.CreateUnaryIntrinsic(rounding, value);
    llvm::Type* decimal = value->getType();
    llvm::Value* aboveSmallest = builder.CreateFCmpOGE(rounded, llvm::ConstantFP::get(decimal, -0x1p63));
    llvm::Value* belowLargest = builder.CreateFCmpOLT(rounded, llvm::ConstantFP::get(decimal, 0x1p63));
    llvm::BasicBlock* fine = startFailure(builder.CreateNot(builder.CreateAnd(aboveSmallest, belowLargest)));
    parts.runtime.decimalDoesntFit(builder, value, typeOfValue(instruction.first), instruction.type,
                                   place(instruction.at));
    enter(fine);
    return builder.CreateFPToSI(rounded, typeOf(instruction.type, parts.program.types, target->getContext()));
}

} // namespace lower
