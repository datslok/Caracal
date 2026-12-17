#pragma once

#include "driver/start_program.h"

#include <filesystem>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

// What a program printed and how it ended.
// Lines each ending with a line's end, as a program writes them: an expected output or error, one line an argument,
// so no string literals sit side by side for clang-format to split.
inline std::string textLines(std::initializer_list<std::string_view> lines) {
    std::string text;
    for (const std::string_view line : lines) {
        text.append(line);
        text.push_back('\n');
    }
    return text;
}

struct ProgramRun {
    std::string output;
    // Standard error, kept apart from the output, where a run-time error goes (docs/design/errors.md).
    std::string errors = {};
    unsigned long exitCode = 0;
    bool timedOut = false;
};

// Short enough that a test running a program twice, at -O0 and -O2, ends inside its own 10 s even if both hang: then
// that test fails and the run goes on.
constexpr int programTimeoutMilliseconds = 4000;

// Runs a program with its standard output and standard error each going to a file, and kills it if it takes longer than
// the timeout (rule 11: every run has a timeout, and none outlives the test).
ProgramRun runProgram(const std::filesystem::path& program, int timeoutMilliseconds = programTimeoutMilliseconds);

// The real caracal.exe run from the folder, as a user would, with these words after its name and a cache folder inside
// the folder, never the user's cache.
ProgramRun runCaracal(const std::filesystem::path& folder, const std::wstring& words);

// Windows' own command interpreter: it exits with any code asked and starts programs of its own, which no Caracal
// program can do yet.
std::filesystem::path commandInterpreter();

// A fresh, empty folder under the system's temporary folder, for one test's files.
std::filesystem::path freshFolder(const std::string& name);

// The folder tests.exe runs from, build/<preset>/.
std::filesystem::path testsProgramFolder();

// The repo, found from tests.exe's place in build/<preset>/, so no folder of this machine is built in (rule 7).
std::filesystem::path repoFolder();

// The files in a folder (not below it) with this extension, sorted, so runs and failures keep one order (rule 9).
std::vector<std::filesystem::path> sortedFiles(const std::filesystem::path& folder, std::string_view extension);

// A file's bytes as they are; empty when it can't be read.
std::string bytesOf(const std::filesystem::path& path);

// A tests.exe started by a test, its tests told by one variable to misbehave, its output and errors in one file. It
// draws no bar: the run around it draws its own on the same window.
struct NestedStart {
    std::string folder;
    std::wstring words;
    const wchar_t* variable;
    int timeoutMilliseconds;
};

struct NestedRun {
    driver::ProgramEnding ending;
    std::string output;
};

// The words a nested tests.exe is started with: these, and `--no-bar`.
std::wstring nestedTestsArguments(const std::wstring& words);
NestedRun runNestedTests(const NestedStart& start);
