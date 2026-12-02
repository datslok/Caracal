#pragma once

#include "base/clock.h"

// A clock the test sets by hand, so time passes only when the test says (rule 9): "six days later" takes no time, and
// a stage takes exactly as long as the test makes it.
class HandClock : public base::Clock {
public:
    // Starts at the real time, as the files the cache sees carry real times.
    base::Time time = base::systemClock().now();
    base::Instant reading;

    base::Time now() const override {
        return time;
    }
    base::Instant stopwatch() const override {
        return reading;
    }
};
