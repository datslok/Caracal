#include "test.h"

#include "driver/run.h"
#include "driver/start_program.h"
#include "process_helpers.h"

#include <windows.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

// caracal run and build end to end: the real caracal.exe, started as a user would, each test with a cache of its own
// (never the user's) and its own folder to run from.
namespace {

constexpr const wchar_t* warmedVariable = L"CARACAL_TESTS_WARMED";

// A caracal.exe Windows has never seen waits about 4 s on its first run while it is checked, 8 runs at once alike
// (docs/architecture/test-runner.md): run once before the helpers, that wait falls in no test's 10 s.
void warmUpCaracal() {
    runCaracal(freshFolder("warmUpCaracal"), L"--version");
    SetEnvironmentVariableW(warmedVariable, L"1");
}

const test::SetUp warmUp(warmUpCaracal);

void write(const std::filesystem::path& path, const std::string& text) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file << text;
}

// A fresh folder holding fib.car with the given text.
std::filesystem::path folderWithFib(const std::string& name, const std::string& text) {
    const std::filesystem::path folder = freshFolder(name);
    write(folder / "fib.car", text);
    return folder;
}

std::vector<std::filesystem::path> programsIn(const std::filesystem::path& cache) {
    std::vector<std::filesystem::path> programs;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(cache / "o")) {
        if (entry.path().extension() == ".exe") {
            programs.push_back(entry.path());
        }
    }
    return programs;
}

// A file's last-written time in Windows' 100 ns ticks (std::filesystem's are whole seconds here).
std::int64_t writeTicks(const std::filesystem::path& path) {
    WIN32_FILE_ATTRIBUTE_DATA data = {};
    GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data);
    return static_cast<std::int64_t>((static_cast<std::uint64_t>(data.ftLastWriteTime.dwHighDateTime) << 32) |
                                     data.ftLastWriteTime.dwLowDateTime);
}

void setWriteTicks(const std::filesystem::path& path, std::int64_t ticks) {
    HANDLE file = CreateFileW(path.c_str(), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    const FILETIME time = {.dwLowDateTime = static_cast<DWORD>(ticks),
                           .dwHighDateTime = static_cast<DWORD>(static_cast<std::uint64_t>(ticks) >> 32)};
    SetFileTime(file, nullptr, nullptr, &time);
    CloseHandle(file);
}

const std::string runtimeErrorProgram = "zero := 0\nprint(1 // zero)\n";
const std::string typoProgram = "fib := 1\nprint(fibb)\n";

} // namespace

// The helpers inherit the environment the run set before starting them.
TEST(caracalWasRunOnceBeforeTheHelpers) {
    CHECK(GetEnvironmentVariableW(warmedVariable, nullptr, 0) != 0);
}

TEST(aRunPrintsWhatTheProgramPrints) {
    const std::filesystem::path folder = folderWithFib("run_prints", "print(42)\n");
    const ProgramRun run = runCaracal(folder, L"run fib.car");
    CHECK_EQUAL(run.output, std::string("42\n"));
    CHECK_EQUAL(run.errors, std::string(""));
    CHECK_EQUAL(run.exitCode, 0);
}

TEST(aRunTimeErrorEndsTheRunWith101) {
    const std::filesystem::path folder = folderWithFib("run_runtime_error", runtimeErrorProgram);
    const ProgramRun run = runCaracal(folder, L"run fib.car");
    CHECK_EQUAL(run.exitCode, 101);
    CHECK(run.errors.contains("fib.car:2:"));
}

TEST(mistakesInTheCodeEndTheRunWith1AndTheirMessages) {
    const std::filesystem::path folder = folderWithFib("run_mistake", typoProgram);
    const ProgramRun run = runCaracal(folder, L"run fib.car");
    CHECK_EQUAL(run.exitCode, 1);
    CHECK_EQUAL(run.output, std::string(""));
    CHECK(run.errors.contains("fibb"));
    CHECK(run.errors.contains(" --> fib.car:2:7"));
    // A file is no terminal, so no colour.
    CHECK(!run.errors.contains("\x1b["));
    CHECK(!std::filesystem::exists(folder / "cache" / "o"));
}

// A file is named relative to the folder caracal runs in, however it was typed, so no folder outside it shows in
// messages or travels inside a program (docs/design/errors.md).
TEST(aSourceIsNamedRelativeToTheFolderCaracalRunsIn) {
    const std::filesystem::path folder = folderWithFib("run_relative_names", typoProgram);
    std::filesystem::create_directories(folder / "games");
    write(folder / "games" / "fib.car", typoProgram);
    const std::wstring here = (folder / "fib.car").wstring();
    const std::wstring below = (folder / "games" / "fib.car").wstring();
    CHECK(runCaracal(folder, L"run \"" + here + L"\"").errors.contains(" --> fib.car:2:7"));
    CHECK(runCaracal(folder, L"run \"" + below + L"\"").errors.contains(" --> games/fib.car:2:7"));
    CHECK(runCaracal(folder / "games", L"run ../fib.car").errors.contains(" --> ../fib.car:2:7"));
}

TEST(messagesTakeTheirSettings) {
    const std::filesystem::path folder = folderWithFib("run_message_settings", typoProgram);
    CHECK(runCaracal(folder, L"run fib.car --set color=always").errors.contains("\x1b["));
    CHECK(runCaracal(folder, L"run fib.car --set messageFormat=json").errors.starts_with("{\"type\":\"message\""));
}

// A tool reading the JSON form always gets a last line, built or found in the cache.
TEST(theJsonFormEndsInASummaryWithoutMessagesToo) {
    const std::filesystem::path folder = folderWithFib("run_json_summary", "print(7)\n");
    const std::string built = runCaracal(folder, L"run fib.car --set messageFormat=json").errors;
    CHECK(built.starts_with("{\"type\":\"summary\""));
    CHECK_EQUAL(runCaracal(folder, L"run fib.car --set messageFormat=json").errors, built);
}

// Seen through the shortcut: the source changed to print(8) but kept its size and time, which the cache trusts, so
// a second run that found the program prints 7; a rebuild would print 8.
TEST(aSecondRunFindsTheProgramInTheCache) {
    const std::filesystem::path folder = folderWithFib("run_cached", "print(7)\n");
    const std::int64_t anHourAgo = writeTicks(folder / "fib.car") - 3'600LL * 10'000'000;
    setWriteTicks(folder / "fib.car", anHourAgo);
    CHECK_EQUAL(runCaracal(folder, L"run fib.car").output, std::string("7\n"));
    write(folder / "fib.car", "print(8)\n");
    setWriteTicks(folder / "fib.car", anHourAgo);
    CHECK_EQUAL(runCaracal(folder, L"run fib.car").output, std::string("7\n"));
    CHECK_EQUAL(programsIn(folder / "cache").size(), 1);
}

// The same change that the cache trusts is seen when told not to use it, for timing and debugging the compiler. What
// was built is kept, so the next run finds it.
TEST(aRunToldNotToUseTheCacheBuildsAgain) {
    const std::filesystem::path folder = folderWithFib("run_uncached", "print(7)\n");
    const std::int64_t anHourAgo = writeTicks(folder / "fib.car") - 3'600LL * 10'000'000;
    setWriteTicks(folder / "fib.car", anHourAgo);
    CHECK_EQUAL(runCaracal(folder, L"run fib.car").output, std::string("7\n"));
    write(folder / "fib.car", "print(8)\n");
    setWriteTicks(folder / "fib.car", anHourAgo);
    CHECK_EQUAL(runCaracal(folder, L"run fib.car --set cache.use=false").output, std::string("8\n"));
    CHECK_EQUAL(runCaracal(folder, L"run fib.car").output, std::string("8\n"));
    const ProgramRun unchanged = runCaracal(folder, L"run fib.car --set cache.use=false --set timeReport=true");
    CHECK_EQUAL(unchanged.output, std::string("8\n"));
    CHECK(unchanged.errors.contains("LLVM"));
}

// caracal's own lines end as its programs' do, in \n alone, not C's \r\n for Windows' text.
TEST(caracalsOwnLinesEndInNewlineAlone) {
    const std::filesystem::path folder = freshFolder("run_newlines");
    const ProgramRun run = runCaracal(folder, L"--version");
    CHECK(run.output.ends_with("\n"));
    CHECK(!run.output.contains("\r"));
}

TEST(anotherSettingIsAnotherProgram) {
    const std::filesystem::path folder = folderWithFib("run_settings_key", "print(7)\n");
    runCaracal(folder, L"run fib.car");
    runCaracal(folder, L"run fib.car --set optimize=0");
    CHECK_EQUAL(programsIn(folder / "cache").size(), 2);
    runCaracal(folder, L"run fib.car --set stackOverflowRoomKilobytes=64");
    CHECK_EQUAL(programsIn(folder / "cache").size(), 3);
}

// At -O0 the loop stays a loop: it never ends on its own.
TEST(theTimeoutEndsTheRunWith124) {
    const std::filesystem::path folder = folderWithFib("run_timeout", "n := 0\nwhile n >= 0 do\n    n = n * 1\n");
    const ProgramRun run = runCaracal(folder, L"run fib.car --set optimize=0 --set timeout=1");
    CHECK_EQUAL(run.exitCode, 124);
    CHECK_EQUAL(run.errors, std::string("caracal: fib.car was stopped after 1 second (--set timeout=1)\n"));
}

// Running out of stack is the program's own run-time error, which caracal passes on: the file named as typed, 101.
TEST(aStackOverflowUnderRunIsTheProgramsError) {
    const std::filesystem::path folder =
        folderWithFib("run_crash", "down(n: i64) -> i64 :=\n    return down(n + 1) + 1\nprint(down(0))\n");
    const ProgramRun run = runCaracal(folder, L"run fib.car --set optimize=0");
    CHECK_EQUAL(run.exitCode, 101u);
    CHECK(run.errors.starts_with(
        "error at run time: stack overflow: calls nested too deep for the 8 MB stack\n" " --> fib.car:"));
    CHECK(run.errors.contains(" times\ncalled from fib.car:3:7\nhelp: "));
}

// A crash is no longer something a Caracal program does, so its line is checked from a made-up ending.
TEST(aCrashIsNamedAndItsCodePassedOn) {
    const driver::RunResult result = driver::programEnding({.exitCode = 0xC0000005u}, "fib.car", 0);
    CHECK_EQUAL(result.exitCode, static_cast<int>(0xC0000005u));
    CHECK_EQUAL(result.errors, std::string("caracal: fib.car crashed: STATUS_ACCESS_VIOLATION (0xC0000005)\n"));
}

TEST(aMissingFileIsAMessage) {
    const std::filesystem::path folder = freshFolder("run_missing");
    const ProgramRun run = runCaracal(folder, L"run missing.car");
    CHECK_EQUAL(run.exitCode, 1);
    CHECK(run.errors.contains("missing.car"));
}

TEST(buildWritesTheProgramIntoTheCurrentFolder) {
    const std::filesystem::path folder = folderWithFib("build_here", "print(42)\n");
    const ProgramRun build = runCaracal(folder, L"build fib.car");
    CHECK_EQUAL(build.exitCode, 0);
    CHECK_EQUAL(build.output, std::string(""));
    CHECK_EQUAL(build.errors, std::string(""));
    REQUIRE(std::filesystem::exists(folder / "fib.exe"));
    CHECK_EQUAL(runProgram(folder / "fib.exe").output, std::string("42\n"));
}

TEST(buildWritesWhereOutputSays) {
    const std::filesystem::path folder = folderWithFib("build_output", "print(42)\n");
    CHECK_EQUAL(runCaracal(folder, L"build fib.car -o game.exe").exitCode, 0);
    CHECK(std::filesystem::exists(folder / "game.exe"));
    CHECK(!std::filesystem::exists(folder / "fib.exe"));
}

TEST(buildWithMistakesWritesNothing) {
    const std::filesystem::path folder = folderWithFib("build_mistake", typoProgram);
    const ProgramRun build = runCaracal(folder, L"build fib.car");
    CHECK_EQUAL(build.exitCode, 1);
    CHECK(build.errors.contains("fibb"));
    CHECK(!std::filesystem::exists(folder / "fib.exe"));
}

namespace {

// The stages a time report names, in its order: each line's words after "ms  ".
std::vector<std::string> reportedStages(const std::string& report) {
    std::vector<std::string> stages;
    std::size_t lineStart = 0;
    while (lineStart < report.size()) {
        const std::size_t lineEnd = report.find('\n', lineStart);
        const std::string line = report.substr(lineStart, lineEnd - lineStart);
        const std::size_t unit = line.find(" ms  ");
        if (unit != std::string::npos) {
            stages.push_back(line.substr(unit + 5));
        }
        lineStart = lineEnd == std::string::npos ? report.size() : lineEnd + 1;
    }
    return stages;
}

using Stages = std::vector<std::string>;

} // namespace

TEST(theTimeReportNamesEachStageInTheOrderTheyRan) {
    const std::filesystem::path folder = folderWithFib("time_report", "print(42)\n");
    const ProgramRun run = runCaracal(folder, L"run fib.car --set timeReport=true");
    CHECK_EQUAL(run.exitCode, 0);
    CHECK_EQUAL(run.output, std::string("42\n"));
    CHECK(run.errors.starts_with("compile time of fib.car:\n"));
    CHECK_EQUAL(reportedStages(run.errors), (Stages{"cache", "reading", "lexing", "parsing", "checking", "lowering",
                                                    "LLVM", "stack table", "linking", "total"}));
}

TEST(theTimeReportOfAProgramFromTheCacheSaysSo) {
    const std::filesystem::path folder = folderWithFib("time_report_cached", "print(42)\n");
    runCaracal(folder, L"run fib.car");
    const ProgramRun run = runCaracal(folder, L"run fib.car --set timeReport=true");
    CHECK(run.errors.starts_with("compile time of fib.car: none, it came from the cache\n"));
    CHECK_EQUAL(reportedStages(run.errors), (Stages{"cache", "total"}));
}

// Building stops after the checker finds a mistake, so the report ends there; the messages follow it.
TEST(theTimeReportStopsWhereTheBuildStopped) {
    const std::filesystem::path folder = folderWithFib("time_report_mistake", typoProgram);
    const ProgramRun run = runCaracal(folder, L"run fib.car --set timeReport=true --set color=never");
    CHECK_EQUAL(run.exitCode, 1);
    CHECK_EQUAL(reportedStages(run.errors), (Stages{"cache", "reading", "lexing", "parsing", "checking", "total"}));
    CHECK(run.errors.find("total") < run.errors.find("fibb"));
}

// The JSON form comes first, so the messages' summary stays the last line.
TEST(theTimeReportInJsonComesBeforeTheMessages) {
    const std::filesystem::path folder = folderWithFib("time_report_json", typoProgram);
    const ProgramRun run = runCaracal(folder, L"run fib.car --set timeReport=true --set messageFormat=json");
    CHECK(run.errors.starts_with(R"({"type":"compileTime","source":"fib.car","fromCache":false,"stages":[)"));
    CHECK(run.errors.contains("\n{\"type\":\"message\""));
}

TEST(withoutTheSettingThereIsNoTimeReport) {
    const std::filesystem::path folder = folderWithFib("time_report_off", "print(42)\n");
    CHECK_EQUAL(runCaracal(folder, L"build fib.car").errors, std::string(""));
}
