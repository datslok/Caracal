#include "pipeline/settings.h"

namespace pipeline {

namespace {

// The settings' limits: a timeout of up to a week, paths as long as Windows' longest, a cache kept up to ten years.
constexpr int maxTimeoutSeconds = 7 * 24 * 60 * 60;
constexpr std::size_t maxPathBytes = 32767;
constexpr int maxKeepDays = 3650;

} // namespace

// Each layer's options join here as a group, such as visitor.group("codegen", ...).
void visit(Settings& settings, base::SettingsVisitor& visitor) {
    visitor.field("runName", "A name for this run, seen in the process list; Claude's runs are named claude",
                  settings.runName, base::TextLimits{.maxBytes = 64});
    visitor.field("timeout", "Seconds before caracal run stops the program, exit code 124; 0 waits for ever",
                  settings.timeout, {.min = 0, .max = maxTimeoutSeconds});
    visitor.field("output", "Where caracal build writes the program; empty for fib.exe in the current folder",
                  settings.output, base::TextLimits{.maxBytes = maxPathBytes});
    visitor.field("timeReport", "Prints how long each stage of compiling took, on standard error", settings.timeReport);
    visitor.group("cache", [&] {
        visitor.field("use", "Runs the program found in the cache; off, it is always built again", settings.cache.use);
        visitor.field("folder", "Where built programs are kept; empty for the folder per user, %LOCALAPPDATA%\\caracal",
                      settings.cache.folder, base::TextLimits{.maxBytes = maxPathBytes});
        visitor.field("keepDays", "Programs unused this many days are deleted from the cache", settings.cache.keepDays,
                      {.min = 1, .max = maxKeepDays});
    });
    // Flat, not a group: `--set optimize=0` (docs/design/building.md).
    lex::visit(settings.lex, visitor);
    check::visit(settings.check, visitor);
    lower::visit(settings.lower, visitor);
    codegen::visit(settings.codegen, visitor);
    diagnostics::visit(settings.diagnostics, visitor);
}

} // namespace pipeline
