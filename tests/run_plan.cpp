#include "run_plan.h"

#include <algorithm>
#include <cmath>
#include <functional>

namespace test {

namespace {

// A helper takes a moment to start, so each one needs this much work waiting to be worth it.
constexpr double secondsPerHelper = 1.0;

std::size_t helpersFor(const Phase& phase, const std::vector<double>& expectedSeconds, int atOnce) {
    double seconds = 0.0;
    for (const std::size_t position : phase.tests) {
        seconds += expectedSeconds[position];
    }
    const auto worthStarting = static_cast<std::size_t>(std::ceil(seconds / secondsPerHelper));
    return std::clamp(worthStarting, std::size_t{1}, std::min(phase.tests.size(), static_cast<std::size_t>(atOnce)));
}

} // namespace

std::vector<Phase> planRun(const std::vector<Test>& tests, const std::vector<double>& expectedSeconds, int atOnce) {
    Phase together;
    Phase alone;
    for (std::size_t position = 0; position < tests.size(); ++position) {
        (tests[position].alone ? alone : together).tests.push_back(position);
    }
    std::vector<Phase> phases;
    for (Phase& phase : {std::ref(together), std::ref(alone)}) {
        if (phase.tests.empty()) {
            continue;
        }
        // Stable: tests expected to take as long keep the list's order, so the same times give the same plan (rule 9).
        std::ranges::stable_sort(phase.tests, std::greater{},
                                 [&](std::size_t position) { return expectedSeconds[position]; });
        phase.helpers = &phase == &alone ? 1 : helpersFor(phase, expectedSeconds, atOnce);
        phases.push_back(phase);
    }
    return phases;
}

} // namespace test
