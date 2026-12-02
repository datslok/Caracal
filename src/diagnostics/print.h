#pragma once

#include "diagnostics/collector.h"
#include "diagnostics/options.h"
#include "diagnostics/places.h"

#include <string>
#include <vector>

namespace diagnostics {

/*
 * A run's messages as text, in the chosen form, already sorted (Collector::sorted, so the order never changes,
 * rule 9). Past the limit's errors the rest are counted, not shown. Colour is decided by the caller, who knows
 * where the text goes. The cost grows with the messages shown, never with the program.
 */
std::string printMessages(const std::vector<Diagnostic>& sorted, const Places& places, const Options& options,
                          bool colored);

} // namespace diagnostics
