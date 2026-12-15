#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"

#include "lower/runtime.h"
#include "pipeline/settings.h"

#include <algorithm>
#include <string>

// Running out of stack is a run-time error with its call stack, printed by a handler set up at the program's start in
// a patch of stack kept back for it (docs/design/errors.md).

namespace {

// n - f(n + 1) never ends, and keeps every call on the stack: LLVM folds a recursion into a loop only through an
// operation it may reorder, as + and *, never -.
const std::string endless = textLines({"f(n: i64) -> i64 :=", "    return n - f(n + 1)", "print(f(0))"});

const std::string help =
    "help: a function that calls itself needs a case that stops it, like `if n < 2 then return n`\n";

ProgramRun overflowing(const std::string& testName, const pipeline::Settings& settings,
                       const std::string& source = endless) {
    const Built built = buildWith(testName, source, settings);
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

// A function whose variables take 40 KB of stack at -O0, more than the patch kept back for the printer, ending with the
// given line. All but the last are never written, so only `__chkstk` touches the pages between.
std::string roomyFunction(const std::string& lastLine) {
    std::string text = "f(n: i64) -> i64 :=\n    if n < 0 then\n        step0 := n\n";
    for (int index = 1; index < 5000; ++index) {
        text += "        step" + std::to_string(index) + " := step" + std::to_string(index - 1) + "\n";
    }
    return text + "    tail := n\n    return " + lastLine + "\nprint(f(7))\n";
}

} // namespace

// A frame over one 4 KB page is touched page by page (`__chkstk`, src/runtime/stack_probe.cpp).
TEST(aFunctionsVariablesMayTakeMoreThanAPageOfStack) {
    const Built built = build("roomyFrame", roomyFunction("tail"), 0);
    REQUIRE_EQUAL(built.messages, Lines{});
    const ProgramRun run = runProgram(built.executable);
    CHECK_EQUAL(run.output, "7\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// Its pages are touched in order, so it meets the stack's guard page instead of jumping past it into a crash.
TEST(runningOutOfStackWithLargeFramesIsARunTimeErrorToo) {
    pipeline::Settings settings;
    settings.codegen.optimize = 0;
    const ProgramRun run = overflowing("overflowRoomy", settings, roomyFunction("tail - f(n + 1)"));
    CHECK_EQUAL(run.exitCode, static_cast<unsigned long>(lower::runtimeErrorExitCode));
    CHECK(run.errors.starts_with("error at run time: stack overflow: calls nested too deep for the 8 MB stack\n --> "));
    CHECK(run.errors.contains(" in f\ncalled from program.car:5004:19 in f, "));
    CHECK(run.errors.ends_with(" times\ncalled from program.car:5005:7\n" + help));
}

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

// Two functions calling each other: their cycle prints once, then its count, whether or not LLVM inlined one into
// the other, as inlined calls are lines of their own.
TEST(anOverflowsCycleOfTwoFunctionsFolds) {
    const std::string parity =
        textLines({"isEven(n: i64) -> i64 :=", "    return n - isOdd(n + 1)",
                   "isOdd(n: i64) -> i64 :=", "    return n - isEven(n + 1)", "print(isEven(0))"});
    const ProgramRun run = overflowing("overflowCycle", pipeline::Settings{}, parity);
    CHECK_EQUAL(run.exitCode, static_cast<unsigned long>(lower::runtimeErrorExitCode));
    CHECK(run.errors.contains("called from program.car:2:16 in isEven\n"));
    CHECK(run.errors.contains("called from program.car:4:16 in isOdd\n"));
    CHECK(run.errors.contains("\n\U00002026 the 2 calls above repeat "));
    CHECK(run.errors.ends_with("called from program.car:5:7\n" + help));
    CHECK(static_cast<int>(std::count(run.errors.begin(), run.errors.end(), '\n')) <= 8);
}
