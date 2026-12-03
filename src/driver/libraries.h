#pragma once

#include "driver/program_cache.h"

#include <filesystem>
#include <string>
#include <vector>

namespace driver {

// What shapes anything this compiler makes: Caracal's and LLVM's versions and the running compiler's file, by its
// size and time, so a rebuilt caracal never reuses what an older one made.
std::string compilerShaping();

// The compiled libraries a build hands to lld, written into the cache the first time this compiler needs them
// (docs/design/building.md): so far the runtime's machine code.
std::vector<std::filesystem::path> compiledLibraries(ProgramCache& cache);

} // namespace driver
