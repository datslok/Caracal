#pragma once

#include "base/stage_times.h"
#include "diagnostics/collector.h"
#include "pipeline/settings.h"
#include "source/source_files.h"

#include <filesystem>
#include <vector>

namespace pipeline {

/*
 * A .car file into a Windows .exe, through every layer: load, lex, parse, check, lower, codegen. Stops after any
 * phase that found errors, so no program is built from code with mistakes in it. The compiled libraries are linked
 * in as needed (codegen.h); the object and import libraries go in the work folder. The files stay in `files`, so the
 * caller can print the messages' lines. Each phase is timed in `times` (docs/design/building.md), which costs one check
 * a phase when they are off.
 */
bool buildProgram(const std::filesystem::path& sourceFile, const std::filesystem::path& executable,
                  const std::filesystem::path& workFolder, const std::vector<std::filesystem::path>& libraries,
                  const Settings& settings, base::StageTimes& times, source::SourceFiles& files,
                  diagnostics::Collector& collector);

} // namespace pipeline
