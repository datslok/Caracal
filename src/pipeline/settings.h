#pragma once

#include "base/settings.h"

namespace pipeline {

// The compiler's one settings struct (CLAUDE.md rule 5): each layer's own options struct, added as the layers arrive
// (docs/LAYOUT.md). Empty until code generation brings the first.
struct Settings {};

// Names every setting once, for --set, caracal settings and later a project's settings file.
void visit(Settings& settings, base::SettingsVisitor& visitor);

} // namespace pipeline
