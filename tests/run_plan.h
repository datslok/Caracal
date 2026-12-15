#pragma once

#include "test.h"

#include <cstddef>
#include <vector>

namespace test {

// How many tests run at once, each in a helper: a copy of tests.exe. More than 8 gains little and takes the processor
// from what else is open (the user's choice, Dec 15 2026; docs/research/PARALLEL_TESTS.md).
constexpr int defaultAtOnce = 8;

// Tests that may run beside each other, as positions in the list planned, in the order they start.
struct Phase {
    std::vector<std::size_t> tests;
    std::size_t helpers = 1;
};

// The run's phases, one after another: first the tests that can share the machine, slowest first so no long one is
// left for the end, then those that need it alone, one at a time.
std::vector<Phase> planRun(const std::vector<Test>& tests, const std::vector<double>& expectedSeconds, int atOnce);

} // namespace test
