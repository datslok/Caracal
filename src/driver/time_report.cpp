#include "driver/time_report.h"

#include "diagnostics/json.h"

#include <format>

namespace driver {

namespace {

double milliseconds(std::chrono::nanoseconds duration) {
    return std::chrono::duration<double, std::milli>(duration).count();
}

std::string tableLine(std::chrono::nanoseconds duration, std::string_view name) {
    return std::format("{:9.2f} ms  {}\n", milliseconds(duration), name);
}

std::string table(const base::StageTimes& times, std::string_view shownSource, bool fromCache) {
    return std::format("compile time of {}:{}\n", shownSource, fromCache ? " none, it came from the cache" : "") +
           timeTable(times.stages(), times.total());
}

std::string json(const base::StageTimes& times, std::string_view shownSource, bool fromCache) {
    std::string stages;
    for (const base::StageTime& stage : times.stages()) {
        stages += std::format(R"({}{{"stage":{},"milliseconds":{:.3f}}})", stages.empty() ? "" : ",",
                              diagnostics::jsonQuoted(stage.name), milliseconds(stage.duration));
    }
    return std::format(
               R"({{"type":"compileTime","source":{},"fromCache":{},"stages":[{}],"totalMilliseconds":{:.3f}}})",
               diagnostics::jsonQuoted(shownSource), fromCache, stages, milliseconds(times.total())) +
           "\n";
}

} // namespace

std::string timeTable(const std::vector<base::StageTime>& stages, std::chrono::nanoseconds total) {
    std::string text;
    for (const base::StageTime& stage : stages) {
        text += tableLine(stage.duration, stage.name);
    }
    return text + tableLine(total, "total");
}

std::string timeReport(const base::StageTimes& times, std::string_view shownSource, bool fromCache,
                       diagnostics::MessageFormat format) {
    if (format == diagnostics::MessageFormat::json) {
        return json(times, shownSource, fromCache);
    }
    return table(times, shownSource, fromCache);
}

} // namespace driver
