#pragma once

#include "diagnostics/collector.h"
#include "diagnostics/places.h"

#include <cstddef>
#include <string>

namespace diagnostics {

// The JSON form (docs/design/errors.md): one object a line, with no line end; print.cpp chooses which to write.
std::string jsonMessage(const Diagnostic& message, const Places& places);
std::string jsonSummary(std::size_t errors, std::size_t warnings, std::size_t errorsShown);

} // namespace diagnostics
