// The built-in maths functions (docs/design/maths.md), each its own few machine instructions or a runtime call.

#include "lower/body.h"

#include <llvm/IR/Intrinsics.h>

#include <stdexcept>

namespace lower {

llvm::Value* BodyLowerer::maths(const program::Instruction& instruction) {
    llvm::Value* value = valueOf(instruction.first);
    switch (static_cast<program::MathsFunction>(instruction.second)) {
    case program::MathsFunction::squareRoot:
        // One instruction, exact by IEEE: a negative gives nan (the user's choice).
        return builder.CreateUnaryIntrinsic(llvm::Intrinsic::sqrt, value);
    }
    throw std::logic_error("an unknown maths function");
}

} // namespace lower
