#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"
#include "driver/command_line.h"
#include "driver/run.h"
#include "lower/lower.h"

#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>

#include <algorithm>
#include <string>
#include <vector>

// The first lists (docs/design/lists.md): written, kept in a variable, read by position, `last` and `len`, built and
// run; and the program's own heap they come from (docs/design/heap.md). Messages:
// tests/messages/check/fail_lists.car.

TEST(aListIsReadByPositionAndLength) {
    const ProgramRun run = buildAndRun("listRead", R"(xs := [1.5, 2.5, 4.0]
print(xs.len())
print(xs[0], xs[2])
ns := [3, 1, 2]
print(ns[1] + 10)
mixed := [1, 2.5]
print(mixed[0])
flags := [true, false]
print(flags[1])
i: u8 = 2
print(xs[i], xs[last], xs[last - 1], [7, 8, 9][1])
)");
    CHECK_EQUAL(run.output, "3\n1.5 4.0\n11\n1.0\nfalse\n4.0 4.0 2.5 8\n");
    // Every list is freed, so a checked run has nothing to report.
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// A written number takes the type the other elements share, so this list holds u8s and its sum doesn't fit one.
TEST(aListsElementsShareTheirType) {
    const ProgramRun run = buildAndRun("listElementType", R"(small: u8 = 200
bs := [small, 50]
print(bs[0] + bs[1])
print(bs[0] + bs[0])
)");
    CHECK_EQUAL(run.output, "250\n");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK(run.errors.starts_with(runtimeError("200 + 200 doesn't fit in u8", 4, 13)));
}

// A list's type written for a variable; a list of written numbers waits and takes the type it meets, here u8s whose
// sum doesn't fit one, and an i64 otherwise, as a written number does.
TEST(aListsTypeIsWritten) {
    const ProgramRun run = buildAndRun("listTypeWritten", R"(heights: List[f64] = [0, 1, 2]
heights[0] += 0.5
print(heights[0], heights[2])
quarters: List[f32] = [0.25, 1]
print(quarters[1] + quarters[0])
flags: List[bool] = [false, true]
print(flags[1])
big := [1, 2]
print(big[0] + 9223372036854775806, [3, 4.5][0])
small: List[u8] = [200, 50]
print(small[0] + small[1])
print(small[0] + small[0])
)");
    CHECK_EQUAL(run.output, "0.5 2.0\n1.25\ntrue\n9223372036854775807 3.0\n250\n");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK(run.errors.starts_with(runtimeError("200 + 200 doesn't fit in u8", 12, 16)));
}

// Many elements, past one block's first room, and a list made again on each pass of a loop.
TEST(aLongListAndListsMadeInALoop) {
    const ProgramRun run =
        buildAndRun("listLong", R"(xs := [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19]
total := 0
for i in 0 ..< xs.len() do
    total += xs[i]
print(total)
sum := 0.0
for k in 0 ..< 1000 do
    step := [k -> f64, 0.5]
    sum += step[0] * step[1]
print(sum)
)");
    CHECK_EQUAL(run.output, "190\n249750.0\n");
}

// `for x in xs` reads each element in order: decimals, whole numbers, bools, a written list, an empty one, a waiting
// one the loop settles as a List[i64]; `_`, `break` and `continue` as in any loop. An element changed inside is read
// when the loop gets to it.
TEST(aLoopReadsEachElementInOrder) {
    const ProgramRun run = buildAndRun("listLoop", R"(xs := [1.5, 2.5, 4.0]
for x in xs do
    print(x)
total := 0.0
for x in xs do total += x
print(total)
for n in [3, 1, 2, 5] do
    if n == 1 then continue
    if n == 2 then break
    print(n)
for flag in [true, false] do print(not flag)
empty: List[f64] = []
for e in empty do print(e)
ns := []
ns.append(1)
ns.append(2)
for n in ns do print(n + 9223372036854775805)
for a in [1, 2] do
    for b in [10, 20] do
        print(a + b)
count := 0
for _ in xs do count += 1
print(count)
ys := [1, 2, 3]
for y in ys do
    ys[2] = 30
    print(y)
small: List[u8] = [200, 50]
for s in small do print(s + s)
)");
    CHECK_EQUAL(
        run.output,
        "1.5\n2.5\n4.0\n8.0\n3\nfalse\ntrue\n9223372036854775806\n9223372036854775807\n11\n21\n12\n" "22\n3\n1\n2\n30" "\n");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK(run.errors.starts_with(runtimeError("200 + 200 doesn't fit in u8", 29, 27)));
}

// An index out of range stops the program (docs/design/errors.md), negative ones too: no position counts from the
// end (docs/design/intervals.md).
TEST(anIndexOutOfRangeStopsTheProgram) {
    const ProgramRun past = buildAndRun("listIndexPast", R"(xs := [1.0, 2.0, 3.0]
i := 3
print(xs[i])
)");
    CHECK_EQUAL(past.exitCode, runtimeErrorExitCode);
    CHECK(past.errors.starts_with(runtimeError("index 3 is out of range for a list of length 3", 3, 9)));
    // A run stopped by an error skips the leak report: the error is the news.
    CHECK(!past.errors.contains("never freed"));

    const ProgramRun negative = buildAndRun("listIndexNegative", R"(xs := [1.0, 2.0, 3.0]
i := 0
print(xs[i - 1])
)");
    CHECK_EQUAL(negative.exitCode, runtimeErrorExitCode);
    CHECK(negative.errors.starts_with(runtimeError("index -1 is out of range for a list of length 3", 3, 9)));

    const ProgramRun huge = buildAndRun("listIndexHuge", R"(xs := [1.0, 2.0, 3.0]
i: u64 = 18446744073709551615
print(xs[i])
)");
    CHECK_EQUAL(huge.exitCode, runtimeErrorExitCode);
    CHECK(huge.errors.starts_with(
        runtimeError("index 18446744073709551615 is out of range for a list of length 3", 3, 9)));
}

// `xs[i] = v` changes an element, `+=` and the like too, a written whole number becoming the list's decimal.
TEST(anElementIsChanged) {
    const ProgramRun run = buildAndRun("listElementChanged", R"(xs := [1.5, 2.5, 4.0]
xs[0] = 10.0
xs[last] += 1
i := 1
xs[i] *= 2
xs[i - 1] -= 3
ns := [1, 2]
ns[1] = 7
flags := [true, false]
flags[1] = true
print(xs[0], xs[1], xs[2], ns[0], ns[1], flags[1])
xs[2] = 3
print(xs[2])
)");
    CHECK_EQUAL(run.output, "7.0 5.0 5.0 1 7 true\n3.0\n");
}

// `append` adds at the end, the room doubling as it fills; a whole number goes into a list of decimals.
TEST(appendAddsAtTheEnd) {
    const ProgramRun run = buildAndRun("listAppend", R"(xs := [1.5]
for i in 0 ..< 100 do
    xs.append(i)
print(xs.len(), xs[0], xs[1], xs[100], xs[last])
ns := [1]
for i in 0 ..< 1000 do
    ns.append(i)
ns.append(5)
total := 0
for i in 0 ..< ns.len() do
    total += ns[i]
print(ns.len(), total)
flags := [true]
flags.append(false)
print(flags[1])
)");
    CHECK_EQUAL(run.output, "101 1.5 0.0 99.0 99.0\n1002 499506\nfalse\n");
}

// A list that grew is reported at the line that made it, its whole room counted (the user's choice,
// docs/design/heap.md).
TEST(aGrownListIsReportedWhereItWasMade) {
    const ProgramRun run = buildAndRun("listGrownLeak", R"(xs := [1.5]
for i in 0 ..< 100 do
    xs.append(i)
print(xs.len())
)",
                                       {}, withoutFreeing());
    CHECK_EQUAL(run.output, "101\n");
    CHECK(run.errors.starts_with("caracal: never freed: 1 block, 1,024 bytes, a List[f64] made at program.car:1:7\n"));
    CHECK_EQUAL(run.exitCode, leakExitCode);
}

// `[]` takes the type of the variable it is given to; it has no block until its first element, which is reported at
// the line that made the list (docs/design/heap.md), and one never given any is never reported.
TEST(anEmptyListGetsItsTypeAndItsFirstBlockLater) {
    const ProgramRun run = buildAndRun("listEmpty", R"(xs: List[f64] = []
print(xs.len())
xs.append(2)
xs.append(0.5)
print(xs.len(), xs[0], xs[1])
flags: List[bool] = []
for i in 0 ..< 100 do
    flags.append(i % 2 == 0)
print(flags.len(), flags[98], flags[99])
none: List[i64] = []
print(none.len())
)",
                                       {}, withoutFreeing());
    CHECK_EQUAL(run.output, "0\n2 2.0 0.5\n100 true false\n0\n");
    const std::string decimals = "caracal: never freed: 1 block, 64 bytes, a List[f64] made at program.car:1:17\n";
    const std::string flags = "caracal: never freed: 1 block, 128 bytes, a List[bool] made at program.car:6:21\n";
    CHECK(run.errors.starts_with(decimals + flags));
    CHECK_EQUAL(run.exitCode, leakExitCode);
}

// `results := []` waits for its type (the user's rule, docs/design/lists.md): its first typed element or decimal
// settles it, written numbers before it then taking that type; only written numbers make it a List[i64]; reading an
// element settles it too. Each is reported with the type it took.
TEST(anEmptyListWaitsForItsType) {
    const ProgramRun run = buildAndRun("listWaiting", R"(results := []
print(results.len())
results.append(3)
for i in 1 .. 3 do
    results.append(i * 0.5)
print(results.len(), results[0], results[3])
counts := []
counts.append(1)
counts.append(2)
print(counts.len())
heights := []
heights.append(0)
heights[0] = 2.5
print(heights[0])
bytes := []
bytes.append(1)
b: u8 = 200
bytes.append(b)
print(bytes[0] + bytes[1])
ns := []
ns.append(3)
print(ns[0] // 2)
)",
                                       {}, withoutFreeing());
    CHECK_EQUAL(run.output, "0\n4 3.0 1.5\n2\n2.5\n201\n1\n");
    const std::string results = "caracal: never freed: 1 block, 64 bytes, a List[f64] made at program.car:1:12\n";
    const std::string counts = "caracal: never freed: 1 block, 64 bytes, a List[i64] made at program.car:7:11\n";
    const std::string heights = "caracal: never freed: 1 block, 64 bytes, a List[f64] made at program.car:11:12\n";
    const std::string bytes = "caracal: never freed: 1 block, 64 bytes, a List[u8] made at program.car:15:10\n";
    const std::string ns = "caracal: never freed: 1 block, 64 bytes, a List[i64] made at program.car:20:7\n";
    CHECK(run.errors.starts_with(results + counts + heights + bytes + ns));
    CHECK_EQUAL(run.exitCode, leakExitCode);
}

// `v := [0, 0]`, written whole numbers only, waits as `[]` does (the user's choice, docs/design/lists.md): a decimal
// or typed value settles it, a read makes it a List[i64], and so does nothing.
TEST(aListOfWrittenWholeNumbersWaitsForItsType) {
    const ProgramRun run = buildAndRun("listWrittenWaiting", R"(v := [0, 0]
v.append(2.5)
print(v.len(), v[0], v[2])
ws := [1, 2]
print(ws[0] + ws[1])
bs := [1, 2]
b: u8 = 250
bs.append(b)
print(bs[2])
cs := [-1, 3]
print(cs.len())
)",
                                       {}, withoutFreeing());
    CHECK_EQUAL(run.output, "3 0.0 2.5\n3\n250\n2\n");
    const std::string v = "caracal: never freed: 1 block, 64 bytes, a List[f64] made at program.car:1:6\n";
    const std::string ws = "caracal: never freed: 1 block, 64 bytes, a List[i64] made at program.car:4:7\n";
    const std::string bs = "caracal: never freed: 1 block, 64 bytes, a List[u8] made at program.car:6:7\n";
    const std::string cs = "caracal: never freed: 1 block, 64 bytes, a List[i64] made at program.car:10:7\n";
    CHECK(run.errors.starts_with(v + ws + bs + cs));
    CHECK_EQUAL(run.exitCode, leakExitCode);
}

// `reserve` gives room for a total, `clear` empties a list and keeps its room, `shrinkToFit` gives back what isn't
// needed, an empty list's whole block (docs/design/lists.md). None settles a list waiting for its type. What is left is
// reported with the room it ends with: `xs`'s 5 f64s take a 48-byte block, `results`'s 10 an 80-byte one; `gone`'s
// block was given back, so its next is its first again.
TEST(aListsRoomIsReservedClearedAndShrunk) {
    const ProgramRun run = buildAndRun("listRoom", R"(xs := [1.0, 2.0]
xs.reserve(100)
for i in 0 ..< 3 do
    xs.append(i * 0.5)
print(xs.len(), xs[4])
xs.clear()
print(xs.len())
xs.append(7.5)
xs.shrinkToFit()
print(xs.len(), xs[0])
n: u8 = 5
xs.reserve(n)
results := []
results.reserve(10)
results.append(2.5)
print(results[0])
gone := [3, 4]
gone.clear()
gone.shrinkToFit()
print(gone.len())
gone.append(9)
print(gone[0])
)",
                                       {}, withoutFreeing());
    CHECK_EQUAL(run.output, "5 1.0\n0\n1 7.5\n2.5\n0\n9\n");
    const std::string xs = "caracal: never freed: 1 block, 48 bytes, a List[f64] made at program.car:1:7\n";
    const std::string results = "caracal: never freed: 1 block, 80 bytes, a List[f64] made at program.car:13:12\n";
    const std::string gone = "caracal: never freed: 1 block, 64 bytes, a List[i64] made at program.car:17:9\n";
    CHECK(run.errors.starts_with(xs + results + gone));
    CHECK_EQUAL(run.exitCode, leakExitCode);
}

// Running out of memory stops the program with the list's type, the size it needed and the stack (the user's rule,
// docs/design/heap.md): 10^15 f64s are 8 PB, more than any machine commits; 2^62 of them more bytes than a 64-bit
// number counts. A negative count stops it too.
TEST(aListThatCantGetItsRoomStopsTheProgram) {
    const ProgramRun huge = buildAndRun("listReserveHuge", R"(xs := [1.0]
xs.reserve(1000000000000000)
)");
    CHECK_EQUAL(huge.exitCode, runtimeErrorExitCode);
    CHECK(huge.errors.starts_with(runtimeError("out of memory: a List[f64] needed 8.0 PB", 2, 1)));

    const ProgramRun past = buildAndRun("listReservePast", R"(xs := [1.0]
xs.reserve(2^62)
)");
    CHECK_EQUAL(past.exitCode, runtimeErrorExitCode);
    CHECK(past.errors.starts_with(runtimeError("out of memory: a List[f64] needed 36.9 EB", 2, 1)));

    const ProgramRun negative = buildAndRun("listReserveNegative", R"(xs := [1.0]
n := -3
xs.reserve(n)
)");
    CHECK_EQUAL(negative.exitCode, runtimeErrorExitCode);
    CHECK(negative.errors.starts_with(
        runtimeError("`reserve` takes how many elements, 0 or more, but this is -3", 3, 1)));
}

// An empty list has no element to read.
TEST(anEmptyListHasNoPositions) {
    const ProgramRun run = buildAndRun("listEmptyIndex", R"(xs: List[f64] = []
print(xs[0])
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK(run.errors.starts_with(runtimeError("index 0 is out of range for a list of length 0", 2, 9)));
}

// A position out of range stops a change as it stops a read, nothing written.
TEST(changingAnElementOutOfRangeStopsTheProgram) {
    const ProgramRun run = buildAndRun("listChangePast", R"(xs := [1.0, 2.0, 3.0]
i := 3
xs[i] = 5.0
)");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK(run.errors.starts_with(runtimeError("index 3 is out of range for a list of length 3", 3, 3)));
}

namespace {

// The functions the program's module calls by name, and the libraries it imports.
struct Linked {
    std::vector<std::string> called;
    std::vector<std::string> libraries;
};

Linked linked(const std::string& source, bool checkedHeap) {
    const std::unique_ptr<FrontEnd> front = runFrontEnd(source);
    REQUIRE_EQUAL(front->collector.errorCount(), 0U);
    llvm::LLVMContext context;
    const lower::LoweredProgram program = lower::lowerProgram(front->program, front->files, front->names,
                                                              lower::Options{.checkedHeap = checkedHeap}, context);
    Linked result;
    for (const llvm::Function& function : *program.module) {
        if (function.isDeclaration() && !function.use_empty()) {
            result.called.push_back(function.getName().str());
        }
    }
    for (const lower::Import& import : program.imports) {
        if (!std::ranges::contains(result.libraries, import.library)) {
            result.libraries.emplace_back(import.library);
        }
    }
    return result;
}

bool has(const std::vector<std::string>& names, const std::string& name) {
    return std::ranges::contains(names, name);
}

} // namespace

// The heap is made at the start only by a program with lists, on ntdll's calls; a checked heap's calls, or the plain
// ones, as the setting says.
TEST(onlyAProgramWithListsMakesAHeap) {
    const Linked without = linked("print(1)\n", true);
    CHECK(!has(without.called, "caracalHeapStart"));
    CHECK(!has(without.libraries, "ntdll.dll"));

    const Linked checked = linked("xs := [1.0]\nprint(xs[0])\n", true);
    CHECK(has(checked.called, "caracalHeapStart"));
    CHECK(has(checked.called, "caracalAllocateChecked"));
    CHECK(!has(checked.called, "caracalAllocate"));
    CHECK(has(checked.called, "caracalReportLeaks"));
    CHECK(has(checked.libraries, "ntdll.dll"));

    const Linked plain = linked("xs := [1.0]\nprint(xs[0])\n", false);
    CHECK(has(plain.called, "caracalAllocate"));
    CHECK(!has(plain.called, "caracalAllocateChecked"));
    CHECK(!has(plain.called, "caracalReportLeaks"));
}

// The same program runs alike on either heap.
TEST(aPlainHeapRunsTheSame) {
    pipeline::Settings settings;
    settings.lower.checkedHeap = false;
    const Built built = buildWith("listPlainHeap", "xs := [1.5, 2.5]\nprint(xs[1] + xs[0])\n", settings);
    REQUIRE_EQUAL(built.messages, Lines{});
    const ProgramRun run = runProgram(built.executable);
    CHECK_EQUAL(run.output, "4.0\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);

    const Built empty =
        buildWith("listPlainHeapEmpty", "xs: List[f64] = []\nxs.append(1.5)\nprint(xs[0], xs.len())\n", settings);
    REQUIRE_EQUAL(empty.messages, Lines{});
    const ProgramRun emptyRun = runProgram(empty.executable);
    CHECK_EQUAL(emptyRun.output, "1.5 1\n");
    CHECK_EQUAL(emptyRun.errors, "");
    CHECK_EQUAL(emptyRun.exitCode, 0);
}

// An empty list asks the heap for nothing: no block is made for it.
TEST(anEmptyListMakesNoBlock) {
    const Linked checked = linked("xs: List[f64] = []\nprint(xs.len())\n", true);
    CHECK(has(checked.called, "caracalHeapStart"));
    CHECK(!has(checked.called, "caracalAllocateChecked"));
    const Linked plain = linked("xs: List[f64] = []\nprint(xs.len())\n", false);
    CHECK(!has(plain.called, "caracalAllocate"));
}

// Each list never freed, here all of them, as the program is built without freeing, is reported when the program ends:
// a line per place that made one, in source order whatever order the code runs in, then exit code 102
// (docs/design/heap.md). Its output comes first.
TEST(aLeakedListIsReportedWhenTheProgramEnds) {
    const ProgramRun run = buildAndRun("listLeak", R"(first() -> f64 :=
    ys := [2.0]
    return ys[0]
for k in 0 ..< 1000 do
    step := [k, 1]
xs := [1.0, 2.0, 3.0]
print(first() + xs[0])
)",
                                       {}, withoutFreeing());
    CHECK_EQUAL(run.output, "3.0\n");
    const std::string fromFirst = "caracal: never freed: 1 block, 64 bytes, a List[f64] made at program.car:2:11\n";
    const std::string fromLoop =
        "caracal: never freed: 1,000 blocks, 64,000 bytes in all, each a List[i64] made at program.car:5:13\n";
    const std::string fromScript = "caracal: never freed: 1 block, 64 bytes, a List[f64] made at program.car:6:7\n";
    const std::string hint = "caracal: run again with --set leakStacks=true to see the calls that made them\n";
    CHECK_EQUAL(run.errors, fromFirst + fromLoop + fromScript + hint);
    CHECK_EQUAL(run.exitCode, leakExitCode);
}

// With `leakStacks`, each leaking place also shows the calls that made its blocks, a line per place and stack, the
// stacks in source order (docs/design/heap.md); no line on how to see them.
TEST(leakStacksShowTheCallsThatMadeALeakedList) {
    pipeline::Settings settings = withoutFreeing();
    settings.lower.leakStacks = true;
    const Built built = buildWith("listLeakStacks", R"(make(k: i64) -> i64 :=
    ys := [k, 2]
    return ys[0]
step(k: i64) -> i64 := make(k)
total := 0
for k in 0 ..< 3 do
    total += step(k)
total += make(10)
print(total)
)",
                                  settings);
    REQUIRE_EQUAL(built.messages, Lines{});
    const ProgramRun run = runProgram(built.executable);
    CHECK_EQUAL(run.output, "13\n");
    CHECK_EQUAL(
        withoutFolder(run.errors, built.source),
        textLines(
            {"caracal: never freed: 3 blocks, 192 bytes in all, each a List[i64] made at " "program.car:2:11 in make",
             "called from program.car:4:24 in step", "called from program.car:7:14",
             "caracal: never freed: 1 block, 64 bytes, a List[i64] made at program.car:2:11 in make",
             "called from program.car:8:10"}));
    CHECK_EQUAL(run.exitCode, leakExitCode);
}

// A program with no lists has nothing to report, and ends with 0.
TEST(aProgramWithoutListsReportsNoLeaks) {
    const ProgramRun run = buildAndRun("noLeak", "print(1)\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// `caracal run` checks the heap and `caracal build` doesn't, before any `--set` (the user's choice,
// docs/design/heap.md).
TEST(runChecksTheHeapAndBuildDoesnt) {
    CHECK(driver::defaultSettings(driver::Command::Run).lower.checkedHeap);
    CHECK(!driver::defaultSettings(driver::Command::Build).lower.checkedHeap);
}
