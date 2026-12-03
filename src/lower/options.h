#pragma once

#include "base/settings.h"

namespace lower {

// lower's own settings, joined into pipeline::Settings (rule 5).
struct Options {
    // Stack kept back, at the program's start, for printing a stack overflow's error and call stack (Windows' stack
    // guarantee, docs/design/errors.md). The printer needs about 2 KB; a test checks it fits in half of this.
    int stackOverflowRoomKilobytes = 32;
};

void visit(Options& options, base::SettingsVisitor& visitor);

} // namespace lower
