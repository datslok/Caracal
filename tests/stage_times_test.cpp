#include "test.h"

#include "hand_clock.h"

#include "base/stage_times.h"

#include <chrono>

// The stage timer behind --set timeReport=true (docs/design/building.md), on a stopwatch the test moves.
using namespace std::chrono_literals;

TEST(eachStageGetsItsTimeInTheOrderItRan) {
    HandClock clock;
    base::StageTimes times(clock);
    {
        const auto lexing = times.time("lexing");
        clock.reading += 3ms;
    }
    {
        const auto parsing = times.time("parsing");
        clock.reading += 5ms;
    }
    REQUIRE_EQUAL(times.stages().size(), 2);
    CHECK_EQUAL(times.stages()[0].name, "lexing");
    CHECK_EQUAL(times.stages()[0].duration.count(), std::chrono::nanoseconds(3ms).count());
    CHECK_EQUAL(times.stages()[1].name, "parsing");
    CHECK_EQUAL(times.stages()[1].duration.count(), std::chrono::nanoseconds(5ms).count());
}

TEST(aStageRunAgainAddsToItsFirstLine) {
    HandClock clock;
    base::StageTimes times(clock);
    {
        const auto looking = times.time("cache");
        clock.reading += 2ms;
    }
    {
        const auto lexing = times.time("lexing");
        clock.reading += 1ms;
    }
    {
        const auto storing = times.time("cache");
        clock.reading += 4ms;
    }
    REQUIRE_EQUAL(times.stages().size(), 2);
    CHECK_EQUAL(times.stages()[0].name, "cache");
    CHECK_EQUAL(times.stages()[0].duration.count(), std::chrono::nanoseconds(6ms).count());
}

TEST(theTotalCountsFromWhenTheTimesWereMade) {
    HandClock clock;
    clock.reading += 10ms;
    base::StageTimes times(clock);
    clock.reading += 7ms;
    CHECK_EQUAL(times.total().count(), std::chrono::nanoseconds(7ms).count());
}

TEST(timesMadeWithoutAClockTimeNothing) {
    base::StageTimes times;
    {
        const auto lexing = times.time("lexing");
    }
    CHECK(!times.on());
    CHECK_EQUAL(times.stages().size(), 0);
    CHECK_EQUAL(times.total().count(), 0);
}
