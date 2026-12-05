#pragma once

#include "base/settings.h"

#include <cstdint>

namespace check {

// The checker's settings, joined into pipeline::Settings flat (rule 5).
struct Options {
    // How many calls an error inside a copy names (docs/design/functions.md): past it, the nearest half and the
    // furthest half, as Clang's 10; 0 names every one.
    std::int64_t maxCallNotes = 10;
};

void visit(Options& options, base::SettingsVisitor& visitor);

} // namespace check
