#include "base/clock.h"

namespace base {

namespace {

class SystemClock : public Clock {
public:
    Time now() const override {
        return std::chrono::system_clock::now();
    }

    Instant stopwatch() const override {
        return std::chrono::steady_clock::now();
    }
};

} // namespace

const Clock& systemClock() {
    static const SystemClock clock;
    return clock;
}

} // namespace base
