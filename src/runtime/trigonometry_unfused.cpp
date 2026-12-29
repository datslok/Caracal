// Sines and cosines, correctly rounded by LLVM libc (the user's choice, docs/design/maths.md), for every processor.

#include "runtime/llvm_libc.h"
#include "runtime/runtime.h"

namespace runtime {

extern "C" {

double caracalSineUnfused(double x) {
    return LIBC_NAMESPACE::math::sin(x);
}

float caracalSineF32Unfused(float x) {
    return LIBC_NAMESPACE::math::sinf(x);
}

double caracalCosineUnfused(double x) {
    return LIBC_NAMESPACE::math::cos(x);
}

float caracalCosineF32Unfused(float x) {
    return LIBC_NAMESPACE::math::cosf(x);
}
}

} // namespace runtime
