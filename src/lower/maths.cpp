// The built-in maths functions (docs/design/maths.md), each its own few machine instructions or a runtime call.

#include "lower/body.h"

#include <llvm/IR/Constants.h>
#include <llvm/IR/Intrinsics.h>

#include <stdexcept>

namespace lower {

using program::isDecimal;
using program::isUnsigned;
using program::MathsFunction;
using program::Type;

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
    case MathsFunction::clamp:
        return clamp(instruction, value);
    case MathsFunction::fastPower:
        return fastPower(value, valueOf(instruction.third), typeOfValue(instruction.third));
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

/*
 * `fastPower` (docs/design/maths.md): the runtime's squaring loop, or, for a power written in the code, its
 * multiplications in place. They repeat caracalFastPowerWhole's order, so the same bits, for speed: LLVM keeps the
 * runtime's behind a call, which also stops a loop of them from running several at a time.
 */
llvm::Value* BodyLowerer::fastPower(llvm::Value* number, llvm::Value* exponent, Type exponentType) {
    const auto* written = llvm::dyn_cast<llvm::ConstantInt>(exponent);
    if (!written) {
        return parts.runtime.fastPower(builder, number, widened(exponent, exponentType), isUnsigned(exponentType));
    }
    const bool negative = !isUnsigned(exponentType) && written->isNegative();
    llvm::Value* one = llvm::ConstantFP::get(number->getType(), 1.0);
    llvm::Value* result = nullptr;
    llvm::Value* square = number;
    std::uint64_t left = negative ? 0 - static_cast<std::uint64_t>(written->getSExtValue()) : written->getZExtValue();
    while (left != 0) {
        if ((left & 1) != 0) {
            result = result ? builder.CreateFMul(result, square) : square;
        }
        left >>= 1;
        if (left != 0) {
            square = builder.CreateFMul(square, square);
        }
    }
    if (!result) {
        return one;
    }
    return negative ? builder.CreateFDiv(one, result) : result;
}

/*
 * `clamp` (docs/design/maths.md): the ends read in the number's type, whole ends meeting a decimal converted, a
 * left-out end moved to the nearest number inside (the user's choice); nothing inside stops the program. Ordered
 * comparisons are false for nan, so nan in gives nan out.
 */
llvm::Value* BodyLowerer::clamp(const program::Instruction& instruction, llvm::Value* number) {
    const Type type = instruction.type;
    llvm::Value* interval = valueOf(instruction.third);
    const Type element = parts.program.types.shape(typeOfValue(instruction.third)).element;
    llvm::Value* start = builder.CreateExtractValue(interval, 0);
    llvm::Value* end = builder.CreateExtractValue(interval, 1);
    llvm::Value* openStart = builder.CreateExtractValue(interval, 2);
    llvm::Value* openEnd = builder.CreateExtractValue(interval, 3);
    const auto readAs = [&](llvm::Value* value) {
        if (element == type) {
            return value;
        }
        return isUnsigned(element) ? builder.CreateUIToFP(value, number->getType())
                                   : builder.CreateSIToFP(value, number->getType());
    };
    const bool decimal = isDecimal(type);
    const Limits limits = decimal ? decimalLimits(readAs(start), readAs(end), openStart, openEnd)
                                  : wholeLimits(start, end, openStart, openEnd, type);
    locate(instruction.at);
    llvm::BasicBlock* fine = startFailure(limits.empty);
    parts.runtime.emptyClamp(builder, isDecimal(element) ? start : widened(start, element),
                             isDecimal(element) ? end : widened(end, element), element, openStart, openEnd,
                             place(instruction.at));
    enter(fine);
    llvm::Value* below = nullptr;
    llvm::Value* above = nullptr;
    if (decimal) {
        below = builder.CreateFCmpOLT(number, limits.low);
        above = builder.CreateFCmpOGT(number, limits.high);
    } else if (isUnsigned(type)) {
        below = builder.CreateICmpULT(number, limits.low);
        above = builder.CreateICmpUGT(number, limits.high);
    } else {
        below = builder.CreateICmpSLT(number, limits.low);
        above = builder.CreateICmpSGT(number, limits.high);
    }
    return builder.CreateSelect(below, limits.low, builder.CreateSelect(above, limits.high, number));
}

// A left-out end moves one whole number in; at the type's edge there is none, and moving would wrap.
BodyLowerer::Limits BodyLowerer::wholeLimits(llvm::Value* start, llvm::Value* end, llvm::Value* openStart,
                                             llvm::Value* openEnd, Type type) {
    llvm::Type* whole = start->getType();
    llvm::Value* one = llvm::ConstantInt::get(whole, 1);
    llvm::Value* low = builder.CreateSelect(openStart, builder.CreateAdd(start, one), start);
    llvm::Value* high = builder.CreateSelect(openEnd, builder.CreateSub(end, one), end);
    llvm::Value* largest = llvm::ConstantInt::get(whole, program::largestOf(type));
    llvm::Value* smallest = llvm::ConstantInt::get(whole, static_cast<std::uint64_t>(program::smallestOf(type)), true);
    llvm::Value* startAtEdge = builder.CreateAnd(openStart, builder.CreateICmpEQ(start, largest));
    llvm::Value* endAtEdge = builder.CreateAnd(openEnd, builder.CreateICmpEQ(end, smallest));
    llvm::Value* reversed = isUnsigned(type) ? builder.CreateICmpUGT(low, high) : builder.CreateICmpSGT(low, high);
    return {.low = low, .high = high, .empty = builder.CreateOr(reversed, builder.CreateOr(startAtEdge, endAtEdge))};
}

// A left-out end moves to the next decimal in; a nan end leaves nothing inside, as nothing compares with it.
BodyLowerer::Limits BodyLowerer::decimalLimits(llvm::Value* start, llvm::Value* end, llvm::Value* openStart,
                                               llvm::Value* openEnd) {
    llvm::Value* low = builder.CreateSelect(openStart, nextDecimal(start, true), start);
    llvm::Value* high = builder.CreateSelect(openEnd, nextDecimal(end, false), end);
    return {.low = low, .high = high, .empty = builder.CreateFCmpUGT(low, high)};
}

/*
 * IEEE's nextUp by the bits: a positive decimal's pattern plus one is the next one up, a negative's minus one; from
 * either zero, the smallest positive; +inf has none above. Below is the negative's next up, negated back.
 */
llvm::Value* BodyLowerer::nextDecimal(llvm::Value* value, bool up) {
    llvm::Value* from = up ? value : builder.CreateFNeg(value);
    llvm::Type* decimal = from->getType();
    llvm::Type* whole = builder.getIntNTy(decimal->getPrimitiveSizeInBits());
    llvm::Value* pattern = builder.CreateBitCast(from, whole);
    llvm::Value* one = llvm::ConstantInt::get(whole, 1);
    llvm::Value* positive = builder.CreateFCmpOGT(from, llvm::ConstantFP::get(decimal, 0.0));
    llvm::Value* next = builder.CreateBitCast(
        builder.CreateSelect(positive, builder.CreateAdd(pattern, one), builder.CreateSub(pattern, one)), decimal);
    llvm::Value* smallest =
        llvm::ConstantFP::get(decimal->getContext(), llvm::APFloat::getSmallest(decimal->getFltSemantics()));
    next = builder.CreateSelect(builder.CreateFCmpOEQ(from, llvm::ConstantFP::get(decimal, 0.0)), smallest, next);
    next = builder.CreateSelect(builder.CreateFCmpOEQ(from, llvm::ConstantFP::getInfinity(decimal)), from, next);
    return up ? next : builder.CreateFNeg(next);
}

} // namespace lower
