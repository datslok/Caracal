#pragma once

#include "base/settings.h"

#include <cstdint>

namespace check {

// The checker's settings, joined into pipeline::Settings flat (rule 5).
struct Options {
    // How many calls an error inside a copy names (docs/design/functions.md): past it, the nearest half and the
    // furthest half, as Clang's 10; 0 names every one.
    std::int64_t maxCallNotes = 10;
    // How many copies of one function a chain of calls may hold, each asking for the next (docs/design/functions.md):
    // `grow(x) := grow((x, x))` would ask without end. Rust's 128.
    std::int64_t maxCopyDepth = 128;
    // How deep a type in a message writes tuples inside tuples; deeper ones are `…` (docs/design/functions.md), as a
    // tuple doubling at each copy would have 2^128 parts.
    std::int64_t maxTypeDepth = 3;
};

void visit(Options& options, base::SettingsVisitor& visitor);

} // namespace check
