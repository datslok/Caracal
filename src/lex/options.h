#pragma once

#include "base/settings.h"
#include "diagnostics/collector.h"

#include <string>
#include <string_view>
#include <vector>

namespace lex {

// Written numbers' settings, joined into pipeline::Settings (rule 5); the checker works sums of them out by the same.
struct Options {
    // Written whole numbers are exact at any size while compiling (docs/design/numbers.md); past this many bits, a
    // number or a step in working one out is refused, so the compiler always answers quickly. About 1,200 digits.
    int wholeNumberBits = 4096;
};

// At least u64's 64 bits, so every type's values can be written; at most where working one out still takes no time.
constexpr int fewestWholeNumberBits = 64;
constexpr int mostWholeNumberBits = 65536;

void visit(Options& options, base::SettingsVisitor& visitor);

// The message for a written number, or a step in working one out, past the limit, and its help: the lexer's and the
// checker's alike.
std::string tooLargeToWorkOut(std::string_view text, const Options& options);
std::vector<diagnostics::Help> largerLimitHelp(const Options& options);

} // namespace lex
