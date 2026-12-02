#pragma once

#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>

namespace test {

/*
 * A timeout for tests.exe (CLAUDE.md rule 11: every run has a timeout): a thread that wakes when the thing being
 * watched runs past its limit and calls onExpired with its name, once. tests.exe watches each test in turn, then its
 * own finishing and exit, so a hang anywhere ends the run as a failure instead of lingering. The runner's own clock,
 * as for the progress bar.
 */
class Watchdog {
public:
    using OnExpired = std::function<void(std::string_view name)>;

    Watchdog(std::chrono::milliseconds limit, OnExpired onExpired);
    ~Watchdog();

    Watchdog(const Watchdog&) = delete;
    Watchdog& operator=(const Watchdog&) = delete;

    // Starts the clock for this, replacing whatever was watched.
    void watch(std::string name);

    // Nothing is watched until the next watch().
    void rest();

private:
    void run();

    std::chrono::milliseconds limit;
    OnExpired onExpired;
    std::mutex mutex;
    std::condition_variable changed;
    std::optional<std::chrono::steady_clock::time_point> deadline;
    std::string watched;
    bool stopping = false;
    std::thread thread;
};

} // namespace test
