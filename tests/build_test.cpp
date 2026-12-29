#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"

#include "lower/lower.h"
#include "pipeline/build.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>

#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>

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
    pipeline::Settings plain;
    plain.codegen.optimize = 0;
    CHECK(programBytes("optimizeChanges", "print(42)\n", plain) ==
          programBytes("optimizeChanges", "print(42)\n", plain));
    CHECK(programBytes("optimizeChanges", "print(42)\n", plain) != programBytes("optimizeChanges", "print(42)\n", {}));
}

// The processor setting reaches LLVM: rounding down a decimal is SSE4.1's roundsd on x86-64-v2, AVX's vroundsd on
// x86-64-v3, so the machine code differs (docs/design/building.md).
TEST(theProcessorSettingReachesLLVM) {
    const std::string source = "a := 7.5\nb := 2.0\nif a // b == 3.0 then\n    print(1)\n";
    // Unoptimised, as -O2 works the sum out while compiling and leaves no instruction to differ.
    pipeline::Settings settings;
    settings.codegen.optimize = 0;
    settings.codegen.processor = codegen::Processor::x86_64_v3;
    const Built newer = buildWith("processorNewer", source, settings);
    REQUIRE_EQUAL(newer.messages, Lines{});
    pipeline::Settings older = settings;
    older.codegen.processor = codegen::Processor::x86_64_v2;
    CHECK(programBytes("processorBytes", source, older) != programBytes("processorBytes", source, settings));
    CHECK_EQUAL(runProgram(newer.executable).output, "1\n");
}

// The runtime's C++ comes in only as far as the program calls it, internal, and without clang's processor level, so
// the program's own setting applies to it too (docs/architecture/runtime.md).
TEST(theRuntimeMergesOnlyWhatIsCalled) {
    const std::unique_ptr<FrontEnd> front = runFrontEnd("a := 7.5\nb := 2.0\nif a % b == 1.5 then\n    print(1)\n");
    REQUIRE_EQUAL(front->collector.sorted().size(), std::size_t{0});
    llvm::LLVMContext context;
    const lower::LoweredProgram lowered =
        lower::lowerProgram(front->program, front->files, front->names, lower::Options{}, context);
    const llvm::Function* remainder = lowered.module->getFunction("caracalRemainder");
    REQUIRE(remainder != nullptr);
    CHECK(!remainder->isDeclaration());
    CHECK(remainder->hasInternalLinkage());
    CHECK(!remainder->hasFnAttribute("target-cpu"));
    CHECK(!remainder->hasFnAttribute("target-features"));
    CHECK(lowered.module->getFunction("caracalFloorDivide") == nullptr);
}

// A warning leaves the program to build and run: `1.0 / 0.0` is inf, as by a variable (docs/design/numbers.md).
TEST(aWarningStillBuildsTheProgram) {
    const Built built = build("warningBuilds", "best := 1.0 / 0.0\nprint(best)\n");
    CHECK(built.succeeded);
    CHECK_EQUAL(built.messages, Lines{"decimal-division-by-zero: dividing by a written 0.0 gives inf"});
    CHECK_EQUAL(runProgram(built.executable).output, "inf\n");
}

// The same source gives the same program, byte for byte (rule 9), even built at different times. lld takes the
// time from SOURCE_DATE_EPOCH unless /Brepro says otherwise, so two values stand in for two moments without a clock.
// One folder for both: the program names its source by its path for the call stack (docs/design/errors.md). Its
// copies, one machine function each, come in the order the calls made them.
TEST(twoBuildsAreIdentical) {
    const std::string source = R"(double(x) := 2 * x
quadruple(y) := double(double(y))
print(quadruple(3))
print(double(2.5))
print(quadruple(1.5))
)";
    _putenv_s("SOURCE_DATE_EPOCH", "1000000000");
    const Built first = build("identical", source);
    const std::string firstBytes = bytesOf(first.executable);
    _putenv_s("SOURCE_DATE_EPOCH", "2000000000");
    const Built second = build("identical", source);
    _putenv_s("SOURCE_DATE_EPOCH", "");
    REQUIRE_EQUAL(first.messages, Lines{});
    REQUIRE_EQUAL(second.messages, Lines{});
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
    base::StageTimes untimed;
    CHECK(!pipeline::buildProgram(folder / "absent.car", folder / "absent.exe", folder, testLibraries(),
                                  pipeline::Settings{}, untimed, files, collector));
    CHECK_EQUAL(collector.errorCount(), 1);
}

TEST(aWorkFolderThatIsMissingIsAMessage) {
    const std::filesystem::path folder = freshFolder("missingWorkFolder");
    std::ofstream(folder / "program.car", std::ios::binary) << "print(1)\n";
    source::SourceFiles files;
    diagnostics::Collector collector;
    base::StageTimes untimed;
    CHECK(!pipeline::buildProgram(folder / "program.car", folder / "program.exe", folder / "absent", testLibraries(),
                                  pipeline::Settings{}, untimed, files, collector));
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
    base::StageTimes untimed;
    CHECK(!pipeline::buildProgram(folder / "program.car", folder / "blocked.exe", folder, testLibraries(),
                                  pipeline::Settings{}, untimed, files, collector));
    const std::vector<diagnostics::Diagnostic> messages = collector.sorted();
    REQUIRE_EQUAL(messages.size(), 1);
    CHECK(messages[0].kind == diagnostics::Kind::linkFailed);
    CHECK(messages[0].message.starts_with("linking `"));
}
