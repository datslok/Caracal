#include "base/stage_times.h"

#include <algorithm>

namespace base {

StageTimes::StageTimes(const Clock& clock) : clock(&clock), started(clock.stopwatch()) {}

StageTimes::Scope::Scope(StageTimes& times, std::string_view name) : times(times), name(name) {
    if (times.on()) {
        start = times.clock->stopwatch();
    }
}

StageTimes::Scope::~Scope() {
    if (times.on()) {
        times.add(name, times.clock->stopwatch() - start);
    }
}

std::chrono::nanoseconds StageTimes::total() const {
    if (!on()) {
        return std::chrono::nanoseconds{0};
    }
    return clock->stopwatch() - started;
}

// A stage run again (the cache looked in, then written to) adds to its first line, so each stage has one.
void StageTimes::add(std::string_view name, std::chrono::nanoseconds duration) {
    const auto found = std::ranges::find(stageList, name, &StageTime::name);
    if (found != stageList.end()) {
        found->duration += duration;
        return;
    }
    stageList.push_back({.name = std::string(name), .duration = duration});
}

} // namespace base
