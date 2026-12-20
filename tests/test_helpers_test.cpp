#include "test.h"

#include "driver/start_program.h"
#include "process_helpers.h"
#include "run_plan.h"
#include "step_record.h"
#include "test_result.h"

#include <windows.h>

#include <chrono>
#include <filesystem>
#include <optional>
#include <string>
#include <thread>
#include <vector>

// How a run is shared out between the helpers (docs/architecture/testing.md): the plan, a result sent through a pipe,
// and whole runs of tests.exe in which tests crash, hang and fail.

namespace {

using Positions = std::vector<std::size_t>;

std::vector<test::Test> testsNamed(const std::vector<std::string_view>& names) {
    std::vector<test::Test> tests;
    for (const std::string_view name : names) {
        tests.push_back({.name = name, .function = nullptr, .file = "a.cpp", .line = 1});
    }
    return tests;
}

// Set for the tests.exe started below, whose tests then misbehave; they pass at once in any other run.
constexpr const wchar_t* misbehaveVariable = L"CARACAL_TEST_MISBEHAVE";

bool asked() {
    return GetEnvironmentVariableW(misbehaveVariable, nullptr, 0) != 0;
}

NestedRun runMisbehaving(const std::string& folder, const std::wstring& words) {
    return runNestedTests(
        {.folder = folder, .words = words, .variable = misbehaveVariable, .timeoutMilliseconds = 8000});
}

} // namespace

// The run around it draws the bar on the same window; a nested one's lines would land among its own.
TEST(aNestedRunDrawsNoBar) {
    CHECK(nestedTestsArguments(L"--timeout 1 misbehaving") == L"--no-bar --timeout 1 misbehaving");
    const NestedRun run = runMisbehaving("misbehaving_bar", L"misbehavingNot");
    CHECK_EQUAL(run.ending.exitCode, 0);
}

// A misspelt option would otherwise pick tests by its name and match none of them, quietly.
TEST(anUnknownOptionIsRefused) {
    const NestedRun run = runMisbehaving("misbehaving_unknown", L"--timout 1 misbehavingNot");
    CHECK_EQUAL(run.ending.exitCode, 1);
    CHECK(run.output.contains("`--timout` isn't an option of tests.exe"));
}

TEST(theSlowestTestsStartFirst) {
    const std::vector<test::Phase> phases = test::planRun(testsNamed({"a", "b", "c", "d"}), {1.0, 5.0, 0.5, 5.0}, 8);
    REQUIRE_EQUAL(phases.size(), 1);
    CHECK_EQUAL(phases[0].tests, (Positions{1, 3, 0, 2}));
}

TEST(testsThatNeedTheMachineAloneRunLastOneAtATime) {
    std::vector<test::Test> tests = testsNamed({"a", "alone", "b", "alsoAlone"});
    tests[1].alone = true;
    tests[3].alone = true;
    const std::vector<test::Phase> phases = test::planRun(tests, {3.0, 9.0, 4.0, 8.0}, 8);
    REQUIRE_EQUAL(phases.size(), 2);
    CHECK_EQUAL(phases[0].tests, (Positions{2, 0}));
    CHECK_EQUAL(phases[0].helpers, 2);
    CHECK_EQUAL(phases[1].tests, (Positions{1, 3}));
    CHECK_EQUAL(phases[1].helpers, 1);
}

// A helper takes a while to start, so a few quick tests don't get eight.
TEST(aShortRunStartsFewHelpers) {
    const std::vector<test::Test> tests = testsNamed({"a", "b", "c", "d"});
    CHECK_EQUAL(test::planRun(tests, {0.1, 0.1, 0.1, 0.1}, 8).at(0).helpers, 1);
    CHECK_EQUAL(test::planRun(tests, {0.8, 0.8, 0.8, 0.1}, 8).at(0).helpers, 3);
    CHECK_EQUAL(test::planRun(tests, {9.0, 9.0, 9.0, 9.0}, 8).at(0).helpers, 4);
    CHECK_EQUAL(test::planRun(tests, {9.0, 9.0, 9.0, 9.0}, 2).at(0).helpers, 2);
}

TEST(aResultIsReadBackAsItWasSent) {
    const test::Outcome outcome = {.failures = {"a.cpp:1: first\nits second line", "a.cpp:2: caf\xC3\xA9"}};
    const test::TestResult result = test::parseResult(test::formatResult(0.25, outcome));
    CHECK(result.ending == test::Ending::finished);
    CHECK_EQUAL(result.seconds, 0.25);
    CHECK_EQUAL(result.failures, outcome.failures);
    CHECK(test::parseResult(test::formatResult(1.5, {})).failures.empty());
}

// The plant tool takes FAILED and TIMED OUT for a caught bug and a crash for none, so a crash must say neither.
TEST(eachWayATestEndsHasItsOwnWord) {
    const test::Test test = testsNamed({"adds"})[0];
    CHECK_EQUAL(test::resultText(test, {}, 10), "");
    CHECK_EQUAL(test::resultText(test, {.failures = {"a.cpp:1: no"}}, 10), "FAILED adds\n  a.cpp:1: no\n");
    CHECK_EQUAL(test::resultText(test, {.ending = test::Ending::timedOut}, 10), "TIMED OUT adds after 10 s\n");
    // With what it was waiting for, when its helper recorded it.
    CHECK_EQUAL(test::resultText(test,
                                 {.ending = test::Ending::timedOut,
                                  .lastStep = "waiting since 08:21:56.982 for: program.exe to end"},
                                 10),
                "TIMED OUT adds after 10 s; waiting since 08:21:56.982 for: program.exe to end\n");
    CHECK_EQUAL(test::resultText(test, {.ending = test::Ending::crashed, .exitCode = 0xC0000005}, 10),
                "CRASHED adds, exit code 0xC0000005\n");
}

// The next six pass at once, except in the tests.exe the tests after them start.
TEST(misbehavingCrash) {
    if (asked()) {
        TerminateProcess(GetCurrentProcess(), 0xC0000005);
    }
}

// The library's own check stops it, in the release build too (docs/architecture/build.md).
TEST(misbehavingEmptyRead) {
    const std::optional<int> value = asked() ? std::nullopt : std::optional(1);
    CHECK_EQUAL(*value, 1);
}

TEST(misbehavingHang) {
    if (asked()) {
        std::this_thread::sleep_for(std::chrono::hours(1));
    }
}

// Hangs in a program's run, ping's 30 s, as the stall seen three times did.
TEST(misbehavingWait) {
    if (asked()) {
        driver::runProgram({.program = commandInterpreter(),
                            .arguments = L"/c ping -n 30 127.0.0.1 > nul",
                            .onWait = test::recordStep});
    }
}

TEST(misbehavingFailure) {
    CHECK_EQUAL(asked(), false);
}

TEST(misbehavingNot) {
    CHECK(true);
}

TEST(aCrashOrAHangCostsItsOwnTestOnly) {
    const NestedRun run = runMisbehaving("misbehaving", L"--timeout 1 misbehaving");
    CHECK(!run.ending.timedOut);
    CHECK_EQUAL(run.ending.exitCode, 1);
    const std::size_t crash = run.output.find("CRASHED misbehavingCrash, exit code 0xC0000005");
    const std::size_t emptyRead = run.output.find("CRASHED misbehavingEmptyRead, exit code ");
    const std::size_t hang = run.output.find("TIMED OUT misbehavingHang after 1 s; waiting since ");
    const std::size_t wait = run.output.find("TIMED OUT misbehavingWait after 1 s; waiting since ");
    const std::size_t failure = run.output.find("FAILED misbehavingFailure");
    CHECK(failure != std::string::npos);
    // In the order of their file, whichever ended first.
    CHECK(crash < emptyRead);
    CHECK(emptyRead < hang);
    CHECK(hang < wait);
    CHECK(wait < failure);
    // Each says what it was waiting for: its own code, or the program it ran.
    CHECK(run.output.find(" for: the test's own code", hang) < wait);
    CHECK(run.output.find(" for: cmd.exe to end", wait) < failure);
    CHECK(run.output.find("6 tests, 5 failed") != std::string::npos);
    CHECK(run.output.find("misbehavingNot") == std::string::npos);
}

TEST(oneHelperAtATimeFindsTheSame) {
    const NestedRun run = runMisbehaving("misbehaving_one", L"--at-once 1 --timeout 1 misbehaving");
    CHECK(!run.ending.timedOut);
    CHECK_EQUAL(run.ending.exitCode, 1);
    CHECK(run.output.find("6 tests, 5 failed") != std::string::npos);
}

TEST(anOptionWithNoNumberIsRefused) {
    const NestedRun run = runMisbehaving("misbehaving_option", L"--at-once misbehavingNot");
    CHECK_EQUAL(run.ending.exitCode, 1);
    CHECK_EQUAL(run.output, "--at-once takes a whole number, more than 0.\r\n");
}

// The step a test waits for is kept in a file, so the run can still read it once the helper is killed.
TEST(aRecordedStepIsReadBackWithItsTime) {
    test::recordStep("program.exe to end");
    const std::string step = test::recordedStep(std::filesystem::temp_directory_path());
    CHECK(step.starts_with("waiting since "));
    CHECK(step.ends_with(" for: program.exe to end"));
    CHECK_EQUAL(step.size(), std::string_view("waiting since 08:21:56.982 for: program.exe to end").size());
    CHECK_EQUAL(test::recordedStep(freshFolder("noStepRecorded")), "");
}

// Once a program the tests run has ended, a hang after it is the test's own again.
TEST(aProgramsEndGivesTheStepBackToTheTest) {
    test::recordStep("something else");
    runCaracal(freshFolder("stepAfterAProgram"), L"--version");
    CHECK(test::recordedStep(std::filesystem::temp_directory_path()).ends_with(" for: the test's own code"));
}

// Two helpers writing into one folder would delete each other's files.
TEST(aHelperHasATemporaryFolderOfItsOwn) {
    const std::filesystem::path folder = std::filesystem::temp_directory_path();
    CHECK(std::filesystem::is_directory(folder));
    CHECK(folder.generic_string().find("/caracal_helpers/") != std::string::npos);
}
