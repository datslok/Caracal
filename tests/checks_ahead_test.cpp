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
#include <llvm/Transforms/Utils/BasicBlockUtils.h>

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

// The copies found in a program, and what is left in them.
struct Copies {
    int count = 0;
    int checks = 0;
    int readsOfRows = 0; // of a list's length or address: every other number read in these loops is an f64
};

void countCopies(const llvm::LoopInfo& loops, Copies& copies) {
    for (const llvm::Loop* loop : loops.getLoopsInPreorder()) {
        if (!loop->isInnermost() || !loop->getHeader()->getName().contains(".unchecked")) {
            continue;
        }
        ++copies.count;
        llvm::SmallVector<llvm::BasicBlock*> exits;
        loop->getExitBlocks(exits);
        copies.checks += static_cast<int>(llvm::count_if(exits, llvm::IsBlockFollowedByDeoptOrUnreachable));
        for (const llvm::BasicBlock* block : loop->blocks()) {
            copies.readsOfRows += static_cast<int>(llvm::count_if(*block, [](const llvm::Instruction& instruction) {
                return llvm::isa<llvm::LoadInst>(instruction) && !instruction.getType()->isDoubleTy();
            }));
        }
    }
}

// What LLVM keeps about a function, compared with the same worked out afresh.
struct NotesAreRight : llvm::PassInfoMixin<NotesAreRight> {
    Copies* copies;

    explicit NotesAreRight(Copies* copies) : copies(copies) {}

    llvm::PreservedAnalyses run(llvm::Function& function, llvm::FunctionAnalysisManager& analyses) const {
        CHECK(!llvm::verifyFunction(function));
        CHECK(analyses.getResult<llvm::DominatorTreeAnalysis>(function).verify());
        llvm::DominatorTree afresh(function);
        const llvm::LoopInfo& loops = analyses.getResult<llvm::LoopAnalysis>(function);
        CHECK(loopsIn(loops) == loopsIn(llvm::LoopInfo(afresh)));
        analyses.getResult<llvm::ScalarEvolutionAnalysis>(function).verify();
        countCopies(loops, *copies);
        return llvm::PreservedAnalyses::all();
    }
};

Copies copiesIn(const std::string& loops) {
    const std::unique_ptr<FrontEnd> front = runFrontEnd(grid + loops);
    CHECK_EQUAL(front->collector.errorCount(), 0U);
    llvm::LLVMContext context;
    const lower::LoweredProgram program =
        lower::lowerProgram(front->program, front->files, front->names, lower::Options{}, context);
    Copies copies;
    optimiseModule(*program.module, [&](llvm::PassBuilder& builder) {
        codegen::askChecksAhead(builder, codegen::Options{});
        builder.registerOptimizerEarlyEPCallback(
            [&](llvm::ModulePassManager& passes, llvm::OptimizationLevel, llvm::ThinOrFullLTOPhase) {
                passes.addPass(llvm::createModuleToFunctionPassAdaptor(NotesAreRight(&copies)));
            });
    });
    return copies;
}

} // namespace

TEST(whatLlvmKnowsOfAFunctionStaysRight) {
    const Copies copies = copiesIn(R"(smooth(mut v: List[f64], u: List[f64], start: i64, n: i64) :=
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
    CHECK(copies.count > 0);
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

namespace {

// Four rows a round, each found through a check of its own.
const std::string blur = R"(blur(mut v: List[List[f64]], u: List[List[f64]], rows: i64, n: i64) :=
    for j in 1 ..< rows - 1 do
        for i in 1 ..< n - 1 do
            v[j][i] = v[j][i] + u[j - 1][i] + u[j + 1][i] + u[j][i - 1] + u[j][i + 1]

)";

} // namespace

TEST(aGridsLoopIsCopiedWithNoCheckAndNoRowLookedUp) {
    const Copies copies = copiesIn(blur + R"(v, u := made([5, 5, 5]), made([5, 5, 5])
blur(v, u, hidden(3), hidden(5))
print(v)
)");
    CHECK(copies.count > 0);
    CHECK_EQUAL(copies.checks, 0);
    CHECK_EQUAL(copies.readsOfRows, 0);
}

TEST(aGridInAGridIsAskedAheadStepByStep) {
    const std::string loops = R"(add(mut sums: List[f64], boxes: List[List[List[f64]]], k: i64, j: i64, n: i64) :=
    for i in 0 ..< n do sums[i] = sums[i] + boxes[k][j][i]

boxes := [made([3, 4]), made([4, 2])]
sums := made([4])[0].copy()
add(sums, boxes, hidden(1), hidden(1) - 1, hidden(4))
print(sums)
add(sums, boxes, hidden(1), hidden(1), hidden(4))
)";
    const Copies copies = copiesIn(loops);
    CHECK(copies.count > 0);
    CHECK_EQUAL(copies.checks, 0);
    CHECK_EQUAL(copies.readsOfRows, 0);
    const ProgramRun run = runBothWays("aheadBoxes", loops);
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK_EQUAL(run.output, std::string("[1.0, 3.0, 5.0, 7.0]\n"));
    CHECK(run.errors.find("index 2 is out of range for a list of length 2") != std::string::npos);
}

TEST(aGridWithOneShortRowStopsThere) {
    const ProgramRun run = runBothWays("aheadShortRow", blur + R"(v, u := made([4, 4, 4, 4]), made([4, 4, 4, 3])
blur(v, u, hidden(3), hidden(4))
print(v[1])
blur(v, u, hidden(4), hidden(5))
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK_EQUAL(run.output, std::string("[0.5, 7.5, 12.5, 3.5]\n"));
    CHECK(run.errors.find("index 4 is out of range for a list of length 4") != std::string::npos);
}

namespace {

// So far past the grid's end that reading a length there would crash.
const std::string farRow = "far := hidden(9) * 1000000000000\n";

} // namespace

TEST(aRowPastTheGridIsNotReadAhead) {
    const ProgramRun run = runBothWays("aheadFarRow", R"(add(mut a: List[f64], u: List[List[f64]], j: i64, n: i64) :=
    for i in 0 ..< n do a[i] = a[i] + u[j][i]

)" + farRow + R"(u := made([4, 4])
a := made([4])[0].copy()
add(a, u, far, hidden(1) - 1)
add(a, u, 1, hidden(4))
print(a)
add(a, u, far, hidden(4))
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK_EQUAL(run.output, std::string("[1.0, 3.0, 5.0, 7.0]\n"));
    CHECK(run.errors.find("index 9000000000000 is out of range for a list of length 2") != std::string::npos);
}

TEST(aRowBehindABreakIsNotReadAhead) {
    const ProgramRun run = runBothWays("aheadBehindBreak",
                                       R"(add(mut a: List[f64], u: List[List[f64]], j: i64, n: i64) :=
    for i in 0 ..< n do
        if a[i] > 100.0 then break
        a[i] = a[i] + u[j][i]

)" + farRow + R"(u := made([4, 4])
a := made([4])[0].copy()
add(a, u, 1, hidden(4))
print(a)
a[0] = 200.0
add(a, u, far, hidden(4))
print(a)
)");
    CHECK_EQUAL(run.exitCode, 0UL);
    CHECK_EQUAL(run.output, std::string("[1.0, 3.0, 5.0, 7.0]\n[200.0, 3.0, 5.0, 7.0]\n"));
}

TEST(aRowReadOnlyInSomeRoundsIsNotReadAhead) {
    const ProgramRun run = runBothWays("aheadSomeRounds",
                                       R"(add(mut a: List[f64], u: List[List[f64]], j: i64, n: i64) :=
    for i in 0 ..< n do
        a[i] = a[i] + 1
        if a[i] > 100.0 then a[i] = u[j][i]

)" + farRow + R"(u := made([4, 4])
a := made([4])[0].copy()
add(a, u, far, hidden(4))
print(a)
)");
    CHECK_EQUAL(run.exitCode, 0UL);
    CHECK_EQUAL(run.output, std::string("[1.5, 2.5, 3.5, 4.5]\n"));
}

// `deep` calls itself, so it stays a call, and it stops the program before the row is looked up.
TEST(aRowBehindACallThatStopsIsNotReadAhead) {
    const ProgramRun run = runBothWays("aheadBehindCall", R"(deep(a: List[f64], k: i64) -> f64 :=
    if k == 0 then return a[k]
    if k % 2 == 0 then return deep(a, k - 1) + a[k]
    return deep(a, k - 1) * a[k]

add(mut a: List[f64], b: List[f64], u: List[List[f64]], j: i64, k: i64, n: i64) :=
    for i in 0 ..< n do
        a[i] = a[i] + deep(b, k)
        a[i] = a[i] + u[j][i]

)" + farRow + R"(u := made([4, 4])
a := made([4])[0].copy()
add(a, u[0], u, 1, hidden(2), hidden(4))
print(a)
add(a, u[0], u, far, hidden(4), hidden(4))
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK_EQUAL(run.output, std::string("[4.25, 6.25, 8.25, 10.25]\n"));
    CHECK(run.errors.find("index 4 is out of range for a list of length 4") != std::string::npos);
}

TEST(aRowGrowingInTheLoopIsMeasuredEachRound) {
    const ProgramRun run = runBothWays("aheadGrows", R"(grow(mut u: List[List[f64]], a: List[f64], j: i64, n: i64) :=
    for i in 0 ..< n do
        u[j].append(a[i])
        u[j][i + 1] = u[j][i + 1] + u[j][i]

u := made([1, 1])
a := made([6])[0]
grow(u, a, hidden(1), hidden(5))
print(u)
grow(u, a, hidden(1), hidden(7))
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK_EQUAL(run.output, std::string("[[0.5], [0.5, 1.0, 2.5, 5.0, 8.5, 13.0]]\n"));
    CHECK(run.errors.find("index 6 is out of range for a list of length 6") != std::string::npos);
}

TEST(aRowChosenByAListIsAskedAheadToo) {
    const std::string loops = R"(add(mut a: List[f64], u: List[List[f64]], order: List[i64], k: i64, n: i64) :=
    for i in 0 ..< n do a[i] = a[i] + u[order[k]][i]

u := made([2, 4])
a := made([4])[0].copy()
order := [hidden(1), hidden(1) - 1]
add(a, u, order, hidden(1) - 1, hidden(4))
print(a)
add(a, u, order, hidden(1), hidden(4))
)";
    const Copies copies = copiesIn(loops);
    CHECK(copies.count > 0);
    CHECK_EQUAL(copies.checks, 0);
    const ProgramRun run = runBothWays("aheadOrder", loops);
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK_EQUAL(run.output, std::string("[1.0, 3.0, 5.0, 7.0]\n"));
    CHECK(run.errors.find("index 2 is out of range for a list of length 2") != std::string::npos);
}
