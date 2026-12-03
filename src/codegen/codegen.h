#pragma once

#include "base/stage_times.h"
#include "codegen/options.h"
#include "diagnostics/collector.h"
#include "lower/lower.h"

#include <filesystem>

namespace codegen {

/*
 * The lowered program into a Windows .exe: LLVM's optimiser and machine code into an object file, the call-stack
 * table made from it into a second, an import library for each system library it calls, then lld, inside caracal,
 * links them with no C library (docs/design/building.md). They all go in the work folder. False, with a message,
 * when a file can't be written or the link fails. Timed as the stages "LLVM", "stack table" and "linking".
 */
bool buildExecutable(lower::LoweredProgram& program, const Options& options, const std::filesystem::path& executable,
                     const std::filesystem::path& workFolder, base::StageTimes& times,
                     diagnostics::Collector& collector);

} // namespace codegen
