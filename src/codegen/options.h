#pragma once

#include "base/settings.h"

#include <array>

namespace codegen {

// The oldest processors a program runs on, as LLVM names their levels; x86-64-v2 by default, every PC since about
// 2008, as Windows 11 itself needs (the user's choice, docs/design/building.md). Lower levels wait for our own floor.
enum class Processor { x86_64_v2, x86_64_v3, x86_64_v4 };

inline constexpr std::array<const char*, 3> processorNames = {"x86-64-v2", "x86-64-v3", "x86-64-v4"};

// codegen's own settings, joined into pipeline::Settings (rule 5).
struct Options {
    // LLVM's -O level: 2 by default, as Caracal promises C++'s speed and on small programs it costs almost nothing
    // (docs/design/building.md); 0 compiles fastest.
    int optimize = 2;
    // One test before a loop, then a copy of it without index checks (docs/architecture/checks-ahead.md): off, every
    // index is checked as it comes. The largest loop copied counts LLVM's instructions, not lines.
    bool checkLoopsAhead = true;
    int largestLoopCopied = 300;
    Processor processor = Processor::x86_64_v2;
    // The program's stack, the same on every system (the user's choice, docs/design/building.md): reserved, not used,
    // so memory is taken only as a recursion reaches it.
    int stackMegabytes = 8;
};

void visit(Options& options, base::SettingsVisitor& visitor);

} // namespace codegen
