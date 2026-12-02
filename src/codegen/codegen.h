#pragma once

#include "codegen/options.h"
#include "diagnostics/collector.h"
#include "lower/lower.h"

#include <filesystem>

namespace codegen {

/*
 * The lowered program into a Windows .exe: LLVM's optimiser and machine code into an object file, an import library
 * for each system library it calls, then lld, inside caracal, links them with no C library (docs/design/
 * building.md). The object and import libraries go in the work folder. False, with a message, when a file can't be
 * written or the link fails.
 */
bool buildExecutable(lower::LoweredProgram& program, const Options& options, const std::filesystem::path& executable,
                     const std::filesystem::path& workFolder, diagnostics::Collector& collector);

} // namespace codegen
