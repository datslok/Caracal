#include "test.h"

#include "driver/start_program.h"
#include "process_helpers.h"

#include <windows.h>

#include <tlhelp32.h>

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace {

driver::ProgramEnding runCommand(const std::wstring& command, int timeoutMilliseconds = 10000) {
    return driver::runProgram(
        {.program = commandInterpreter(), .arguments = L"/c " + command, .timeoutMilliseconds = timeoutMilliseconds});
}

// The processes started by the given one that still run.
std::vector<std::uint32_t> childrenOf(std::uint32_t processId) {
    std::vector<std::uint32_t> children;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32W entry = {};
    entry.dwSize = sizeof(entry);
    for (BOOL found = Process32FirstW(snapshot, &entry); found; found = Process32NextW(snapshot, &entry)) {
        if (entry.th32ParentProcessID == processId) {
            children.push_back(entry.th32ProcessID);
        }
    }
    CloseHandle(snapshot);
    return children;
}

// Far less than the 30 s the tests' ping would run by itself, so one the job let live is still seen.
constexpr DWORD endingMilliseconds = 5000;

// Whether all the given process started ends soon. Waited for, not looked at once: closing a job only tells Windows to
// end its processes, and on a busy machine they can still be listed a moment later.
bool childrenEnd(std::uint32_t processId) {
    for (const std::uint32_t child : childrenOf(processId)) {
        HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, child);
        if (process == nullptr) {
            continue; // ended since it was listed
        }
        const DWORD waited = WaitForSingleObject(process, endingMilliseconds);
        CloseHandle(process);
        if (waited != WAIT_OBJECT_0) {
            return false;
        }
    }
    return true;
}

} // namespace

TEST(aProgramsExitCodeIsPassedOnWhole) {
    driver::ProgramEnding small = runCommand(L"exit 7");
    CHECK(small.startProblem.empty());
    CHECK_EQUAL(small.exitCode, 7);
    CHECK(!small.timedOut);
    CHECK_EQUAL(runCommand(L"exit 300").exitCode, 300);
    CHECK_EQUAL(runCommand(L"exit -1073741819").exitCode, 0xC0000005u);
}

TEST(theTimeoutStopsTheProgramAndAllItStarted) {
    // ping waits a second between its 30 tries: a grandchild that would outlive cmd if the job let it.
    driver::ProgramEnding ending = runCommand(L"ping -n 30 127.0.0.1 > nul", 1000);
    CHECK(ending.timedOut);
    CHECK(ending.processId != 0);
    CHECK(childrenEnd(ending.processId));
}

// Each wait is told before it starts, so a test that hangs can say which one it hung in (tests/step_record.h).
TEST(eachWaitIsToldBeforeItStarts) {
    std::vector<std::string> waits;
    const auto tell = [&](std::string_view what) { waits.emplace_back(what); };
    driver::runProgram(
        {.program = commandInterpreter(), .arguments = L"/c exit 7", .timeoutMilliseconds = 10000, .onWait = tell});
    CHECK_EQUAL(waits, (std::vector<std::string>{"Windows to start cmd.exe", "cmd.exe to end"}));
    waits.clear();
    driver::runProgram({.program = commandInterpreter(),
                        .arguments = L"/c ping -n 30 127.0.0.1 > nul",
                        .timeoutMilliseconds = 1000,
                        .onWait = tell});
    CHECK_EQUAL(waits, (std::vector<std::string>{"Windows to start cmd.exe", "cmd.exe to end",
                                                 "cmd.exe to end after it was stopped at its limit"}));
}

// cmd starts ping in the background and ends at once: the job's closing must end ping too.
TEST(whatAProgramLeavesRunningEndsWithIt) {
    driver::ProgramEnding ending = runCommand(L"start /b ping -n 30 127.0.0.1 > nul");
    CHECK(!ending.timedOut);
    CHECK_EQUAL(ending.exitCode, 0);
    CHECK(childrenEnd(ending.processId));
}

// Ordinary handles, not inheritable ones: runProgram passes on copies of its own.
TEST(aStartedProgramWritesWhereItIsTold) {
    const std::filesystem::path folder = freshFolder("start_program_streams");
    const std::filesystem::path outputPath = folder / "output.txt";
    const std::filesystem::path errorsPath = folder / "errors.txt";
    HANDLE output = CreateFileW(outputPath.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS,
                                FILE_ATTRIBUTE_NORMAL, nullptr);
    HANDLE errors = CreateFileW(errorsPath.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS,
                                FILE_ATTRIBUTE_NORMAL, nullptr);
    driver::ProgramEnding ending = driver::runProgram({.program = commandInterpreter(),
                                                       .arguments = L"/c echo out& echo err 1>&2",
                                                       .timeoutMilliseconds = 10000,
                                                       .output = output,
                                                       .errors = errors});
    CloseHandle(output);
    CloseHandle(errors);
    CHECK_EQUAL(ending.exitCode, 0);
    CHECK_EQUAL(bytesOf(outputPath), std::string("out\r\n"));
    CHECK_EQUAL(bytesOf(errorsPath), std::string("err \r\n"));
}

TEST(aProgramRunsInTheFolderItIsGiven) {
    const std::filesystem::path folder = freshFolder("start_program_folder");
    driver::ProgramEnding ending = driver::runProgram({.program = commandInterpreter(),
                                                       .arguments = L"/c echo here> here.txt",
                                                       .workingFolder = folder,
                                                       .timeoutMilliseconds = 10000});
    CHECK_EQUAL(ending.exitCode, 0);
    CHECK_EQUAL(bytesOf(folder / "here.txt"), std::string("here\r\n"));
}

TEST(aProgramThatCannotStartSaysWhy) {
    const std::filesystem::path missing = freshFolder("start_program_missing") / "missing.exe";
    driver::ProgramEnding ending = driver::runProgram({.program = missing});
    CHECK(ending.startProblem.starts_with("can't start "));
    CHECK(ending.startProblem.find("missing.exe") != std::string::npos);
}

TEST(crashesAreNamedAndOrdinaryCodesAreNot) {
    CHECK(driver::crashName(0xC0000005) == "STATUS_ACCESS_VIOLATION");
    CHECK(driver::crashName(0xC00000FD) == "STATUS_STACK_OVERFLOW");
    CHECK(driver::crashName(0xC000013A) == "STATUS_CONTROL_C_EXIT");
    CHECK(!driver::crashName(0).has_value());
    CHECK(!driver::crashName(101).has_value());
    CHECK(!driver::crashName(124).has_value());
}

TEST(caracalOutlivesCtrlCButNotTheConsoleClosing) {
    CHECK(driver::outlivesConsoleEvent(CTRL_C_EVENT));
    CHECK(driver::outlivesConsoleEvent(CTRL_BREAK_EVENT));
    CHECK(!driver::outlivesConsoleEvent(CTRL_CLOSE_EVENT));
    CHECK(!driver::outlivesConsoleEvent(CTRL_LOGOFF_EVENT));
    CHECK(!driver::outlivesConsoleEvent(CTRL_SHUTDOWN_EVENT));
}
