#include "pipeline/settings.h"

namespace pipeline {

// Each layer's options join here as a group, such as visitor.group("codegen", ...).
void visit(Settings& settings, base::SettingsVisitor& visitor) {
    visitor.field("runName", "A name for this run, seen in the process list; Claude's runs are named claude",
                  settings.runName, base::TextLimits{.maxBytes = 64});
    // Flat, not a group: `--set optimize=0` (docs/design/building.md).
    codegen::visit(settings.codegen, visitor);
    diagnostics::visit(settings.diagnostics, visitor);
}

} // namespace pipeline
