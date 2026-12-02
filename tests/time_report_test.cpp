#include "test.h"

#include "hand_clock.h"

#include "base/stage_times.h"
#include "driver/time_report.h"

#include <chrono>
#include <string>

// The table --set timeReport=true prints, and its JSON form (docs/design/building.md), from times the test sets.
namespace {

using namespace std::chrono_literals;

void spend(base::StageTimes& times, HandClock& clock, const char* stage, std::chrono::microseconds duration) {
    const auto scope = times.time(stage);
    clock.reading += duration;
}

} // namespace

TEST(theTimeReportIsATableOfStagesThenTheTotal) {
    HandClock clock;
    base::StageTimes times(clock);
    spend(times, clock, "reading", 120us);
    spend(times, clock, "LLVM", 35'250us);
    clock.reading += 1ms;
    CHECK_EQUAL(
        driver::timeReport(times, "fib.car", false, diagnostics::MessageFormat::human),
        std::string(
            "compile time of fib.car:\n" "     0.12 ms  reading\n" "    35.25 ms  LLVM\n" "    36.37 ms  total\n"));
}

TEST(theTimeReportSaysWhenTheProgramCameFromTheCache) {
    HandClock clock;
    base::StageTimes times(clock);
    spend(times, clock, "cache", 1'500us);
    CHECK_EQUAL(
        driver::timeReport(times, "fib.car", true, diagnostics::MessageFormat::human),
        std::string(
            "compile time of fib.car: none, it came from the cache\n" "     1.50 ms  cache\n" "     1.50 ms  total\n"));
}

TEST(theTimeReportsShortFormIsTheTable) {
    HandClock clock;
    base::StageTimes times(clock);
    spend(times, clock, "lexing", 20us);
    CHECK_EQUAL(driver::timeReport(times, "fib.car", false, diagnostics::MessageFormat::oneLine),
                std::string("compile time of fib.car:\n" "     0.02 ms  lexing\n" "     0.02 ms  total\n"));
}

TEST(theTimeReportsJsonIsOneObjectOnOneLine) {
    HandClock clock;
    base::StageTimes times(clock);
    spend(times, clock, "lexing", 20us);
    spend(times, clock, "linking", 12'345us);
    CHECK_EQUAL(
        driver::timeReport(times, "a \"b\".car", false, diagnostics::MessageFormat::json),
        std::string(
            R"({"type":"compileTime","source":"a \"b\".car","fromCache":false,)" R"("stages":[{"stage":"lexing","milliseconds":0.020},)" R"({"stage":"linking","milliseconds":12.345}],"totalMilliseconds":12.365})" "\n"));
}
