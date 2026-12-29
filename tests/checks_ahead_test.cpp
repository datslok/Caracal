#include "test.h"

#include "base/settings.h"
#include "build_helpers.h"
#include "codegen/checks_ahead.h"
#include "compile_helpers.h"
#include "lower/lower.h"
#include "optimise_helpers.h"

#include <llvm/Analysis/LoopInfo.h>
#include <llvm/Analysis/ScalarEvolution.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Verifier.h>

#include <map>
#include <string>

// Before a loop the program asks whether every index in it will fit, and runs a copy without checks if so
// (docs/architecture/checks-ahead.md): what it prints, and where it stops, must be the same as with every index
// checked.

namespace {

// Rows of a grid, so LLVM can't know their lengths while compiling, and `hidden` a number it can't know either: a
// loop of a few known rounds it writes out, with nothing left to copy.
const std::string grid = R"(made(lengths: List[i64]) :=
    grid := []
    for length in lengths do
        row := []
        for i in 0 ..< length do row.append(i + 0.5)
        grid.append(row)
    return grid

hidden(n: i64) := made([n])[0].len()

)";

pipeline::Settings withSetting(const std::string& name, const std::string& value) {
    pipeline::Settings settings;
    const base::SettingsWalk walk = [&](base::SettingsVisitor& visitor) { pipeline::visit(settings, visitor); };
    CHECK_EQUAL(base::applySettings(walk, {{.name = name, .value = value}}), std::vector<std::string>{});
    return settings;
}

pipeline::Settings withoutAhead() {
    return withSetting("checkLoopsAhead", "false");
}

// Whether the program's code is another with the settings than where every loop is too large to copy.
bool isCopied(const std::string& testName, const std::string& loops, const pipeline::Settings& settings = {}) {
    return programBytes(testName, grid + loops, settings) !=
           programBytes(testName, grid + loops, withSetting("largestLoopCopied", "0"));
}

// What the program does, after checking that a loop of it was copied and that it does the same with every index
// checked as it comes.
ProgramRun runBothWays(const std::string& testName, const std::string& loops) {
    CHECK(isCopied(testName + "Bytes", loops));
    const ProgramRun run = buildAndRun(testName, grid + loops);
    const ProgramRun checked = buildAndRun(testName + "Off", grid + loops, {}, withoutAhead());
    CHECK_EQUAL(run.output, checked.output);
    CHECK_EQUAL(run.errors, checked.errors);
    CHECK_EQUAL(run.exitCode, checked.exitCode);
    return run;
}

const std::string everyOther = R"(add(mut a: List[f64], b: List[f64], n: i64) :=
    for i in 0 ..< n by 2 do a[i] = a[i] + b[i]

rows := made([7, 7, 6])
add(rows[0], rows[1], hidden(7))
print(rows[0])
)";

// Each loop's first block and how deep it lies.
std::map<const llvm::BasicBlock*, unsigned> loopsIn(const llvm::LoopInfo& loops) {
    std::map<const llvm::BasicBlock*, unsigned> found;
    for (const llvm::Loop* loop : loops.getLoopsInPreorder()) {
        found[loop->getHeader()] = loop->getLoopDepth();
    }
    return found;
}

// What LLVM keeps about a function, compared with the same worked out afresh.
struct NotesAreRight : llvm::PassInfoMixin<NotesAreRight> {
    int* copies;

    explicit NotesAreRight(int* copies) : copies(copies) {}

    llvm::PreservedAnalyses run(llvm::Function& function, llvm::FunctionAnalysisManager& analyses) const {
        CHECK(!llvm::verifyFunction(function));
        CHECK(analyses.getResult<llvm::DominatorTreeAnalysis>(function).verify());
        llvm::DominatorTree afresh(function);
        CHECK(loopsIn(analyses.getResult<llvm::LoopAnalysis>(function)) == loopsIn(llvm::LoopInfo(afresh)));
        analyses.getResult<llvm::ScalarEvolutionAnalysis>(function).verify();
        for (const llvm::BasicBlock& block : function) {
            *copies += block.getName().contains(".unchecked") ? 1 : 0;
        }
        return llvm::PreservedAnalyses::all();
    }
};

} // namespace

TEST(whatLlvmKnowsOfAFunctionStaysRight) {
    const std::unique_ptr<FrontEnd> front =
        runFrontEnd(grid + R"(smooth(mut v: List[f64], u: List[f64], start: i64, n: i64) :=
    for turn in 0 ..< n do
        for i in start ..< n do
            if u[i] > 100.0 then return i
            v[i] = v[i] + u[i] * turn
        for i in 0 ..< n by 3 do v[i] = v[i] - u[turn]
    return -1

rows := made([9, 9])
print(smooth(rows[0], rows[1], hidden(2), hidden(9)))
print(rows)
)");
    REQUIRE_EQUAL(front->collector.errorCount(), 0U);
    llvm::LLVMContext context;
    const lower::LoweredProgram program =
        lower::lowerProgram(front->program, front->files, front->names, lower::Options{}, context);
    int copies = 0;
    optimiseModule(*program.module, [&](llvm::PassBuilder& builder) {
        codegen::askChecksAhead(builder, codegen::Options{});
        builder.registerOptimizerEarlyEPCallback(
            [&](llvm::ModulePassManager& passes, llvm::OptimizationLevel, llvm::ThinOrFullLTOPhase) {
                passes.addPass(llvm::createModuleToFunctionPassAdaptor(NotesAreRight(&copies)));
            });
    });
    CHECK(copies > 0);
}

TEST(aLoopWhoseIndexesFitIsCopiedWithoutChecks) {
    CHECK_EQUAL(runBothWays("aheadCopiedRun", everyOther).output,
                std::string("[1.0, 1.5, 5.0, 3.5, 9.0, 5.5, 13.0]\n"));
}

TEST(aLoopLargerThanTheSettingIsNotCopied) {
    CHECK(!isCopied("aheadTooLarge", everyOther, withSetting("largestLoopCopied", "5")));
}

TEST(aListTooShortStopsWhereItDidBefore) {
    const ProgramRun run = runBothWays("aheadTooShort", R"(add(mut a: List[f64], b: List[f64], n: i64) :=
    for i in 0 ..< n do a[i] = a[i] + b[i]

rows := made([7, 5])
add(rows[0], rows[1], hidden(5))
print(rows[0])
add(rows[0], rows[1], hidden(6))
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK_EQUAL(run.output, std::string("[1.0, 3.0, 5.0, 7.0, 9.0, 5.5, 6.5]\n"));
    CHECK(run.errors.find("index 5 is out of range for a list of length 5") != std::string::npos);
}

TEST(aLoopStartingBelowTheListStops) {
    const ProgramRun run = runBothWays("aheadBelow", R"(raise(mut a: List[f64], first: i64, past: i64) :=
    for i in first ..< past do a[i] = a[i] + 1

rows := made([4])
n := hidden(4)
raise(rows[0], 0, n)
raise(rows[0], n - 1, n)
raise(rows[0], n + 5, n)
raise(rows[0], n - 9, n - 9)
print(rows[0])
raise(rows[0], n - 6, n)
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK_EQUAL(run.output, std::string("[1.5, 2.5, 3.5, 5.5]\n"));
    CHECK(run.errors.find("index -2 is out of range for a list of length 4") != std::string::npos);
}

TEST(aLoopCountingDownStopsAtTheSameIndex) {
    const ProgramRun run = runBothWays("aheadDown", R"(total(a: List[f64], b: List[f64], first: i64, lowest: i64) :=
    sum := 0.0
    for i in first .. lowest by -3 do sum += a[i] * b[i]
    return sum

rows := made([8, 8, 7])
n := hidden(7)
print(total(rows[0], rows[1], n, 0), total(rows[0], rows[2], n - 1, 0))
print(total(rows[0], rows[1], n, -2))
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK_EQUAL(run.output, std::string("78.75 54.75\n"));
    CHECK(run.errors.find("index -2 is out of range for a list of length 8") != std::string::npos);
}

TEST(anIndexThatStaysTheSameIsAskedAheadToo) {
    const std::string loops = R"(scaled(a: List[f64], b: List[f64], k: i64, n: i64) :=
    sum := 0.0
    for i in 0 ..< n do sum += a[i] * b[k]
    return sum

rows := made([4, 2])
n := hidden(4)
print(scaled(rows[0], rows[1], n - 3, n), scaled(rows[0], rows[1], n - 2, 0))
print(scaled(rows[0], rows[1], n - 2, n))
)";
    const ProgramRun run = runBothWays("aheadSame", loops);
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK_EQUAL(run.output, std::string("12.0 0.0\n"));
    CHECK(run.errors.find("index 2 is out of range for a list of length 2") != std::string::npos);
}

// `b[i]` is the only check that fails, and only in its first round. `a[turn]` before it keeps LLVM from moving that
// check in front of the loop by itself.
TEST(aLoopCountingDownFromPastTheEndStops) {
    const ProgramRun run = runBothWays("aheadPastEnd", R"(gather(mut a: List[f64], b: List[f64], first: i64) :=
    turn := 0
    for i in first .. 0 by -3 do
        a[turn] = a[turn] + b[i]
        turn += 1

rows := made([4, 7])
gather(rows[0], rows[1], hidden(6))
print(rows[0])
gather(rows[0], rows[1], hidden(7))
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK_EQUAL(run.output, std::string("[7.0, 5.0, 3.0, 3.5]\n"));
    CHECK(run.errors.find("index 7 is out of range for a list of length 7") != std::string::npos);
}

// The first and the last index are both 0, wrapped round, though those between are far past the list.
TEST(stepsSoLargeThatTheyWrapAreNotTakenForFitting) {
    const ProgramRun run = runBothWays("aheadWraps", R"(gather(mut a: List[f64], b: List[f64], n: i64) :=
    i := 0
    for turn in 0 ..< n do
        a[turn] = a[turn] + b[i]
        i = wrap(i + 4611686018427387904)

rows := made([6, 3])
gather(rows[0], rows[1], hidden(1))
print(rows[0])
gather(rows[0], rows[1], hidden(5))
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK_EQUAL(run.output, std::string("[1.0, 1.5, 2.5, 3.5, 4.5, 5.5]\n"));
    CHECK(run.errors.find("index 4611686018427387904 is out of range for a list of length 3") != std::string::npos);
}

TEST(whatAStoppedLoopDidBeforeIsKept) {
    const ProgramRun run = runBothWays("aheadBefore", R"(add(mut a: List[f64], b: List[f64], n: i64) :=
    i := 0
    while i < n do
        a[i] = a[i] + b[i]
        if i % 2 == 0 then print(i, a[i])
        i += 1

rows := made([6, 3])
add(rows[0], rows[1], hidden(6))
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK_EQUAL(run.output, std::string("0 1.0\n2 5.0\n"));
    CHECK(run.errors.find("index 3 is out of range for a list of length 3") != std::string::npos);
}

TEST(aLoopLeftEarlyNeverReachesTheIndexPastTheEnd) {
    const ProgramRun run = runBothWays("aheadBreak", R"(firstAbove(a: List[f64], limit: f64, n: i64) :=
    for i in 0 ..< n do
        if a[i] > limit then return i
    return -1

rows := made([5])
print(firstAbove(rows[0], 2.0, hidden(100)), firstAbove(rows[0], 9.0, hidden(5)))
print(firstAbove(rows[0], 9.0, hidden(6)))
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK_EQUAL(run.output, std::string("2 -1\n"));
    CHECK(run.errors.find("index 5 is out of range for a list of length 5") != std::string::npos);
}
