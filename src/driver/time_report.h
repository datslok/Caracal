#pragma once

#include "base/stage_times.h"
#include "diagnostics/options.h"

#include <string>
#include <string_view>

namespace driver {

/*
 * What --set timeReport=true prints on standard error (docs/design/building.md): a table, a line a stage in the order
 * they ran, then the total; with messageFormat=json one JSON object on one line. A program found in the cache says so,
 * its only stage the cache.
 */
std::string timeReport(const base::StageTimes& times, std::string_view shownSource, bool fromCache,
                       diagnostics::MessageFormat format);

} // namespace driver
