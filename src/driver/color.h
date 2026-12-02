#pragma once

#include "diagnostics/options.h"

#include <optional>
#include <string>
#include <string_view>

namespace driver {

// The variables that speak about colour, each unset or its text.
struct ColorEnvironment {
    std::optional<std::string> noColor = std::nullopt;
    std::optional<std::string> forceColor = std::nullopt;
    std::optional<std::string> term = std::nullopt;
};

enum class ColorChoice { off, on, ifTerminal };

// The decided order, first match wins (docs/design/errors.md): the setting; NO_COLOR before FORCE_COLOR, each only
// when set and not empty (no-color.org, force-color.org); TERM=dumb; else the terminal decides.
ColorChoice colorChoice(diagnostics::Color setting, const ColorEnvironment& environment);

enum class TerminalKind { none, console, msysTerminal };

// What a handle writes to: Windows' console, MSYS2's or Cygwin's terminal (a pipe with a telling name), or neither.
TerminalKind terminalKind(void* handle);

// A pipe name of MSYS2's or Cygwin's terminal: `\msys-…-pty0-to-master` (Rust's, Git's and Go's test).
bool isMsysTerminalPipe(std::wstring_view name);

// Whether messages written to standard error get colour: reads the environment, asks the terminal and, on Windows'
// console, turns its colour codes on, staying plain when it can't (an old Windows).
bool standardErrorGetsColor(diagnostics::Color setting);

} // namespace driver
