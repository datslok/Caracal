// The sines and cosines programs call: with fused multiply-adds (FMA) where the processor has them, about twice as
// quick, the same bits (docs/research/MATHS_FUNCTIONS.md). Only in programs: the compiler folds with the unfused.

#include "runtime/processor.h"
#include "runtime/runtime.h"

namespace runtime {

extern "C" {

double caracalSine(double x) {
    return canFuse() ? caracalSineFused(x) : caracalSineUnfused(x);
}

float caracalSineF32(float x) {
    return canFuse() ? caracalSineF32Fused(x) : caracalSineF32Unfused(x);
}

double caracalCosine(double x) {
    return canFuse() ? caracalCosineFused(x) : caracalCosineUnfused(x);
}

float caracalCosineF32(float x) {
    return canFuse() ? caracalCosineF32Fused(x) : caracalCosineF32Unfused(x);
}
}

} // namespace runtime
