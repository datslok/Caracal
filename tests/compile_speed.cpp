// How long compiling takes, stage by stage (docs/design/building.md): not a test, run by hand on a release build,
// build/release/compile_speed.exe, at each phase's end, its numbers written in docs/BUILDLOG.md. It
// builds every program in examples/ several times and prints each stage's best run, Rust's and Go's way of taming
// the noise of wall time (docs/research/COMPILE_TIME.md).

#include "base/clock.h"
#include "base/stage_times.h"
#include "diagnostics/collector.h"
#include "driver/libraries.h"
#include "driver/program_cache.h"
#include "driver/time_report.h"
#include "pipeline/build.h"
#include "pipeline/settings.h"
#include "process_helpers.h"
#include "source/source_files.h"

#include <llvm/Support/ManagedStatic.h>

#include <algorithm>
#include <filesystem>
#include <format>
#include <iostream>
#include <vector>

namespace {

constexpr int runs = 10;

// Stops LLVM's thread pool, which lld links with, before exit, as caracal's main does.
const llvm::llvm_shutdown_obj stopLlvm;

struct BestRun {
    std::vector<base::StageTime> stages;
    std::chrono::nanoseconds total = std::chrono::nanoseconds::max();
};

// Keeps each stage's fastest time, and the fastest total, over the runs so far.
void keepBest(BestRun& best, const base::StageTimes& times) {
    for (const base::StageTime& stage : times.stages()) {
        const auto found = std::ranges::find(best.stages, stage.name, &base::StageTime::name);
        if (found == best.stages.end()) {
            best.stages.push_back(stage);
        } else {
            found->duration = std::min(found->duration, stage.duration);
        }
    }
    best.total = std::min(best.total, times.total());
}

// False, with the messages printed, when the example doesn't build.
bool measure(const std::filesystem::path& example, const std::filesystem::path& folder,
             const std::vector<std::filesystem::path>& libraries) {
    const pipeline::Settings settings;
    BestRun best;
    for (int run = 0; run < runs; ++run) {
        source::SourceFiles files;
        diagnostics::Collector collector;
        base::StageTimes times(base::systemClock());
        const std::filesystem::path program = folder / example.filename().replace_extension(".exe");
        if (!pipeline::buildProgram(example, program, folder, libraries, settings, times, files, collector)) {
            std::cout << example.generic_string() << " doesn't build\n";
            return false;
        }
        keepBest(best, times);
    }
    std::cout << std::format("examples/{}, best of {} builds at -O{}:\n", example.filename().string(), runs,
                             settings.codegen.optimize)
              << driver::timeTable(best.stages, best.total) << "\n";
    return true;
}

} // namespace

int main() {
    const std::vector<std::filesystem::path> examples = sortedFiles(repoFolder() / "examples", ".car");
    const std::filesystem::path folder = freshFolder("compile_speed");
    // Written before timing, as a user's cache holds it after their first build.
    driver::ProgramCache cache(folder / "cache", base::systemClock());
    const std::vector<std::filesystem::path> libraries = driver::compiledLibraries(cache);
    bool allBuilt = true;
    for (const std::filesystem::path& example : examples) {
        allBuilt = measure(example, folder, libraries) && allBuilt;
    }
    return allBuilt ? 0 : 1;
}
