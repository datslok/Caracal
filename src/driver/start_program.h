#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace driver {

// A program to start and how: what `caracal run` and the tests both use (docs/design/building.md).
struct ProgramStart {
    std::filesystem::path program;
    // The rest of its command line, already quoted as Windows reads it; empty for none.
    std::wstring arguments = L"";
    // The folder it runs in; empty for caracal's own.
    std::filesystem::path workingFolder = {};
    // After this long the program and all it started are stopped; 0 waits for ever.
    int timeoutMilliseconds = 0;
    // Where its standard output and standard error go, as Windows handles; null passes on caracal's own.
    void* output = nullptr;
    void* errors = nullptr;
    // Told what is waited for before each wait: Windows starting it, its end, its end once stopped at the limit. The
    // tests record it, so a hung test says where (tests/step_record.h); caracal run leaves it empty.
    std::function<void(std::string_view)> onWait = {};
};

// How a started program ended.
struct ProgramEnding {
    // The whole 32 bits, as Cargo and Odin pass it on: a crash's code (0xC0000005) is kept, never cut to a byte.
    std::uint32_t exitCode = 0;
    bool timedOut = false;
    // Why it could not start, or empty when it did.
    std::string startProblem = "";
    // Windows' number for it, while it ran.
    std::uint32_t processId = 0;
};

// Starts the program in a job object of its own, so nothing it starts outlives caracal (rule 11), and waits for it.
// Ctrl-C meanwhile is the program's to handle: caracal outlives it and reports how the program ended.
ProgramEnding runProgram(const ProgramStart& start);

// Windows' name for a crash's exit code (0xC0000005 is STATUS_ACCESS_VIOLATION), or none for an ordinary code.
std::optional<std::string_view> crashName(std::uint32_t exitCode);

// What caracal's console handler answers while a program runs: true (handled, so caracal lives on) for Ctrl-C and
// Ctrl-Break, which the program gets too; false for closing the console or logging off, which end caracal as usual.
bool outlivesConsoleEvent(unsigned long event);

} // namespace driver
