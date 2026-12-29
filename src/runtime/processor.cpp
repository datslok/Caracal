// What the processor running the program can do, asked while it runs: a program is built for x86-64-v2, so it starts on
// every PC, and takes a newer one's quicker instructions where a function has a version with them.

#include "runtime/processor.h"

namespace runtime {

namespace {

// Bits of `cpuid`'s answer 1 in ecx, and of `xgetbv`'s answer 0, as LLVM's own check reads them
// (docs/research/MATHS_FUNCTIONS.md).
constexpr unsigned hasFma = 1U << 12;
constexpr unsigned hasXgetbv = 1U << 27;
constexpr unsigned hasAvx = 1U << 28;
constexpr unsigned keepsWideRegisters = 0b110;

// The processor having FMA isn't enough: its registers are AVX's, which Windows must keep when it switches programs.
bool processorFuses() {
    unsigned eax = 1;
    unsigned ebx = 0;
    unsigned ecx = 0;
    unsigned edx = 0;
    asm("cpuid" : "+a"(eax), "=b"(ebx), "+c"(ecx), "=d"(edx));
    constexpr unsigned needed = hasFma | hasXgetbv | hasAvx;
    if ((ecx & needed) != needed) {
        return false;
    }
    asm("xgetbv" : "=a"(eax), "=d"(edx) : "c"(0));
    return (eax & keepsWideRegisters) == keepsWideRegisters;
}

} // namespace

extern "C" {
int caracalFusedAnswer = notAsked;
}

int askWhetherFused() {
    const int answer = processorFuses() ? fuses : fusesNot;
    __atomic_store_n(&caracalFusedAnswer, answer, __ATOMIC_RELAXED);
    return answer;
}

} // namespace runtime
