#include "test.h"

#include "compile_helpers.h"
#include "process_helpers.h"

#include "pipeline/build.h"

#include <llvm/Support/ManagedStatic.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace {

// Stops LLVM's thread pool, which lld links with, as tests.exe exits and before LLVM's library is unloaded: on
// Windows its threads are gone by then, and waiting for them hangs the exit (as in caracal's main).
const llvm::llvm_shutdown_obj stopLlvm;

struct Built {
    bool succeeded = false;
    std::filesystem::path executable;
    std::vector<std::string> messages = {};
};

// Writes the source to a fresh folder and builds it there; the test's own file, so nothing comes from the repo.
Built build(const std::string& testName, const std::string& source, int optimize = 2) {
    const std::filesystem::path folder = freshFolder(testName);
    const std::filesystem::path sourcePath = folder / "program.car";
    std::ofstream(sourcePath, std::ios::binary) << source;
    pipeline::Settings settings;
    settings.codegen.optimize = optimize;
    source::SourceFiles files;
    diagnostics::Collector collector;
    Built built = {.executable = folder / "program.exe"};
    built.succeeded = pipeline::buildProgram(sourcePath, built.executable, folder, settings, files, collector);
    for (const diagnostics::Diagnostic& message : collector.sorted()) {
        built.messages.push_back(std::string(diagnostics::stableName(message.kind)) + ": " + message.message);
    }
    return built;
}

std::string bytesOf(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

} // namespace

// The milestone of print-42: a .car file becomes an .exe that prints, with no C library.
TEST(printFortyTwoRuns) {
    const Built built = build("printFortyTwoRuns", "print(42)\n");
    REQUIRE_EQUAL(built.messages, Lines{});
    const ProgramRun run = runProgram(built.executable);
    CHECK(!run.timedOut);
    CHECK_EQUAL(run.output, "42\n");
    CHECK_EQUAL(run.exitCode, 0);
}

TEST(printsRunInOrderAndEdgeNumbersPrint) {
    const Built built = build("printsRunInOrder", "print(7)\nprint(0)\nprint(9223372036854775807)\nprint(10)\n");
    REQUIRE_EQUAL(built.messages, Lines{});
    CHECK_EQUAL(runProgram(built.executable).output, "7\n0\n9223372036854775807\n10\n");
}

TEST(aProgramThatPrintsNothingRuns) {
    const Built built = build("printsNothing", "# nothing to say\n");
    REQUIRE_EQUAL(built.messages, Lines{});
    const ProgramRun run = runProgram(built.executable);
    CHECK_EQUAL(run.output, "");
    CHECK_EQUAL(run.exitCode, 0);
}

TEST(optimizeZeroRunsTheSame) {
    const Built built = build("optimizeZero", "print(42)\nprint(123456789)\n", 0);
    REQUIRE_EQUAL(built.messages, Lines{});
    CHECK_EQUAL(runProgram(built.executable).output, "42\n123456789\n");
}

// The setting reaches LLVM: optimising changes the machine code.
TEST(optimizeChangesTheProgram) {
    const Built plain = build("optimizePlain", "print(42)\n", 0);
    const Built optimised = build("optimizeOptimised", "print(42)\n", 2);
    REQUIRE_EQUAL(plain.messages, Lines{});
    REQUIRE_EQUAL(optimised.messages, Lines{});
    CHECK(bytesOf(plain.executable) != bytesOf(optimised.executable));
}

// The same source gives the same program, byte for byte (rule 9), even built at different times. lld takes the
// time from SOURCE_DATE_EPOCH unless /Brepro says otherwise, so two values stand in for two moments without a clock.
TEST(twoBuildsAreIdentical) {
    _putenv_s("SOURCE_DATE_EPOCH", "1000000000");
    const Built first = build("identicalFirst", "print(42)\n");
    _putenv_s("SOURCE_DATE_EPOCH", "2000000000");
    const Built second = build("identicalSecond", "print(42)\n");
    _putenv_s("SOURCE_DATE_EPOCH", "");
    REQUIRE_EQUAL(first.messages, Lines{});
    REQUIRE_EQUAL(second.messages, Lines{});
    const std::string firstBytes = bytesOf(first.executable);
    CHECK(firstBytes.size() > 0);
    CHECK(firstBytes == bytesOf(second.executable));
}

// Only kernel32 is imported: no C runtime's DLL slipped in.
TEST(theProgramImportsOnlyKernel32) {
    const Built built = build("onlyKernel32", "print(42)\n");
    REQUIRE_EQUAL(built.messages, Lines{});
    const std::string bytes = bytesOf(built.executable);
    CHECK(bytes.contains("kernel32.dll"));
    CHECK(!bytes.contains("msvcrt"));
    CHECK(!bytes.contains("ucrtbase"));
    CHECK(!bytes.contains("api-ms-win-crt"));
}

TEST(codeWithAMistakeBuildsNoProgram) {
    const Built built = build("mistake", "prnt(42)\n");
    CHECK(!built.succeeded);
    CHECK(!std::filesystem::exists(built.executable));
    CHECK_EQUAL(built.messages, (Lines{"unknown-name: `prnt` isn't defined"}));
}

TEST(aMissingSourceFileBuildsNoProgram) {
    const std::filesystem::path folder = freshFolder("missingSource");
    source::SourceFiles files;
    diagnostics::Collector collector;
    CHECK(!pipeline::buildProgram(folder / "absent.car", folder / "absent.exe", folder, pipeline::Settings{}, files,
                                  collector));
    CHECK_EQUAL(collector.errorCount(), 1);
}

TEST(aWorkFolderThatIsMissingIsAMessage) {
    const std::filesystem::path folder = freshFolder("missingWorkFolder");
    std::ofstream(folder / "program.car", std::ios::binary) << "print(1)\n";
    source::SourceFiles files;
    diagnostics::Collector collector;
    CHECK(!pipeline::buildProgram(folder / "program.car", folder / "program.exe", folder / "absent",
                                  pipeline::Settings{}, files, collector));
    const std::vector<diagnostics::Diagnostic> messages = collector.sorted();
    REQUIRE_EQUAL(messages.size(), 1);
    CHECK(messages[0].kind == diagnostics::Kind::cannotWriteFile);
    CHECK(messages[0].message.starts_with("can't write `"));
    CHECK(messages[0].message.contains("absent/program.obj`: "));
}

// A program still running can't be replaced: the link fails with a message, not a crash.
TEST(aLinkThatFailsIsAMessage) {
    const Built built = build("linkFails", "print(1)\n");
    REQUIRE_EQUAL(built.messages, Lines{});
    const std::filesystem::path folder = built.executable.parent_path();
    std::filesystem::create_directories(folder / "blocked.exe");
    source::SourceFiles files;
    diagnostics::Collector collector;
    CHECK(!pipeline::buildProgram(folder / "program.car", folder / "blocked.exe", folder, pipeline::Settings{}, files,
                                  collector));
    const std::vector<diagnostics::Diagnostic> messages = collector.sorted();
    REQUIRE_EQUAL(messages.size(), 1);
    CHECK(messages[0].kind == diagnostics::Kind::linkFailed);
    CHECK(messages[0].message.starts_with("linking `"));
}
