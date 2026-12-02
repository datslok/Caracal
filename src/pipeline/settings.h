#pragma once

#include "base/settings.h"
#include "codegen/options.h"
#include "diagnostics/options.h"

#include <string>

namespace pipeline {

// The compiler's one settings struct (CLAUDE.md rule 5): each layer's own options struct joins as a group as the
// layers arrive (docs/LAYOUT.md).
struct Settings {
    // Claude's runs are named claude, so the Stop hook tells them from the user's (docs/design/building.md); in
    // phase 7 it can name the channel to a running program.
    std::string runName;
    codegen::Options codegen;
    diagnostics::Options diagnostics;
};

// Names every setting once, for --set, caracal settings and later a project's settings file.
void visit(Settings& settings, base::SettingsVisitor& visitor);

} // namespace pipeline
