#pragma once

#include "base/clock.h"

#include <chrono>
#include <string>
#include <string_view>
#include <vector>

namespace base {

// One stage of a build and the time spent in it, added up over every time it ran.
struct StageTime {
    std::string name;
    std::chrono::nanoseconds duration{0};
};

/*
 * How long each stage of a build took, in the order the stages first ran, for --set timeReport=true
 * (docs/design/building.md). Made without a clock it is off, and timing a stage costs one check. The time is read
 * through the clock interface (rule 9), so tests give a clock of their own.
 */
class StageTimes {
public:
    // Off: nothing is timed.
    StageTimes() = default;
    // On, the total counted from now.
    explicit StageTimes(const Clock& clock);

    // Times the stage until it goes out of scope.
    class Scope {
    public:
        Scope(StageTimes& times, std::string_view name);
        ~Scope();
        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;

    private:
        StageTimes& times;
        std::string_view name;
        Instant start;
    };

    Scope time(std::string_view name) {
        return Scope(*this, name);
    }

    bool on() const {
        return clock != nullptr;
    }
    const std::vector<StageTime>& stages() const {
        return stageList;
    }
    // From when these times were made until now.
    std::chrono::nanoseconds total() const;

private:
    void add(std::string_view name, std::chrono::nanoseconds duration);

    const Clock* clock = nullptr;
    Instant started;
    std::vector<StageTime> stageList;
};

} // namespace base
