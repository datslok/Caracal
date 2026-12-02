#pragma once

#include "base/settings.h"

#include <array>
#include <cstdint>

namespace diagnostics {

// How messages are written (docs/design/errors.md): Rust's shape for people, one line each for editors and tests,
// one JSON object a line for tools and agents.
enum class MessageFormat { human, oneLine, json };

inline constexpr std::array<const char*, 3> messageFormatNames = {"human", "short", "json"};

// Colour only in a terminal unless told (docs/design/errors.md); `auto` asks the terminal and the environment.
enum class Color { automatic, always, never };

inline constexpr std::array<const char*, 3> colorNames = {"auto", "always", "never"};

// diagnostics' own settings, joined into pipeline::Settings flat, as the messages name them: `--set maxErrors`.
struct Options {
    MessageFormat format = MessageFormat::human;
    Color color = Color::automatic;
    // 20, as Clang: the first errors are usually the real ones (the user's choice); 0 shows every one.
    std::int64_t maxErrors = 20;
};

void visit(Options& options, base::SettingsVisitor& visitor);

} // namespace diagnostics
