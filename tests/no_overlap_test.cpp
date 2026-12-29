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

// LLVM is told that what a function is given by its address is reached no other way while it runs
// (docs/architecture/no-overlap.md): the first tests that it uses it, the others that it holds where a call is given
// one thing twice.

namespace {

// The most decimals read in one round of any innermost loop, a pair read at once counted as one.
int decimalsReadInARound(const std::string& source) {
    const std::unique_ptr<FrontEnd> front = runFrontEnd(source);
    REQUIRE_EQUAL(front->collector.errorCount(), 0U);
    llvm::LLVMContext context;
    const lower::LoweredProgram program =
        lower::lowerProgram(front->program, front->files, front->names, lower::Options{}, context);
    optimiseModule(*program.module);
    int most = 0;
    for (llvm::Function& function : *program.module) {
        if (function.isDeclaration() || !function.getName().starts_with("caracal.")) {
            continue;
        }
        const llvm::DominatorTree reaches(function);
        const llvm::LoopInfo loops(reaches);
        for (const llvm::Loop* loop : loops.getLoopsInPreorder()) {
            int read = 0;
            for (const llvm::BasicBlock* block : loop->blocks()) {
                for (const llvm::Instruction& instruction : *block) {
                    const auto* load = llvm::dyn_cast<llvm::LoadInst>(&instruction);
                    read += load != nullptr && load->getType()->isFPOrFPVectorTy() ? 1 : 0;
                }
            }
            most = loop->isInnermost() ? std::max(most, read) : most;
        }
    }
    return most;
}

const std::string big = R"(Big := struct
    a: f64
    b: f64
    c: f64
    d: f64
    e: f64
    n: i64

)";

} // namespace

// `q.b` is read once, not again after each change to `p`: with the three fields of `p` and `q.d`, five reads at most.
// From two lists, as in one LLVM sees by itself that `a` of one element never lies where `b` of another does.
TEST(whatOneStructHoldsIsReadOnceWhileAnotherChanges) {
    const int read = decimalsReadInARound(big + R"(pull(mut p: Big, mut q: Big) :=
    p.a += q.b
    p.c += q.b
    p.e += q.b
    q.d += 1.0

all: List[Big] = []
others: List[Big] = []
for i in 0 ..< 50 do
    all.append(Big(i, 2, 3, 4, 5, 6))
    others.append(Big(i, 2, 3, 4, 5, 6))
for i in 0 ..< 50 do pull(all[i], others[i])
print(all[3].a)
)");
    CHECK(read > 0);
    CHECK(read <= 5);
}

// A struct only looked at, beside a list that changes: `one.b` is read before the loop, not in it.
TEST(aLargeStructLookedAtIsReadOnceBesideAChangingList) {
    const int read = decimalsReadInARound(big + R"(scale(mut row: List[f64], one: Big) :=
    for i in 0 ..< row.len() do row[row.len() - 1 - i] = one.b

all: List[Big] = []
for i in 0 ..< 50 do all.append(Big(i, 2, 3, 4, 5, 6))
row: List[f64] = []
for i in 0 ..< 50 do row.append(1.0)
for i in 0 ..< 50 do scale(row, all[i])
print(row[3])
)");
    CHECK_EQUAL(read, 0);
}

TEST(aStructGivenBesideItsOwnListIsReadAsItWas) {
    CHECK_EQUAL(outputAtEveryLimit("structBesideItsList", big + R"(mix(mut all: List[Big], one: Big, k: i64) :=
    all[k].a += one.b
    all[k].b += one.a
    all[k].c += one.b
    all[k].n += one.n
    all[k].n += one.n

pull(mut p: Big, q: Big) :=
    p.a += q.b
    p.b += q.a
    p.c += q.b

both(mut p: Big, mut q: Big) :=
    p.a += q.b
    q.b += p.a
    p.c += q.b

trade(mut p: Big, mut q: Big) :=
    p, q = q, p

all := [Big(1, 2, 3, 4, 5, 6), Big(7, 8, 9, 10, 11, 12)]
for i in 0 ..< 2 do
    mix(all, all[i], i)
    mix(all, all[i], 1 - i)
    pull(all[i], all[i])
    pull(all[0], all[i])
both(all[0], all[1])
trade(all[0], all[1])
print(all[0])
print(all[1])
)"),
                std::string(R"(Big(a = 42.0, b = 159.0, c = 44.0, d = 10.0, e = 11.0, n = 144)
Big(a = 117.0, b = 75.0, c = 236.0, d = 4.0, e = 5.0, n = 306)
)"));
}

// A function value keeps its own copy of the struct the call changes: 2 * 1 + 10, not with the 5.0 written first.
TEST(aStructAFunctionKeptIsReadAsItWas) {
    CHECK_EQUAL(outputAtEveryLimit("structKeptByAFunction", big + R"(apply(f: f64 -> f64, mut s: Big) :=
    s.a = 5.0
    s.b = f(2.0) + s.a
    print(f(2.0), s.b)

s := Big(1, 2, 3, 4, 5, 6)
t := Big(10, 20, 30, 40, 50, 60)
apply(x => x * s.a + t.a, s)
)"),
                std::string("12.0 17.0\n"));
}

// The two places trade what they hold, not where they lie; a function calling itself hands both on.
TEST(twoListsTradedByAFunctionCallingItselfAreSeen) {
    CHECK_EQUAL(outputAtEveryLimit("listsTradedDeep", R"(spread(mut u: List[f64], mut v: List[f64], turns: i64) :=
    for i in 1 ..< u.len() - 1 do v[i] = 0.5 * (u[i - 1] + u[i + 1])
    u, v = v, u
    if turns > 1 then spread(u, v, turns - 1)

u := [0.0, 0.0, 8.0, 0.0, 0.0]
v := [0.0, 0.0, 0.0, 0.0, 0.0]
spread(u, v, 3)
print(u, v)
)"),
                std::string("[0.0, 2.0, 0.0, 2.0, 0.0] [0.0, 0.0, 4.0, 0.0, 0.0]\n"));
}
