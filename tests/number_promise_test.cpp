#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"
#include "lower/lower.h"
#include "optimise_helpers.h"

#include <llvm/Analysis/LoopInfo.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>

#include <algorithm>
#include <string>

// LLVM is told that writing a number never changes a list's address or length (docs/architecture/number-promise.md):
// the first test that it uses it, the others that it holds wherever a program changes both.

namespace {

// Each inner loop changes only numbers, a row's or those of a struct and its list.
const std::string onlyNumbersChange = R"(Ship := struct
    id: i64
    points: List[f64]

halve(mut grid: List[List[f64]]) :=
    for row in mut grid do
        for i in 0 ..< row.len() do
            row[i] = row[i] * 0.5 + 1.0

count(mut ship: Ship) :=
    for i in 0 ..< ship.points.len() do
        ship.points[i] = ship.points[i] + 1.0
        ship.id += 1

grid := []
ship := Ship(1, [])
for j in 0 .. 99 do
    row := []
    for i in 0 .. j do
        row.append(i * 0.5 + j)
    ship.points.append(row[last])
    grid.append(row)
halve(grid)
count(ship)
print(grid)
print(ship)
)";

struct InnerLoops {
    // Those that both read and write decimals.
    int count = 0;
    int addressesRead = 0;
};

InnerLoops innerLoopsOf(llvm::Module& module) {
    InnerLoops found;
    for (llvm::Function& function : module) {
        if (function.isDeclaration() || !function.getName().starts_with("caracal.")) {
            continue;
        }
        llvm::DominatorTree reaches(function);
        const llvm::LoopInfo loops(reaches);
        for (const llvm::Loop* loop : loops.getLoopsInPreorder()) {
            int written = 0;
            int read = 0;
            int addresses = 0;
            for (const llvm::BasicBlock* block : loop->blocks()) {
                for (const llvm::Instruction& instruction : *block) {
                    const auto* store = llvm::dyn_cast<llvm::StoreInst>(&instruction);
                    const auto* load = llvm::dyn_cast<llvm::LoadInst>(&instruction);
                    written += store != nullptr && store->getValueOperand()->getType()->isFPOrFPVectorTy() ? 1 : 0;
                    read += load != nullptr && load->getType()->isFPOrFPVectorTy() ? 1 : 0;
                    addresses += load != nullptr && load->getType()->isPointerTy() ? 1 : 0;
                }
            }
            if (loop->isInnermost() && written > 0 && read > 0) {
                ++found.count;
                found.addressesRead += addresses;
            }
        }
    }
    return found;
}

} // namespace

TEST(aLoopWritingNumbersReadsNoListsAddressAgain) {
    const std::unique_ptr<FrontEnd> front = runFrontEnd(onlyNumbersChange);
    REQUIRE_EQUAL(front->collector.errorCount(), 0U);
    llvm::LLVMContext context;
    const lower::LoweredProgram program =
        lower::lowerProgram(front->program, front->files, front->names, lower::Options{}, context);
    optimiseModule(*program.module);
    const InnerLoops loops = innerLoopsOf(*program.module);
    CHECK(loops.count > 0);
    CHECK_EQUAL(loops.addressesRead, 0);
}

TEST(rowsChangedInALoopWritingNumbersAreSeen) {
    const ProgramRun run = buildAndRun("rowsChangedAmongNumbers", R"(grid := [[1.0, 2.0], [3.0, 4.0], [5.0, 6.0]]
other := [[10.0, 20.0], [30.0, 40.0], [50.0, 60.0]]
counts := [2, 2, 2]
for turn in 1 .. 4 do
    for i in 0 .. 2 do
        grid[i][0] = grid[i][1] + turn
        counts[i] = 7
        grid[i], other[i] = other[i], grid[i]
        grid[i][1] = grid[i][0] * 2
        grid[i].append(1.0 * grid[i].len())
        counts[i] = grid[i].len()
        other[2 - i] = [1.0 * turn, 1.0 * i]
        other[2 - i][1] = other[2 - i][0] + grid[i][last]
print(grid)
print(other)
print(counts)
)");
    CHECK_EQUAL(run.exitCode, 0);
    CHECK_EQUAL(run.output, std::string(R"([[3.0, 6.0, 2.0], [3.0, 6.0, 2.0], [4.0, 8.0, 2.0]]
[[4.0, 6.0], [4.0, 6.0], [10.0, 6.0, 2.0]]
[3, 3, 3]
)"));
}

TEST(aStructsNumbersAndListsChangeTogether) {
    const ProgramRun run = buildAndRun("structsOfBoth", R"(Small := struct
    size: i64
    points: List[i64]

Big := struct
    size: i64
    points: List[i64]
    rows: List[List[i64]]
    ready: bool

total := 0
smalls := [Small(1, [1]), Small(2, [2, 3])]
bigs := [Big(1, [1], [[1]], false), Big(2, [2, 3], [[2], [3, 4]], true)]
for turn in 1 .. 5 do
    for i in 0 .. 1 do
        total += smalls[i].points[last] + bigs[i].rows[last][0]
        smalls[i] = Small(turn, [turn, total, i])
        smalls[i].points[0] += smalls[i].points.len()
        total += smalls[i].points[0] + smalls[i].size
        bigs[i].size = smalls[i].points[1]
        bigs[i].points = [bigs[i].size, turn]
        bigs[i].points[1] += bigs[i].points.len()
        bigs[i].rows.append([bigs[i].points[1], total])
        bigs[i].rows[0][0] = bigs[i].rows.len()
        total += (bigs[i].rows[last][1] % 100) + bigs[i].rows[0][0]
    smalls[0], smalls[1] = smalls[1], smalls[0]
    bigs[0], bigs[1] = bigs[1], bigs[0]
print(total)
for small in smalls do
    print(small.size, small.points[0], small.points[1], small.points[2])
for big in bigs do
    print(big.size, big.points[0], big.points[1], big.ready)
    print(big.rows)
)");
    CHECK_EQUAL(run.exitCode, 0);
    CHECK_EQUAL(run.output, std::string(R"(617
5 8 542 1
5 8 452 0
542 542 7 true
[[7], [3, 4], [3, 27], [4, 68], [5, 251], [6, 324], [7, 555]]
452 452 7 false
[[6], [3, 7], [4, 150], [5, 217], [6, 370], [7, 465]]
)"));
}

// A swap writes both structs whole, with no call between, so a promise that a struct is only numbers, or only a list,
// would keep what was read before it. The small one is copied as its numbers, the large one by its address.
TEST(aStructSwappedIsReadAgain) {
    const ProgramRun run = buildAndRun("structsSwapped", R"(Small := struct
    size: i64
    points: List[i64]

Large := struct
    size: i64
    points: List[i64]
    corners: (i64, i64, i64, i64)

swapSmall(mut ships: List[Small]) :=
    before := ships[0].size * 1000 + ships[0].points.len() * 100
    ships[0], ships[1] = ships[1], ships[0]
    return before + ships[0].size * 10 + ships[0].points.len()

swapLarge(mut ships: List[Large]) :=
    before := ships[0].size * 1000 + ships[0].points.len() * 100
    ships[0], ships[1] = ships[1], ships[0]
    return before + ships[0].size * 10 + ships[0].points.len()

smalls := [Small(1, [0, 0, 0]), Small(2, [0, 0, 0, 0])]
print(swapSmall(smalls))
larges := [Large(5, [0, 0, 0, 0, 0, 0], (1, 2, 3, 4)), Large(7, [0], (5, 6, 7, 8))]
print(swapLarge(larges))
)");
    CHECK_EQUAL(run.exitCode, 0);
    CHECK_EQUAL(run.output, std::string("1324\n5671\n"));
}

// A freed block comes back for a list of another type, so what were numbers become addresses.
TEST(aBlockUsedAgainForAnotherTypeIsRead) {
    const ProgramRun run = buildAndRun("blockUsedAgain", R"(total := 0
for turn in 1 .. 200 do
    numbers := [turn, turn + 1, turn + 2]
    numbers[1] += numbers[0]
    total += numbers[1]
    rows := [[numbers[2]]]
    rows[0][0] += turn
    total += rows[0][0]
    lengths := [rows.len(), rows[0].len(), total % 7]
    total += lengths[0] + lengths[1] + lengths[2]
print(total)
)");
    CHECK_EQUAL(run.exitCode, 0);
    CHECK_EQUAL(run.output, std::string(R"(82003
)"));
}

// Each number type is a kind of memory of its own, a struct or tuple written whole is all of them: promised to be only
// one, what was read of the others before the swap would be kept.
TEST(numbersOfEveryTypeSwappedWholeAreReadAgain) {
    CHECK_EQUAL(outputAtEveryLimit("numbersSwappedWhole", R"(Small := struct
    a: f64
    n: i64

Large := struct
    a: f64
    n: i64
    b: f32
    k: u8
    ready: bool
    c: f64
    m: i32

swapSmall(mut xs: List[Small]) :=
    a, n := xs[0].a, xs[0].n
    xs[0], xs[1] = xs[1], xs[0]
    print(a, n, xs[0].a, xs[0].n)

swapLarge(mut xs: List[Large]) :=
    a, n, b, k, ready, m := xs[0].a, xs[0].n, xs[0].b, xs[0].k, xs[0].ready, xs[0].m
    xs[0], xs[1] = xs[1], xs[0]
    print(a, n, b, k, ready, m)
    a, n, b, k, ready, m = xs[0].a, xs[0].n, xs[0].b, xs[0].k, xs[0].ready, xs[0].m
    print(a, n, b, k, ready, m)

# Each number written alone between two reads of the whole.
partly(mut xs: List[Large]) :=
    first := xs[1]
    xs[1].n += 1
    xs[1].a += 0.5
    xs[1].ready = not xs[1].ready
    xs[1].k += 1
    second := xs[1]
    print(first.n, first.a, first.ready, first.k, second.n, second.a, second.ready, second.k)

swapPairs(mut xs: List[(i64, f64)]) :=
    n, a := xs[0][0], xs[0][1]
    xs[0], xs[1] = xs[1], xs[0]
    print(n, a, xs[0][0], xs[0][1])

smalls := [Small(1, 3), Small(2, 4)]
swapSmall(smalls)
larges := [Large(1, 2, 3, 4, true, 5, 6), Large(7, 8, 9, 10, false, 11, 12)]
swapLarge(larges)
partly(larges)
pairs := [(1, 0.5), (2, 1.5)]
swapPairs(pairs)
)"),
                std::string(R"(1.0 3 2.0 4
1.0 2 3.0 4 true 6
7.0 8 9.0 10 false 12
2 1.0 true 4 3 1.5 false 5
1 0.5 2 1.5
)"));
}

// The freed block of one number type comes back for the next.
TEST(aBlockUsedAgainForAnotherNumberTypeIsRead) {
    CHECK_EQUAL(outputAtEveryLimit("blockOfAnotherNumber", R"(total := 0.0
count := 0
for turn in 1 .. 200 do
    decimals := [turn * 0.5, turn * 0.25, 1.0]
    decimals[1] += decimals[0]
    total += decimals[1]
    whole := [turn, turn + 1, turn % 3]
    whole[1] += whole[2]
    count += whole[1]
    flags := [turn % 2 == 0, turn % 3 == 0]
    flags[0] = not flags[1]
    if flags[0] then count += 1
    again := [total, 2.0, 0.5]
    again[2] += again[1]
    total += again[2]
print(total, count)
)"),
                std::string("15575.0 20635\n"));
}
