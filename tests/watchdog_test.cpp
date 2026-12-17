#include "test.h"

#include "driver/start_program.h"
#include "process_helpers.h"
#include "watchdog.h"

#include <llvm/Support/Parallel.h>

#include <windows.h>

#include <chrono>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace std::chrono_literals;

// What a watchdog reported, safe to read from the test while the watchdog's thread writes it.
struct Reports {
    std::mutex mutex;
    std::vector<std::string> names;

    test::Watchdog::OnExpired recorder() {
        return [this](std::string_view name) {
            std::lock_guard lock(mutex);
            names.emplace_back(name);
        };
    }

    std::vector<std::string> taken() {
        std::lock_guard lock(mutex);
        return names;
    }
};

// Set for the tests.exe that is started to hang.
constexpr const wchar_t* hangVariable = L"CARACAL_TEST_HANG";

} // namespace

// Passes at once, except in the tests.exe the next test starts: there it starts LLVM's thread pool, as linking does,
// then hangs.
TEST(thisOneHangsIfAsked) {
    if (GetEnvironmentVariableW(hangVariable, nullptr, 0) == 0) {
        return;
    }
    llvm::parallelFor(0, 1000, [](std::size_t) {});
    std::this_thread::sleep_for(1h);
}

// The thread pool once kept a hung tests.exe from ending: Windows had stopped its threads, and the exit waited for
// them for ever.
TEST(aHungRunThatUsedLlvmEndsAtItsLimit) {
    const NestedRun run = runNestedTests({.folder = "hung_run",
                                          .words = L"--timeout 1 thisOneHangsIfAsked",
                                          .variable = hangVariable,
                                          .timeoutMilliseconds = 5000});
    CHECK(!run.ending.timedOut);
    CHECK_EQUAL(run.ending.exitCode, 1);
    CHECK(run.output.find("TIMED OUT thisOneHangsIfAsked after 1 s") != std::string::npos);
}

TEST_ALONE(aWatchedTaskThatOverrunsIsReportedOnce) {
    Reports reports;
    test::Watchdog watchdog(50ms, reports.recorder());
    watchdog.watch("slow");
    std::this_thread::sleep_for(300ms);
    CHECK_EQUAL(reports.taken(), (std::vector<std::string>{"slow"}));
}

TEST_ALONE(aTaskThatFinishesInTimeIsNotReported) {
    Reports reports;
    test::Watchdog watchdog(100ms, reports.recorder());
    watchdog.watch("quick");
    watchdog.rest();
    std::this_thread::sleep_for(250ms);
    CHECK(reports.taken().empty());
}

// Each test gets its whole limit: watching the next one restarts the clock.
TEST_ALONE(watchingAgainRestartsTheClock) {
    Reports reports;
    test::Watchdog watchdog(200ms, reports.recorder());
    watchdog.watch("first");
    std::this_thread::sleep_for(120ms);
    watchdog.watch("second");
    std::this_thread::sleep_for(120ms);
    CHECK(reports.taken().empty());
    std::this_thread::sleep_for(250ms);
    CHECK_EQUAL(reports.taken(), (std::vector<std::string>{"second"}));
}

TEST_ALONE(aWatchdogThatIsDestroyedStopsQuietly) {
    Reports reports;
    {
        test::Watchdog watchdog(50ms, reports.recorder());
        watchdog.watch("never due");
    }
    std::this_thread::sleep_for(100ms);
    CHECK(reports.taken().empty());
}
