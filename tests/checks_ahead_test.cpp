#include "test.h"

#include "build_helpers.h"

#include "base/settings.h"

#include <string>

// Before a loop the program asks whether every index in it will fit, and runs a copy without checks if so
// (docs/architecture/checks-ahead.md): what it prints, and where it stops, must be the same as with every index
// checked.

namespace {

// Rows of a grid, so LLVM can't know their lengths while compiling.
const std::string grid = R"(made(lengths: List[i64]) :=
    grid := []
    for length in lengths do
        row := []
        for i in 0 ..< length do row.append(i + 0.5)
        grid.append(row)
    return grid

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

// What the program does, after checking that it does the same with every index checked as it comes.
ProgramRun runBothWays(const std::string& testName, const std::string& loops) {
    const ProgramRun run = buildAndRun(testName, grid + loops);
    const ProgramRun checked = buildAndRun(testName + "Checked", grid + loops, {}, withoutAhead());
    CHECK_EQUAL(run.output, checked.output);
    CHECK_EQUAL(run.errors, checked.errors);
    CHECK_EQUAL(run.exitCode, checked.exitCode);
    return run;
}

// Whether the program's code is another with the settings than with every index checked as it comes.
bool isCopied(const std::string& testName, const std::string& loops, const pipeline::Settings& settings = {}) {
    const Built ahead = buildWith(testName, grid + loops, settings);
    const Built checked = buildWith(testName, grid + loops, withoutAhead());
    CHECK_EQUAL(ahead.messages, std::vector<std::string>{});
    return bytesOf(ahead.executable) != bytesOf(checked.executable);
}

const std::string everyOther = R"(add(mut a: List[f64], b: List[f64], n: i64) :=
    for i in 0 ..< n by 2 do a[i] = a[i] + b[i]

rows := made([7, 7, 6])
add(rows[0], rows[1], 7)
print(rows[0])
)";

} // namespace

TEST(aLoopWhoseIndexesFitIsCopiedWithoutChecks) {
    CHECK(isCopied("aheadCopied", everyOther));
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
add(rows[0], rows[1], 5)
print(rows[0])
add(rows[0], rows[1], 6)
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK_EQUAL(run.output, std::string("[1.0, 3.0, 5.0, 7.0, 9.0, 5.5, 6.5]\n"));
    CHECK(run.errors.find("index 5 is out of range for a list of length 5") != std::string::npos);
}

TEST(aLoopStartingBelowTheListStops) {
    const ProgramRun run = runBothWays("aheadBelow", R"(total(a: List[f64], first: i64, past: i64) :=
    sum := 0.0
    for i in first ..< past do sum += a[i]
    return sum

rows := made([4])
print(total(rows[0], 0, 4), total(rows[0], 3, 4), total(rows[0], 9, 4), total(rows[0], -5, -5))
print(total(rows[0], -2, 3))
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK_EQUAL(run.output, std::string("8.0 3.5 0.0 0.0\n"));
    CHECK(run.errors.find("index -2 is out of range for a list of length 4") != std::string::npos);
}

TEST(aLoopCountingDownStopsAtTheSameIndex) {
    const ProgramRun run = runBothWays("aheadDown", R"(total(a: List[f64], b: List[f64], first: i64, lowest: i64) :=
    sum := 0.0
    for i in first .. lowest by -3 do sum += a[i] * b[i]
    return sum

rows := made([8, 8, 7])
print(total(rows[0], rows[1], 7, 0), total(rows[0], rows[2], 6, 0))
print(total(rows[0], rows[1], 7, -2))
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
print(scaled(rows[0], rows[1], 1, 4), scaled(rows[0], rows[1], 2, 0))
print(scaled(rows[0], rows[1], 2, 4))
)";
    const ProgramRun run = runBothWays("aheadSame", loops);
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK_EQUAL(run.output, std::string("12.0 0.0\n"));
    CHECK(run.errors.find("index 2 is out of range for a list of length 2") != std::string::npos);
}

// The last index alone may wrap round into the list, though the one after the first is far past it.
TEST(stepsSoLargeThatTheyWrapAreNotTakenForFitting) {
    const ProgramRun run = runBothWays("aheadWraps", R"(total(a: List[f64], n: i64) :=
    sum := 0.0
    i := 0
    for turn in 0 ..< n do
        sum += a[i]
        i = wrap(i + 4611686018427387904)
    return sum

rows := made([3])
print(total(rows[0], 1))
print(total(rows[0], 5))
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK_EQUAL(run.output, std::string("0.5\n"));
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
add(rows[0], rows[1], 6)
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
print(firstAbove(rows[0], 2.0, 100), firstAbove(rows[0], 9.0, 5))
print(firstAbove(rows[0], 9.0, 6))
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK_EQUAL(run.output, std::string("2 -1\n"));
    CHECK(run.errors.find("index 5 is out of range for a list of length 5") != std::string::npos);
}
