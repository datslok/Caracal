#pragma once

#include <span>
#include <string>
#include <string_view>

namespace driver {

// What a run of caracal printed and how it ended: main only writes these out, so tests can run caracal whole.
struct RunResult {
    std::string output = "";
    std::string errors = "";
    int exitCode = 0;
};

// One run of caracal with the words after its name: every problem reported, each as "caracal: ...", exit code 1;
// else the command's answer, exit code 0.
RunResult runCaracal(std::span<const std::string_view> arguments);

} // namespace driver
