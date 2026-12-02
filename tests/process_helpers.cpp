#include "process_helpers.h"

#include <windows.h>

#include <fstream>
#include <iterator>
#include <stdexcept>

namespace {

// A file the started program inherits as one of its standard streams.
HANDLE inheritableFile(const std::filesystem::path& path) {
    SECURITY_ATTRIBUTES inheritable = {};
    inheritable.nLength = sizeof(SECURITY_ATTRIBUTES);
    inheritable.bInheritHandle = TRUE;
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &inheritable, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        throw std::runtime_error("can't create " + path.string());
    }
    return file;
}

} // namespace

ProgramRun runProgram(const std::filesystem::path& program, int timeoutMilliseconds) {
    const std::filesystem::path outputPath = std::filesystem::path(program).replace_extension(".output.txt");
    const std::filesystem::path errorsPath = std::filesystem::path(program).replace_extension(".errors.txt");
    HANDLE output = inheritableFile(outputPath);
    HANDLE errors = inheritableFile(errorsPath);
    // Windows' own structs: zeroed, then the fields needed.
    STARTUPINFOW startup = {};
    startup.cb = sizeof(STARTUPINFOW);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdOutput = output;
    startup.hStdError = errors;
    PROCESS_INFORMATION process = {};
    std::wstring commandLine = L"\"" + program.wstring() + L"\"";
    const BOOL started = CreateProcessW(program.c_str(), commandLine.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
                                        nullptr, nullptr, &startup, &process);
    CloseHandle(output);
    CloseHandle(errors);
    if (!started) {
        throw std::runtime_error("can't start " + program.string());
    }
    ProgramRun run;
    if (WaitForSingleObject(process.hProcess, static_cast<DWORD>(timeoutMilliseconds)) == WAIT_TIMEOUT) {
        TerminateProcess(process.hProcess, 1);
        WaitForSingleObject(process.hProcess, INFINITE);
        run.timedOut = true;
    }
    DWORD exitCode = 0;
    GetExitCodeProcess(process.hProcess, &exitCode);
    run.exitCode = exitCode;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    run.output = bytesOf(outputPath);
    run.errors = bytesOf(errorsPath);
    return run;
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

std::string bytesOf(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}
