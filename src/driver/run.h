#pragma once

#include "driver/command_line.h"
#include "driver/start_program.h"
#include "pipeline/settings.h"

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
// else the command's answer. caracal run passes on its program's exit code (101 for a run-time error), or 124 when
// its timeout stops it; the program writes to caracal's own streams, and the messages before it are written out
// first, so the order on screen stays right.
RunResult runCaracal(std::span<const std::string_view> arguments);

// The settings a command starts from, before the command line's --set: caracal build's programs have a plain heap.
pipeline::Settings defaultSettings(Command command);

// How a program caracal ran ended, as caracal reports it: its own code passed on; caracal's line for a timeout or a
// crash, such as `caracal: fib.car crashed: STATUS_ACCESS_VIOLATION (0xC0000005)`.
RunResult programEnding(const ProgramEnding& ending, std::string_view shownSource, int timeoutSeconds);

} // namespace driver
