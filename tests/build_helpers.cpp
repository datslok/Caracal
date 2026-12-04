#include "build_helpers.h"

#include "test.h"

#include "base/clock.h"
#include "driver/libraries.h"
#include "driver/program_cache.h"
#include "pipeline/build.h"

#include <llvm/Support/ManagedStatic.h>

#include <fstream>

namespace {

// Stops LLVM's thread pool, which lld links with, as tests.exe exits and before LLVM's library is unloaded: on
// Windows its threads are gone by then, and waiting for them hangs the exit (as in caracal's main).
const llvm::llvm_shutdown_obj stopLlvm;

} // namespace

std::string withoutFolder(std::string text, const std::filesystem::path& source) {
    const std::string folder = source.parent_path().generic_string() + "/";
    for (std::size_t at = text.find(folder); at != std::string::npos; at = text.find(folder)) {
        text.erase(at, folder.size());
    }
    return text;
}

const std::vector<std::filesystem::path>& testLibraries() {
    static const std::vector<std::filesystem::path> libraries = [] {
        driver::ProgramCache cache(freshFolder("libraries"), base::systemClock());
        return driver::compiledLibraries(cache);
    }();
    return libraries;
}

Built build(const std::string& testName, const std::string& source, int optimize) {
    pipeline::Settings settings;
    settings.codegen.optimize = optimize;
    return buildWith(testName, source, settings);
}

Built buildWith(const std::string& testName, const std::string& source, const pipeline::Settings& settings) {
    const std::filesystem::path folder = freshFolder(testName);
    Built built = {.source = folder / "program.car", .executable = folder / "program.exe"};
    std::ofstream(built.source, std::ios::binary) << source;
    source::SourceFiles files;
    diagnostics::Collector collector;
    base::StageTimes untimed;
    built.succeeded = pipeline::buildProgram(built.source, built.executable, folder, testLibraries(), settings, untimed,
                                             files, collector);
    for (const diagnostics::Diagnostic& message : collector.sorted()) {
        built.messages.push_back(std::string(diagnostics::stableName(message.kind)) + ": " + message.message);
    }
    return built;
}

ProgramRun buildAndRun(const std::string& testName, const std::string& source,
                       const std::vector<std::string>& expectedMessages) {
    const Built plain = build(testName + "Plain", source, 0);
    const Built optimised = build(testName, source, 2);
    CHECK_EQUAL(plain.messages, expectedMessages);
    CHECK_EQUAL(optimised.messages, expectedMessages);
    if (!plain.succeeded || !optimised.succeeded) {
        return {.output = "(not built)"};
    }
    ProgramRun plainRun = runProgram(plain.executable);
    ProgramRun run = runProgram(optimised.executable);
    CHECK(!run.timedOut);
    CHECK_EQUAL(plainRun.output, run.output);
    // The errors name the source file by its path, in each build's own folder: shown as program.car alone.
    plainRun.errors = withoutFolder(plainRun.errors, plain.source);
    run.errors = withoutFolder(run.errors, optimised.source);
    CHECK_EQUAL(plainRun.errors, run.errors);
    CHECK_EQUAL(plainRun.exitCode, run.exitCode);
    return run;
}

std::string runtimeError(const std::string& message, int line, int column) {
    return "error at run time: " + message + "\n --> program.car:" + std::to_string(line) + ":" +
           std::to_string(column) + "\n";
}
