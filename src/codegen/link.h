#pragma once

#include "diagnostics/collector.h"

#include <filesystem>
#include <string_view>
#include <vector>

namespace codegen {

/*
 * Objects and import libraries into an .exe, by lld inside caracal: about 10 ms a link where starting lld-link.exe
 * costs 70 (docs/research/BACKEND_WINDOWS.md). The one place lld is called, so going back to the program is one
 * change. No C library, and /Brepro so the same program gives the same bytes (rule 9). False, with a message, when
 * the link fails.
 */
struct LinkJob {
    std::vector<std::filesystem::path> inputs;
    std::filesystem::path executable;
    std::string_view entry;
    // Written into the program's header as its stack's reserve (docs/design/building.md).
    int stackMegabytes;
};

bool link(const LinkJob& job, diagnostics::Collector& collector);

} // namespace codegen
