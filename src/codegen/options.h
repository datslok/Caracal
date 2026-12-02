#pragma once

#include "base/settings.h"

namespace codegen {

// codegen's own settings, joined into pipeline::Settings (rule 5).
struct Options {
    // LLVM's -O level: 2 by default, as Caracal promises C++'s speed and on small programs it costs almost nothing
    // (docs/design/building.md); 0 compiles fastest.
    int optimize = 2;
};

void visit(Options& options, base::SettingsVisitor& visitor);

} // namespace codegen
