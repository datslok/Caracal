#include "test_result.h"

#include <algorithm>
#include <charconv>
#include <format>

namespace test {

namespace {

// Between the parts of a result sent: no failure holds one, as values are quoted with their escapes shown.
constexpr char separator = '\0';

} // namespace

std::string formatResult(double seconds, const Outcome& outcome) {
    std::string text = std::format("{}", seconds);
    for (const std::string& failure : outcome.failures) {
        text += separator;
        text += failure;
    }
    return text;
}

TestResult parseResult(std::string_view text) {
    TestResult result;
    const std::size_t secondsEnd = std::min(text.find(separator), text.size());
    std::from_chars(text.data(), text.data() + secondsEnd, result.seconds);
    text.remove_prefix(secondsEnd);
    while (!text.empty()) {
        text.remove_prefix(1);
        const std::size_t end = std::min(text.find(separator), text.size());
        result.failures.emplace_back(text.substr(0, end));
        text.remove_prefix(end);
    }
    return result;
}

std::string resultText(const Test& test, const TestResult& result, int timeoutSeconds) {
    if (result.ending == Ending::timedOut) {
        const std::string waiting = result.lastStep.empty() ? "" : "; " + result.lastStep;
        return std::format("TIMED OUT {} after {} s{}\n", test.name, timeoutSeconds, waiting);
    }
    // Its own word: the plant tool counts FAILED as a caught bug, and a crash is no catch (tools/plant.py).
    if (result.ending == Ending::crashed) {
        return std::format("CRASHED {}, exit code 0x{:08X}\n", test.name, result.exitCode);
    }
    if (result.failures.empty()) {
        return "";
    }
    std::string text = std::format("FAILED {}\n", test.name);
    for (const std::string& failure : result.failures) {
        text += std::format("  {}\n", failure);
    }
    return text;
}

} // namespace test
