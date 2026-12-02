#include "test.h"

#include "watchdog.h"

#include <chrono>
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

} // namespace

TEST(aWatchedTaskThatOverrunsIsReportedOnce) {
    Reports reports;
    test::Watchdog watchdog(50ms, reports.recorder());
    watchdog.watch("slow");
    std::this_thread::sleep_for(300ms);
    CHECK_EQUAL(reports.taken(), (std::vector<std::string>{"slow"}));
}

TEST(aTaskThatFinishesInTimeIsNotReported) {
    Reports reports;
    test::Watchdog watchdog(100ms, reports.recorder());
    watchdog.watch("quick");
    watchdog.rest();
    std::this_thread::sleep_for(250ms);
    CHECK(reports.taken().empty());
}

// Each test gets its whole limit: watching the next one restarts the clock.
TEST(watchingAgainRestartsTheClock) {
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

TEST(aWatchdogThatIsDestroyedStopsQuietly) {
    Reports reports;
    {
        test::Watchdog watchdog(50ms, reports.recorder());
        watchdog.watch("never due");
    }
    std::this_thread::sleep_for(100ms);
    CHECK(reports.taken().empty());
}
