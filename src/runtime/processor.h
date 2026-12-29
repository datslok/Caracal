#pragma once

namespace runtime {

// Whether the processor and Windows can run fused multiply-adds (FMA): known once a program asks.
enum FusedAnswer : int { notAsked = 0, fuses = 1, fusesNot = -1 };

extern "C" int caracalFusedAnswer;

// Asks, and keeps the answer.
int askWhetherFused();

// A read and a branch: nothing measurable on a sine (docs/research/MATHS_FUNCTIONS.md). Two threads asking at once
// write the same answer.
inline bool canFuse() {
    int answer = __atomic_load_n(&caracalFusedAnswer, __ATOMIC_RELAXED);
    if (answer == notAsked) [[unlikely]] {
        answer = askWhetherFused();
    }
    return answer == fuses;
}

} // namespace runtime
