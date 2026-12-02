#pragma once

#include "diagnostics/collector.h"
#include "pipeline/settings.h"
#include "source/source_files.h"

#include <filesystem>

namespace pipeline {

/*
 * A .car file into a Windows .exe, through every layer: load, lex, parse, check, lower, codegen. Stops after any
 * phase that found errors, so no program is built from code with mistakes in it. The object and import libraries
 * go in the work folder. The files stay in `files`, so the caller can print the messages' lines.
 */
bool buildProgram(const std::filesystem::path& sourceFile, const std::filesystem::path& executable,
                  const std::filesystem::path& workFolder, const Settings& settings, source::SourceFiles& files,
                  diagnostics::Collector& collector);

} // namespace pipeline
