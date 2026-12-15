#pragma once

#include <optional>
#include <string>
#include <vector>

// What a case prints, on one line, or none when it must be refused.
using Answer = std::optional<std::string>;

struct Case {
    std::string code;
    Answer answer;
};

// Checks each case of a table, all in one file after the setup: refused with an error at one of its lines, or printing
// its answer at -O0 and -O2, never a crash (docs/architecture/testing.md). The answers are the test's own rulebook's.
void checkEveryCase(const std::string& name, const std::string& setup, const std::vector<Case>& cases);
