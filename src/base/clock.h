#pragma once

#include <chrono>

namespace base {

// A moment, as the clock gives it.
using Time = std::chrono::system_clock::time_point;

// A reading of the stopwatch: it never jumps, unlike the wall clock, so the time between two readings is true.
using Instant = std::chrono::steady_clock::time_point;

// The time, as the compiler sees it: everything that asks goes through one of these, so tests can set the time
// (rule 9: the clock only through one interface).
class Clock {
public:
    virtual ~Clock() = default;
    virtual Time now() const = 0;
    virtual Instant stopwatch() const = 0;
};

// The real clock: the one place the compiler reads the time.
const Clock& systemClock();

} // namespace base
