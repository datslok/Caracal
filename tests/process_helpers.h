#pragma once

#include <filesystem>
#include <string>

// What a program printed and how it ended.
struct ProgramRun {
    std::string output;
    unsigned long exitCode = 0;
    bool timedOut = false;
};

// Runs a program with its standard output going to a file, and kills it if it takes longer than the timeout
// (rule 11: every run has a timeout, and none outlives the test).
ProgramRun runProgram(const std::filesystem::path& program, int timeoutMilliseconds = 10000);

// A fresh, empty folder under the system's temporary folder, for one test's files.
std::filesystem::path freshFolder(const std::string& name);

// The folder tests.exe runs from, build/<preset>/.
std::filesystem::path testsProgramFolder();
