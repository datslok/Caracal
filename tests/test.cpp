#include "test.h"

#include "progress.h"
#include "watchdog.h"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <exception>
#include <fstream>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

namespace test {

namespace {

// The outcome checks write into: the running test's, or a nested one while a framework test runs a body.
Outcome* currentOutcome = nullptr;

void print(const std::string& text) {
    std::fputs(text.c_str(), stdout);
}

// A test runs when no names were asked for, or when its name contains one of them.
bool isWanted(const Test& test, const std::vector<std::string_view>& wanted) {
    if (wanted.empty()) {
        return true;
    }
    return std::ranges::any_of(wanted, [&](std::string_view part) { return nameContains(test.name, part); });
}

} // namespace

bool nameContains(std::string_view name, std::string_view word) {
    const auto sameLetter = [](char a, char b) {
        return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
    };
    return !std::ranges::search(name, word, sameLetter).empty() || word.empty();
}

std::vector<Test>& allTests() {
    static std::vector<Test> tests;
    return tests;
}

Registrar::Registrar(std::string_view name, TestFunction function, std::string_view file, int line) {
    allTests().push_back({.name = name, .function = function, .file = file, .line = line});
}

void recordFailure(std::string_view file, int line, std::string_view message) {
    if (currentOutcome == nullptr) {
        throw std::logic_error("a check ran outside a test");
    }
    currentOutcome->failures.push_back(std::format("{}:{}: {}", file, line, message));
}

Outcome runTest(const Test& test) {
    Outcome outcome;
    Outcome* outer = std::exchange(currentOutcome, &outcome);
    try {
        test.function();
    } catch (const RequireFailed&) {
        // Already recorded by the REQUIRE that threw; it only stops this test. If nothing was recorded, the recording
        // itself is broken, and the run must still fail rather than pass.
        if (outcome.failures.empty()) {
            outcome.failures.push_back(
                std::format("{}:{}: a REQUIRE stopped the test but recorded no failure", test.file, test.line));
        }
    } catch (const std::exception& error) {
        outcome.failures.push_back(std::format("{}:{}: threw: {}", test.file, test.line, error.what()));
    } catch (...) {
        outcome.failures.push_back(
            std::format("{}:{}: threw something that is not a std::exception", test.file, test.line));
    }
    currentOutcome = outer;
    return outcome;
}

} // namespace test

namespace {

// The tests asked for, in the same order every run (rule 9): files register in no fixed order, so sorted by file and
// line.
std::vector<test::Test> selectTests(const std::vector<std::string_view>& wanted) {
    std::vector<test::Test> tests;
    for (const test::Test& test : test::allTests()) {
        if (test::isWanted(test, wanted)) {
            tests.push_back(test);
        }
    }
    std::ranges::sort(tests, {}, [](const test::Test& test) { return std::pair(test.file, test.line); });
    return tests;
}

std::string readFile(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

// This run's times replace last run's; tests not run this time keep theirs, so a filtered run loses nothing.
void saveTimes(const std::string& path, test::TestTimes times, const std::vector<test::TestTime>& thisRun) {
    for (const test::TestTime& time : thisRun) {
        times.insert_or_assign(std::string(time.name), time.seconds);
    }
    std::vector<test::TestTime> all;
    for (const auto& [name, seconds] : times) {
        all.push_back({.name = name, .seconds = seconds});
    }
    std::ofstream(path, std::ios::binary) << test::formatTestTimes(all);
}

// Prints a failed test's messages; returns whether it passed.
bool report(const test::Test& test, const test::Outcome& outcome) {
    if (outcome.failures.empty()) {
        return true;
    }
    test::print(std::format("FAILED {}\n", test.name));
    for (const std::string& failure : outcome.failures) {
        test::print(std::format("  {}\n", failure));
    }
    return false;
}

// A test that runs past this is a hang (CLAUDE.md rule 11); routine tests take seconds.
constexpr int defaultTimeoutSeconds = 10;

// --timeout N: the seconds each test may take. Removed from the words; nothing when it is missing or not a number.
std::optional<int> takeTimeout(std::vector<std::string_view>& words) {
    const auto flag = std::ranges::find(words, "--timeout");
    if (flag == words.end()) {
        return defaultTimeoutSeconds;
    }
    int seconds = 0;
    const bool hasValue = flag + 1 != words.end();
    const std::string_view value = hasValue ? *(flag + 1) : std::string_view();
    auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), seconds);
    words.erase(flag, hasValue ? flag + 2 : flag + 1);
    if (!hasValue || error != std::errc{} || end != value.data() + value.size() || seconds <= 0) {
        return std::nullopt;
    }
    return seconds;
}

// What a hang does: names the test, then ends the whole run as a failure. TerminateProcess, as _Exit still lets each
// library tidy up, and LLVM's then waits for ever for threads Windows has already stopped.
void endHungRun(std::string_view name, int seconds) {
    const std::string message =
        std::format("\nTIMED OUT {} after {} s; the run is stopped (--timeout sets the limit)\n", name, seconds);
    std::fputs(message.c_str(), stdout);
    std::fflush(stdout);
    TerminateProcess(GetCurrentProcess(), 1);
}

// The test runner's own clock: timing tests is not the compiler, so rule 9's clock interface does not apply here.
double secondsSince(std::chrono::steady_clock::time_point start) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

} // namespace

// tests.exe [--times] [--timeout seconds] [name...]: runs every test, or those whose names contain one of the given
// parts, with the progress bar on the window. --times lists the slowest tests after; --timeout is how long one test
// may take, 10 s by default. Exit code 1 on failure or a hang.
int main(int argumentCount, char** arguments) {
    std::vector<std::string_view> wanted(arguments + 1, arguments + argumentCount);
    bool showTimes = std::erase(wanted, "--times") > 0;
    const std::optional<int> timeoutSeconds = takeTimeout(wanted);
    if (!timeoutSeconds) {
        test::print("--timeout takes a whole number of seconds, more than 0.\n");
        return 1;
    }
    // Never destroyed, so it still watches while the program exits, past main's end.
    auto* watchdog =
        new test::Watchdog(std::chrono::seconds(*timeoutSeconds),
                           [seconds = *timeoutSeconds](std::string_view name) { endHungRun(name, seconds); });

    std::vector<test::Test> tests = selectTests(wanted);
    // A filter that matches nothing is a typo, not a pass.
    if (tests.empty()) {
        test::print("No test matches.\n");
        return 1;
    }

    std::vector<std::string_view> names;
    for (const test::Test& test : tests) {
        names.push_back(test.name);
    }
    std::string timesPath = test::timesFilePath(arguments[0]);
    test::TestTimes lastTimes = test::parseTestTimes(readFile(timesPath));
    std::vector<double> expected = test::expectedTestSeconds(names, lastTimes);

    test::ProgressState state = {.total = tests.size(), .current = ""};
    for (double seconds : expected) {
        state.expectedTotal += seconds;
    }
    test::ConsoleProgress progress;
    std::vector<test::TestTime> thisRun;
    int failed = 0;
    auto runStart = std::chrono::steady_clock::now();

    for (std::size_t index = 0; index < tests.size(); ++index) {
        state.current = tests[index].name;
        state.elapsed = secondsSince(runStart);
        progress.show(state);

        watchdog->watch(std::string(tests[index].name));
        auto testStart = std::chrono::steady_clock::now();
        test::Outcome outcome = test::runTest(tests[index]);
        thisRun.push_back({.name = tests[index].name, .seconds = secondsSince(testStart)});
        state.done++;
        state.expectedDone += expected[index];
        if (!report(tests[index], outcome)) {
            failed++;
        }
    }

    watchdog->watch("finishing the run and exiting");
    state.elapsed = secondsSince(runStart);
    progress.finish(state);
    saveTimes(timesPath, lastTimes, thisRun);

    test::print(std::format("{} tests, {} failed\n", tests.size(), failed));
    if (showTimes) {
        test::print(test::slowestTests(thisRun, 30));
    }
    return failed == 0 ? 0 : 1;
}
