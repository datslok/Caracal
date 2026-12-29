#pragma once

#include "pipeline/settings.h"
#include "process_helpers.h"

#include <filesystem>
#include <string>
#include <vector>

// A program built from a test's source, and the messages building it gave.
struct Built {
    bool succeeded = false;
    std::filesystem::path source;
    std::filesystem::path executable;
    std::vector<std::string> messages = {};
};

// The compiled libraries every test build links, in a library cache of the tests' own, fresh each run of tests.exe,
// never the user's.
const std::vector<std::filesystem::path>& testLibraries();

// Writes the source to a fresh folder and builds it there; the test's own file, so nothing comes from the repo.
Built build(const std::string& testName, const std::string& source, int optimize = 2);
Built buildWith(const std::string& testName, const std::string& source, const pipeline::Settings& settings);

// The program's bytes, to compare with those of the same source built otherwise: under one test's name, as a program
// holds its source's path, so two from two folders always differ. Empty, and a failed check, when it isn't built.
std::string programBytes(const std::string& testName, const std::string& source, const pipeline::Settings& settings);

// The text with the source's folder taken out wherever it names it: `program.car`, as a run from its folder shows it.
std::string withoutFolder(std::string text, const std::filesystem::path& source);

// Builds the source at -O0 and at -O2 and runs both: the run, after checking that the two printed the same, wrote the
// same errors and ended alike, since the optimiser must never change what a program does. The errors show the source
// as `program.car`, without its folder. Building gives exactly the expected messages: warnings, as errors stop it.
ProgramRun buildAndRun(const std::string& testName, const std::string& source,
                       const std::vector<std::string>& expectedMessages = {}, pipeline::Settings settings = {});

// What the program prints, the same at -O0 and -O2 and however its structs are passed: every one by address, only the
// large ones, or none (docs/architecture/large-structs.md).
std::string outputAtEveryLimit(const std::string& testName, const std::string& source);

// A run-time error's exit code, and what it writes, its place shown as program.car alone (docs/design/errors.md).
constexpr unsigned long runtimeErrorExitCode = 101;
std::string runtimeError(const std::string& message, int line, int column);

// Checks that the program prints `output`, then stops at that place with that message.
void checkStops(const std::string& testName, const std::string& source, const std::string& output,
                const std::string& message, int line, int column);

// A program that leaked ends with this code after its leak report (docs/design/heap.md). Only one built without
// freeing its lists leaks (docs/design/memory.md), so the report's tests build so.
pipeline::Settings withoutFreeing();
constexpr unsigned long leakExitCode = 102;
