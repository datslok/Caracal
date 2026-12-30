#pragma once

#include <optional>
#include <span>
#include <string>
#include <vector>

// What a case prints, its lines joined, or none when it must be refused.
using Answer = std::optional<std::string>;

struct Case {
    std::string code;
    Answer answer;
};

// Whether the checker refuses each case, all checked as one file, as a message names its line, or in its notes the call
// that made a function's copy, and one more for a mistake in the setup; none if it crashes.
std::optional<std::vector<bool>> refusedCases(const std::string& setup, std::span<const Case> cases);

// Checks each case of a table, all in one file after the setup: refused with an error at one of its lines, or printing
// its answer at -O0 and -O2, or the levels given, never a crash (docs/architecture/testing.md). The answers are the
// test's own rulebook's.
void checkEveryCase(const std::string& name, const std::string& setup, const std::vector<Case>& cases,
                    const std::vector<int>& levels = {0, 2});
