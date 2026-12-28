#pragma once

#include "base/settings.h"
#include "check/options.h"
#include "codegen/options.h"
#include "diagnostics/options.h"
#include "lex/options.h"
#include "lower/options.h"

#include <string>

namespace pipeline {

// The compiler's one settings struct (CLAUDE.md rule 5): each layer's own options struct joins as a group as the
// layers arrive (docs/LAYOUT.md).
// Where caracal run and build keep what they build (docs/design/building.md, the user's choices).
struct CacheSettings {
    // Off, a program is always built again, so timing or debugging the compiler never meets one built before.
    bool use = true;
    // Empty for the per-user folder, %LOCALAPPDATA%\caracal; tests give their own.
    std::string folder;
    // Programs unused this many days are deleted, Go's 5 by default.
    int keepDays = 5;
};

struct Settings {
    // Claude's runs are named claude, so the Stop hook tells them from the user's (docs/design/building.md); in
    // phase 10 it can name the channel to a running program.
    std::string runName;
    // Seconds before caracal run stops the program and all it started, exit code 124; 0 waits for ever.
    int timeout = 0;
    // Where caracal build writes the program; empty for the source's name in the current folder.
    std::string output;
    // Prints how long each stage of compiling took, on standard error (docs/design/building.md).
    bool timeReport = false;
    CacheSettings cache;
    lex::Options lex;
    check::Options check;
    lower::Options lower;
    codegen::Options codegen;
    diagnostics::Options diagnostics;
};

// Names every setting once, for --set, caracal settings and later a project's settings file.
void visit(Settings& settings, base::SettingsVisitor& visitor);

} // namespace pipeline
