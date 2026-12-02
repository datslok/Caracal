#pragma once

#include "base/stage_times.h"
#include "diagnostics/options.h"

#include <chrono>
#include <string>
#include <string_view>
#include <vector>

namespace driver {

/*
 * What --set timeReport=true prints on standard error (docs/design/building.md): a table, a line a stage in the order
 * they ran, then the total; with messageFormat=json one JSON object on one line. A program found in the cache says so,
 * its only stage the cache.
 */
// The table's lines alone, a stage a line and the total, for the report and for tests/compile_speed.cpp.
std::string timeTable(const std::vector<base::StageTime>& stages, std::chrono::nanoseconds total);

std::string timeReport(const base::StageTimes& times, std::string_view shownSource, bool fromCache,
                       diagnostics::MessageFormat format);

} // namespace driver
