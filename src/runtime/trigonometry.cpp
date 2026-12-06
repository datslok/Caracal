// Sines and cosines, correctly rounded by LLVM libc (the user's choice, docs/design/maths.md).

#include "runtime/llvm_libc.h"
#include "runtime/runtime.h"

namespace runtime {

double caracalSine(double x) {
    return caracal_llvm_libc::math::sin(x);
}

float caracalSineF32(float x) {
    return caracal_llvm_libc::math::sinf(x);
}

double caracalCosine(double x) {
    return caracal_llvm_libc::math::cos(x);
}

float caracalCosineF32(float x) {
    return caracal_llvm_libc::math::cosf(x);
}

} // namespace runtime
