#include "test.h"

#include "helpers.h"
#include "progress.h"
#include "run_plan.h"
#include "test_result.h"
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

Registrar::Registrar(const Test& test) {
    allTests().push_back(test);
}

std::vector<SetUpFunction>& allSetUps() {
    static std::vector<SetUpFunction> setUps;
    return setUps;
}

SetUp::SetUp(SetUpFunction function) {
    allSetUps().push_back(function);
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

// Every test in the same order every run, and in every helper (rule 9): files register in no fixed order, so sorted by
// file and line.
std::vector<test::Test> sortedTests() {
    std::vector<test::Test> tests = test::allTests();
    std::ranges::sort(tests, {}, [](const test::Test& test) { return std::pair(test.file, test.line); });
    return tests;
}

// The tests asked for, as numbers in the sorted list.
std::vector<std::size_t> selectTests(const std::vector<test::Test>& tests,
                                     const std::vector<std::string_view>& wanted) {
    std::vector<std::size_t> selected;
    for (std::size_t number = 0; number < tests.size(); ++number) {
        if (test::isWanted(tests[number], wanted)) {
            selected.push_back(number);
        }
    }
    return selected;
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

// What the command line may set; the rest of its words pick tests.
struct Options {
    int timeoutSeconds = 10; // A test that runs past this is a hang (CLAUDE.md rule 11); routine tests take seconds.
    int atOnce = test::defaultAtOnce;
    bool showTimes = false;
    // Off for a tests.exe a test starts: the run around it shows its own progress, on the same window.
    bool drawsBar = true;
};

// Takes a flag and the number after it out of the words, the option left as it is when the flag isn't there. False
// when the number is missing or isn't one.
bool takeNumber(std::vector<std::string_view>& words, std::string_view flag, int& option) {
    const auto found = std::ranges::find(words, flag);
    if (found == words.end()) {
        return true;
    }
    int number = 0;
    const bool hasValue = found + 1 != words.end();
    const std::string_view value = hasValue ? *(found + 1) : std::string_view();
    auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), number);
    words.erase(found, hasValue ? found + 2 : found + 1);
    if (!hasValue || error != std::errc{} || end != value.data() + value.size() || number <= 0) {
        test::print(std::format("{} takes a whole number, more than 0.\n", flag));
        return false;
    }
    option = number;
    return true;
}

// Each helper ends its own hung test; this is for the run itself, should a helper never answer.
constexpr int secondsPastATestsLimit = 5;

void endHungRun(std::string_view last) {
    std::fputs(std::format("\nTIMED OUT the run, after: {}\n", last).c_str(), stdout);
    std::fflush(stdout);
    TerminateProcess(GetCurrentProcess(), 1);
}

// The test runner's own clock: timing tests is not the compiler, so rule 9's clock interface does not apply here.
double secondsSince(std::chrono::steady_clock::time_point start) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

int runTests(const Options& options, const std::vector<std::string_view>& wanted, const std::string& timesPath) {
    const std::vector<test::Test> allTests = sortedTests();
    const std::vector<std::size_t> selected = selectTests(allTests, wanted);
    // A filter that matches nothing is a typo, not a pass.
    if (selected.empty()) {
        test::print("No test matches.\n");
        return 1;
    }
    std::vector<test::Test> tests;
    std::vector<std::string_view> names;
    for (const std::size_t number : selected) {
        tests.push_back(allTests[number]);
        names.push_back(allTests[number].name);
    }
    const test::TestTimes lastTimes = test::parseTestTimes(readFile(timesPath));
    const std::vector<double> expected = test::expectedTestSeconds(names, lastTimes);

    test::ProgressState state = {.total = tests.size(), .current = ""};
    for (const double seconds : expected) {
        state.expectedTotal += seconds;
    }
    // The progress window shows the bar when its starter runs this, else the window this runs in.
    const bool tells = options.drawsBar && test::startedByStarter();
    test::ConsoleProgress progress(options.drawsBar && !tells);
    const auto tellWindow = [&] {
        if (tells) {
            test::print(test::progressMessage(state) + "\n");
            std::fflush(stdout);
        }
    };
    const auto runStart = std::chrono::steady_clock::now();
    for (const test::SetUpFunction setUp : test::allSetUps()) {
        setUp();
    }
    // Never destroyed, so it still watches while the program exits, past main's end.
    auto* watchdog = new test::Watchdog(std::chrono::seconds(options.timeoutSeconds + secondsPastATestsLimit),
                                        [](std::string_view last) { endHungRun(last); });
    const test::HelperRun run = {
        .allTests = allTests,
        .wanted = selected,
        .timeoutSeconds = options.timeoutSeconds,
        .onStart =
            [&](std::size_t position) {
                watchdog->watch(std::format("{} started", names[position]));
                state.current = names[position];
                state.elapsed = secondsSince(runStart);
                progress.show(state);
                tellWindow();
            },
        .onEnd =
            [&](std::size_t position, const test::TestResult& result) {
                watchdog->watch(std::format("{} ended", names[position]));
                state.done++;
                state.failed += result.passed() ? 0 : 1;
                state.expectedDone += expected[position];
                tellWindow();
            },
    };
    const std::vector<test::TestResult> results =
        test::runWithHelpers(run, test::planRun(tests, expected, options.atOnce));

    watchdog->watch("the last test, finishing the run and exiting");
    state.elapsed = secondsSince(runStart);
    progress.finish(state);
    // In the tests' order, whichever ended first (rule 9).
    std::vector<test::TestTime> thisRun;
    int failed = 0;
    for (std::size_t position = 0; position < tests.size(); ++position) {
        const test::TestResult& result = results[position];
        test::print(test::resultText(tests[position], result, options.timeoutSeconds));
        if (!result.passed()) {
            failed++;
        }
        if (result.ending == test::Ending::finished) {
            thisRun.push_back({.name = names[position], .seconds = result.seconds});
        }
    }
    saveTimes(timesPath, lastTimes, thisRun);
    test::print(std::format("{} tests, {} failed\n", tests.size(), failed));
    if (options.showTimes) {
        test::print(test::slowestTests(thisRun, 30));
    }
    return failed == 0 ? 0 : 1;
}

} // namespace

// tests.exe [--times] [--timeout seconds] [--at-once count] [--no-bar] [name...]: runs every test, or those whose names
// contain one of the given parts, with the progress bar on the window. --times lists the slowest tests after; --timeout
// is how long one test may take; --at-once how many run beside each other; --no-bar draws no bar, for a run a test
// starts. Any other `--` word is refused. Exit code 1 on a failure, a crash or a hang.
int main(int argumentCount, char** arguments) {
    std::vector<std::string_view> words(arguments + 1, arguments + argumentCount);
    try {
        if (!words.empty() && words[0] == test::helperFlag) {
            words.erase(words.begin());
            return test::runAsHelper(sortedTests(), words);
        }
        Options options;
        options.showTimes = std::erase(words, "--times") > 0;
        options.drawsBar = std::erase(words, "--no-bar") == 0;
        if (!takeNumber(words, "--timeout", options.timeoutSeconds) ||
            !takeNumber(words, "--at-once", options.atOnce)) {
            return 1;
        }
        // A misspelt option would otherwise pick tests by its name, matching none.
        for (const std::string_view word : words) {
            if (word.starts_with("--")) {
                test::print(std::format("`{}` isn't an option of tests.exe\n", word));
                return 1;
            }
        }
        return runTests(options, words, test::timesFilePath(arguments[0]));
    } catch (const std::exception& error) {
        test::print(std::format("The tests couldn't run: {}\n", error.what()));
        return 1;
    }
}
