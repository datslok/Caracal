#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"

#include "lower/runtime.h"
#include "pipeline/settings.h"

#include <string>

// Running out of stack is a run-time error with its call stack, printed by a handler set up at the program's start in
// a patch of stack kept back for it (docs/design/errors.md).

namespace {

// n - f(n + 1) never ends, and keeps every call on the stack: LLVM folds a recursion into a loop only through an
// operation it may reorder, as + and *, never -.
const std::string endless = textLines({"f(n: i64) -> i64 :=", "    return n - f(n + 1)", "print(f(0))"});

const std::string help = "help: a function that calls itself needs a case that stops it, like `if n < 2: return n`\n";

ProgramRun overflowing(const std::string& testName, const pipeline::Settings& settings) {
    const Built built = buildWith(testName, endless, settings);
    REQUIRE_EQUAL(built.messages, Lines{});
    ProgramRun run = runProgram(built.executable);
    run.errors = withoutFolder(run.errors, built.source);
    return run;
}

// The lines after the message: the place in f, every other call from f folded into one line, the script's call.
void checkStack(const std::string& errors, const std::string& message) {
    CHECK(errors.starts_with(message));
    CHECK(errors.contains(" in f\ncalled from "));
    CHECK(errors.contains(":2:16 in f, "));
    CHECK(errors.ends_with(" times\ncalled from program.car:3:7\n" + help));
}

} // namespace

TEST(runningOutOfStackIsARunTimeErrorWithItsStack) {
    const ProgramRun run = overflowing("overflowDefault", pipeline::Settings{});
    CHECK_EQUAL(run.output, "");
    CHECK_EQUAL(run.exitCode, static_cast<unsigned long>(lower::runtimeErrorExitCode));
    checkStack(run.errors, "error at run time: stack overflow: calls nested too deep for the 8 MB stack\n --> ");
}

// The message names the stack the program really has.
TEST(theOverflowMessageNamesTheStacksSize) {
    pipeline::Settings settings;
    settings.codegen.stackMegabytes = 2;
    const ProgramRun run = overflowing("overflowTwoMegabytes", settings);
    CHECK_EQUAL(run.exitCode, static_cast<unsigned long>(lower::runtimeErrorExitCode));
    checkStack(run.errors, "error at run time: stack overflow: calls nested too deep for the 2 MB stack\n --> ");
}

// The printer must fit in the patch kept back for it: with half the patch it still prints everything, so it fails
// here, not in someone's program, as it grows near the patch's size.
TEST(theOverflowPrinterFitsInHalfItsPatch) {
    pipeline::Settings settings;
    settings.lower.stackOverflowRoomKilobytes = pipeline::Settings{}.lower.stackOverflowRoomKilobytes / 2;
    const ProgramRun run = overflowing("overflowHalfRoom", settings);
    CHECK_EQUAL(run.exitCode, static_cast<unsigned long>(lower::runtimeErrorExitCode));
    checkStack(run.errors, "error at run time: stack overflow: calls nested too deep for the 8 MB stack\n --> ");
}
