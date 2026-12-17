#include "process_helpers.h"

#include "driver/start_program.h"
#include "step_record.h"

#include <windows.h>

#include <algorithm>
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace {

// A file the started program writes one of its standard streams to.
HANDLE createdFile(const std::filesystem::path& path) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        throw std::runtime_error("can't create " + path.string());
    }
    return file;
}

} // namespace

// Started as caracal starts programs (driver/start_program.h), in a job of its own, so none outlives the test.
ProgramRun runProgram(const std::filesystem::path& program, int timeoutMilliseconds) {
    const std::filesystem::path outputPath = std::filesystem::path(program).replace_extension(".output.txt");
    const std::filesystem::path errorsPath = std::filesystem::path(program).replace_extension(".errors.txt");
    HANDLE output = createdFile(outputPath);
    HANDLE errors = createdFile(errorsPath);
    const driver::ProgramEnding ending = driver::runProgram({.program = program,
                                                             .timeoutMilliseconds = timeoutMilliseconds,
                                                             .output = output,
                                                             .errors = errors,
                                                             .onWait = test::recordStep});
    test::recordStep(test::testsOwnCode);
    CloseHandle(output);
    CloseHandle(errors);
    if (!ending.startProblem.empty()) {
        throw std::runtime_error(ending.startProblem);
    }
    return {.output = bytesOf(outputPath),
            .errors = bytesOf(errorsPath),
            .exitCode = ending.exitCode,
            .timedOut = ending.timedOut};
}

ProgramRun runCaracal(const std::filesystem::path& folder, const std::wstring& words) {
    const std::wstring cache = L"--set \"cache.folder=" + (folder / "cache").wstring() + L"\"";
    HANDLE output = createdFile(folder / "caracal.output.txt");
    HANDLE errors = createdFile(folder / "caracal.errors.txt");
    const driver::ProgramEnding ending = driver::runProgram({.program = testsProgramFolder() / "caracal.exe",
                                                             .arguments = words + L" " + cache,
                                                             .workingFolder = folder,
                                                             .timeoutMilliseconds = 60000,
                                                             .output = output,
                                                             .errors = errors,
                                                             .onWait = test::recordStep});
    test::recordStep(test::testsOwnCode);
    CloseHandle(output);
    CloseHandle(errors);
    return {.output = bytesOf(folder / "caracal.output.txt"),
            .errors = bytesOf(folder / "caracal.errors.txt"),
            .exitCode = ending.exitCode,
            .timedOut = ending.timedOut};
}

std::filesystem::path commandInterpreter() {
    std::wstring folder(MAX_PATH, L'\0');
    folder.resize(GetSystemDirectoryW(folder.data(), MAX_PATH));
    return std::filesystem::path(folder) / "cmd.exe";
}

std::filesystem::path freshFolder(const std::string& name) {
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "caracal_tests" / name;
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    return folder;
}

std::filesystem::path testsProgramFolder() {
    std::wstring path(MAX_PATH, L'\0');
    while (true) {
        const DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (length < path.size()) {
            path.resize(length);
            return std::filesystem::path(path).parent_path();
        }
        path.resize(path.size() * 2);
    }
}

std::filesystem::path repoFolder() {
    return testsProgramFolder().parent_path().parent_path();
}

std::vector<std::filesystem::path> sortedFiles(const std::filesystem::path& folder, std::string_view extension) {
    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::directory_iterator(folder)) {
        if (entry.path().extension() == extension) {
            files.push_back(entry.path());
        }
    }
    std::ranges::sort(files);
    return files;
}

std::string bytesOf(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

std::wstring nestedTestsArguments(const std::wstring& words) {
    return L"--no-bar " + words;
}

NestedRun runNestedTests(const NestedStart& start) {
    const std::filesystem::path outputPath = freshFolder(start.folder) / "output.txt";
    HANDLE output = createdFile(outputPath);
    SetEnvironmentVariableW(start.variable, L"1");
    NestedRun run = {.ending = driver::runProgram({.program = testsProgramFolder() / "tests.exe",
                                                   .arguments = nestedTestsArguments(start.words),
                                                   .timeoutMilliseconds = start.timeoutMilliseconds,
                                                   .output = output,
                                                   .errors = output}),
                     .output = ""};
    SetEnvironmentVariableW(start.variable, nullptr);
    CloseHandle(output);
    run.output = bytesOf(outputPath);
    return run;
}
