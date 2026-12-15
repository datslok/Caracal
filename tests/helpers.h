#pragma once

#include "run_plan.h"
#include "test.h"
#include "test_result.h"

#include <cstddef>
#include <functional>
#include <string_view>
#include <vector>

// Helpers: copies of tests.exe that run the tests for the one that was started, so a test that crashes or hangs ends
// its helper, not the run. The run gives each a test's number through a pipe and gets its result back through another.
namespace test {

struct HelperRun {
    // Every test in the program, sorted the same in every copy, so a number names the same test in all of them.
    const std::vector<Test>& allTests;
    // The tests to run, as numbers in allTests; the plan's positions and the results are in this order.
    const std::vector<std::size_t>& wanted;
    int timeoutSeconds;
    // Called as each test starts and ends, by one thread at a time.
    std::function<void(std::size_t position)> onStart;
    std::function<void(std::size_t position, const TestResult& result)> onEnd;
};

// Runs the plan's phases, one after another. Throws when a helper can't be started.
std::vector<TestResult> runWithHelpers(const HelperRun& run, const std::vector<Phase>& plan);

// The first word of a helper's command line.
constexpr std::string_view helperFlag = "--helper";

// A helper's whole life: the tests it is told to run, until the pipe closes. The words after helperFlag say which
// helper it is, its two pipes and how long a test may take. Gives the program's exit code.
int runAsHelper(const std::vector<Test>& allTests, const std::vector<std::string_view>& words);

} // namespace test
