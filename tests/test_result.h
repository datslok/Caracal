#pragma once

#include "test.h"

#include <string>
#include <string_view>
#include <vector>

namespace test {

enum class Ending {
    finished,
    timedOut,
    crashed,
};

// How one test went, as its helper told it, or as the helper's own end showed.
struct TestResult {
    Ending ending = Ending::finished;
    double seconds = 0.0;
    unsigned long exitCode = 0; // of the helper, when the test crashed it
    std::vector<std::string> failures = {};
    std::string lastStep = {}; // what a timed-out test was waiting for, as its helper recorded it (step_record.h)

    bool passed() const {
        return ending == Ending::finished && failures.empty();
    }
};

// A finished test's result as a helper sends it, and read back.
std::string formatResult(double seconds, const Outcome& outcome);
TestResult parseResult(std::string_view text);

// What the run prints about a test: nothing when it passed.
std::string resultText(const Test& test, const TestResult& result, int timeoutSeconds);

} // namespace test
