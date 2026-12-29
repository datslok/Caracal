// The sines and cosines of trigonometry_unfused.cpp, built with fused multiply-adds (FMA; src/runtime/CMakeLists.txt):
// run only where trigonometry.cpp finds that the processor has them.

#include "runtime/llvm_libc.h"
#include "runtime/runtime.h"

namespace runtime {

extern "C" {

double caracalSineFused(double x) {
    return LIBC_NAMESPACE::math::sin(x);
}

float caracalSineF32Fused(float x) {
    return LIBC_NAMESPACE::math::sinf(x);
}

double caracalCosineFused(double x) {
    return LIBC_NAMESPACE::math::cos(x);
}

float caracalCosineF32Fused(float x) {
    return LIBC_NAMESPACE::math::cosf(x);
}
}

} // namespace runtime
