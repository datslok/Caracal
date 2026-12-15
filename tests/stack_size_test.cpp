#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"

#include "lower/runtime.h"
#include "pipeline/settings.h"

#include <llvm/Object/COFF.h>
#include <llvm/Support/MemoryBuffer.h>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>

// A program's stack is 8 MB on every system, the stackMegabytes setting (docs/design/building.md); on Windows it is
// the reserve the linker writes into the program's header.

namespace {

constexpr std::uint64_t megabyte = 1024 * 1024;

std::uint64_t stackReserve(const std::filesystem::path& executable) {
    std::unique_ptr<llvm::MemoryBuffer> file = llvm::cantFail(llvm::errorOrToExpected(
        llvm::MemoryBuffer::getFile(executable.string(), /*IsText=*/false, /*RequiresNullTerminator=*/false)));
    std::unique_ptr<llvm::object::COFFObjectFile> program =
        llvm::cantFail(llvm::object::COFFObjectFile::create(file->getMemBufferRef()));
    return program->getPE32PlusHeader()->SizeOfStackReserve;
}

// n - f(n - 1) keeps every call on the stack: LLVM folds a recursion into a loop only through an operation it may
// reorder, as + and *, never -.
const std::string deepRecursion =
    "f(n: i64) -> i64 :=\n" "    if n == 0 then return 0\n" "    return n - f(n - 1)\n" "print(f(60000))\n";

} // namespace

TEST(aProgramsStackIsEightMegabytes) {
    const Built built = build("stackDefault", "print(1)\n");
    REQUIRE_EQUAL(built.messages, Lines{});
    CHECK_EQUAL(stackReserve(built.executable), 8 * megabyte);
}

TEST(theStackSettingSetsTheReserve) {
    pipeline::Settings settings;
    settings.codegen.stackMegabytes = 16;
    const Built built = buildWith("stackSixteen", "print(1)\n", settings);
    REQUIRE_EQUAL(built.messages, Lines{});
    CHECK_EQUAL(stackReserve(built.executable), 16 * megabyte);
}

// A recursion too deep for Windows' own 1 MB runs in Caracal's 8 MB; with the setting at 1 it runs out of stack,
// which shows the depth really needs the room.
TEST(aRecursionTooDeepForOneMegabyteRuns) {
    const Built roomy = build("stackRoomy", deepRecursion);
    REQUIRE_EQUAL(roomy.messages, Lines{});
    const ProgramRun run = runProgram(roomy.executable);
    CHECK_EQUAL(run.output, "30000\n");
    CHECK_EQUAL(run.exitCode, 0);

    pipeline::Settings settings;
    settings.codegen.stackMegabytes = 1;
    const Built cramped = buildWith("stackCramped", deepRecursion, settings);
    REQUIRE_EQUAL(cramped.messages, Lines{});
    const ProgramRun crampedRun = runProgram(cramped.executable);
    CHECK_EQUAL(crampedRun.exitCode, static_cast<unsigned long>(lower::runtimeErrorExitCode));
    CHECK(
        crampedRun.errors.starts_with("error at run time: stack overflow: calls nested too deep for the 1 MB stack\n"));
}
