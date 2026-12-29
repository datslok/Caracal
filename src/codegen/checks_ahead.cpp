#include "codegen/checks_ahead.h"

#include <llvm/ADT/PostOrderIterator.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/Analysis/ScalarEvolution.h>
#include <llvm/Analysis/ScalarEvolutionExpressions.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/MDBuilder.h>
#include <llvm/Transforms/Utils/BasicBlockUtils.h>
#include <llvm/Transforms/Utils/Cloning.h>
#include <llvm/Transforms/Utils/LCSSA.h>
#include <llvm/Transforms/Utils/LoopSimplify.h>
#include <llvm/Transforms/Utils/ScalarEvolutionExpander.h>

#include <optional>
#include <vector>

namespace codegen {

namespace {

using llvm::SCEV;

// A branch out of the loop to a run-time error.
struct Check {
    llvm::CondBrInst* branch = nullptr;
    bool passesWhenTrue = false;
};

// Where a loop that isn't stopped ends: `rounds`, counted from 0, is the round it is left in, by `block` at the latest.
struct Ending {
    const llvm::BasicBlock* block = nullptr;
    const SCEV* rounds = nullptr;
};

// What has to hold before the loop for a check to pass in every round, all of it worked out from what is known there.
struct Asked {
    Check check;
    // Set for a check standing after the loop's own end: with no rounds it isn't reached, whatever `less` says.
    const SCEV* unlessNone = nullptr;
    // `below < limit`, both unsigned.
    struct Less {
        const SCEV* below;
        const SCEV* limit;
    };
    std::vector<Less> less;
};

class ChecksAhead {
public:
    ChecksAhead(llvm::Function& function, llvm::FunctionAnalysisManager& analyses, int largest)
        : function(function), loops(analyses.getResult<llvm::LoopAnalysis>(function)),
          tree(analyses.getResult<llvm::DominatorTreeAnalysis>(function)),
          evolution(analyses.getResult<llvm::ScalarEvolutionAnalysis>(function)), largest(largest) {}

    bool run() {
        std::vector<llvm::Loop*> innermost;
        for (llvm::Loop* loop : loops.getLoopsInPreorder()) {
            if (loop->isInnermost()) {
                innermost.push_back(loop);
            }
        }
        bool changed = false;
        for (llvm::Loop* loop : innermost) {
            changed |= askAhead(*loop);
        }
        return changed;
    }

private:
    llvm::Function& function;
    llvm::LoopInfo& loops;
    llvm::DominatorTree& tree;
    llvm::ScalarEvolution& evolution;
    int largest;

    bool askAhead(llvm::Loop& loop);
    bool canCopy(const llvm::Loop& loop) const;
    std::vector<Check> checksOf(const llvm::Loop& loop) const;
    std::optional<Ending> endingOf(const llvm::Loop& loop) const;
    Asked whatToAsk(const llvm::Loop& loop, const Check& check, const Ending& ending) const;
    std::vector<Asked::Less> passes(const llvm::Loop& loop, const Check& check, const SCEV* lastRound) const;
    std::vector<Asked::Less> fits(const llvm::SCEVAddRecExpr* moving, const SCEV* length, const SCEV* lastRound) const;
    llvm::Value* holds(const Asked& asked, llvm::SCEVExpander& expander, llvm::Instruction* before) const;
    llvm::Value* allHold(const std::vector<Asked>& asked, llvm::SCEVExpander& expander,
                         llvm::Instruction* before) const;
    void copyUnchecked(llvm::Loop& loop, const std::vector<Asked>& asked, llvm::Value* allFit);
    void joinExits(llvm::Loop& loop, const llvm::ValueToValueMapTy& copies);
    void moveBelow(const llvm::Loop& loop, llvm::BasicBlock* fork);
};

bool ChecksAhead::canCopy(const llvm::Loop& loop) const {
    if (!loop.isLoopSimplifyForm() || !loop.isSafeToClone() || !loop.isLCSSAForm(tree)) {
        return false;
    }
    std::size_t size = 0;
    for (const llvm::BasicBlock* block : loop.blocks()) {
        size += block->size();
    }
    return size <= static_cast<std::size_t>(largest);
}

std::vector<Check> ChecksAhead::checksOf(const llvm::Loop& loop) const {
    std::vector<Check> checks;
    for (llvm::BasicBlock* block : loop.blocks()) {
        auto* branch = llvm::dyn_cast<llvm::CondBrInst>(block->getTerminator());
        if (!branch) {
            continue;
        }
        const bool staysWhenTrue = loop.contains(branch->getSuccessor(0));
        const llvm::BasicBlock* left = branch->getSuccessor(staysWhenTrue ? 1 : 0);
        if (staysWhenTrue != loop.contains(branch->getSuccessor(1)) &&
            llvm::IsBlockFollowedByDeoptOrUnreachable(left)) {
            checks.push_back({.branch = branch, .passesWhenTrue = staysWhenTrue});
        }
    }
    return checks;
}

// A loop may have several ends, a `break` among them; any one that is counted says how many rounds there are at most.
std::optional<Ending> ChecksAhead::endingOf(const llvm::Loop& loop) const {
    llvm::SmallVector<llvm::BasicBlock*> leaving;
    loop.getExitingBlocks(leaving);
    for (const llvm::BasicBlock* block : leaving) {
        const bool isCheck = llvm::any_of(llvm::successors(block), [&](const llvm::BasicBlock* next) {
            return !loop.contains(next) && llvm::IsBlockFollowedByDeoptOrUnreachable(next);
        });
        const SCEV* rounds = evolution.getExitCount(&loop, block);
        if (!isCheck && !llvm::isa<llvm::SCEVCouldNotCompute>(rounds)) {
            return Ending{.block = block, .rounds = rounds};
        }
    }
    return std::nullopt;
}

/*
 * An index moving by the same step is below the length in every round if the first and the last are, as the others lie
 * between them. That holds only while no step wraps round, so the way walked must be at most the largest i64: started
 * inside the list, it then can't come back into it from the other side. Nothing where the step isn't a written number.
 */
std::vector<Asked::Less> ChecksAhead::fits(const llvm::SCEVAddRecExpr* moving, const SCEV* length,
                                           const SCEV* lastRound) const {
    llvm::Type* type = moving->getType();
    const unsigned bits = type->getIntegerBitWidth();
    const auto constant = [&](const llvm::APInt& value) { return evolution.getConstant(value); };
    const llvm::APInt pastLargest = llvm::APInt::getSignedMinValue(bits);
    const auto* step = llvm::dyn_cast<llvm::SCEVConstant>(moving->getOperand(1));
    if (!moving->isAffine() || !step || lastRound->getType()->getIntegerBitWidth() > bits) {
        return {};
    }
    const llvm::APInt size = step->getAPInt().abs();
    const SCEV* walked = evolution.getNoopOrZeroExtend(lastRound, type);
    return {{.below = walked, .limit = constant((pastLargest - 1).udiv(size) + 1)},
            {.below = length, .limit = constant(pastLargest)},
            {.below = moving->getStart(), .limit = length},
            {.below = moving->evaluateAtIteration(walked, evolution), .limit = length}};
}

// What has to hold for the check to pass up to that round; nothing where it can't be asked ahead.
std::vector<Asked::Less> ChecksAhead::passes(const llvm::Loop& loop, const Check& check, const SCEV* lastRound) const {
    const SCEV* stopsIn = evolution.getExitCount(&loop, check.branch->getParent());
    if (!llvm::isa<llvm::SCEVCouldNotCompute>(stopsIn)) {
        llvm::Type* wide = evolution.getWiderType(stopsIn->getType(), lastRound->getType());
        return {{.below = evolution.getNoopOrZeroExtend(lastRound, wide),
                 .limit = evolution.getNoopOrZeroExtend(stopsIn, wide)}};
    }
    const auto* compare = llvm::dyn_cast<llvm::ICmpInst>(check.branch->getCondition());
    if (!compare || !compare->getOperand(0)->getType()->isIntegerTy()) {
        return {};
    }
    llvm::CmpInst::Predicate sign = check.passesWhenTrue ? compare->getPredicate() : compare->getInversePredicate();
    const SCEV* index = evolution.getSCEV(compare->getOperand(0));
    const SCEV* length = evolution.getSCEV(compare->getOperand(1));
    if (sign == llvm::CmpInst::ICMP_UGT) {
        std::swap(index, length);
        sign = llvm::CmpInst::ICMP_ULT;
    }
    if (sign != llvm::CmpInst::ICMP_ULT || !evolution.isLoopInvariant(length, &loop)) {
        return {};
    }
    // Moved by an outer loop alone, say, it stays the same in this one.
    if (evolution.isLoopInvariant(index, &loop)) {
        return {{.below = index, .limit = length}};
    }
    const auto* moving = llvm::dyn_cast<llvm::SCEVAddRecExpr>(index);
    if (!moving || moving->getLoop() != &loop) {
        return {};
    }
    return fits(moving, length, lastRound);
}

// LLVM often moves a loop's first check in front of it, so the next round's stands after the loop's own end and isn't
// reached in the last round.
Asked ChecksAhead::whatToAsk(const llvm::Loop& loop, const Check& check, const Ending& ending) const {
    const llvm::BasicBlock* block = check.branch->getParent();
    if (!tree.dominates(ending.block, block)) {
        return {.check = check, .less = passes(loop, check, ending.rounds)};
    }
    const SCEV* before = evolution.getMinusSCEV(ending.rounds, evolution.getOne(ending.rounds->getType()));
    return {.check = check, .unlessNone = ending.rounds, .less = passes(loop, check, before)};
}

llvm::Value* ChecksAhead::holds(const Asked& asked, llvm::SCEVExpander& expander, llvm::Instruction* before) const {
    llvm::IRBuilder<> builder(before);
    llvm::Value* all = builder.getTrue();
    for (const Asked::Less& less : asked.less) {
        if (evolution.isKnownPredicate(llvm::CmpInst::ICMP_ULT, less.below, less.limit)) {
            continue;
        }
        llvm::Value* below = expander.expandCodeFor(less.below, less.below->getType(), before);
        llvm::Value* limit = expander.expandCodeFor(less.limit, less.limit->getType(), before);
        all = builder.CreateAnd(all, builder.CreateICmpULT(below, limit));
    }
    if (!asked.unlessNone || evolution.isKnownNonZero(asked.unlessNone)) {
        return all;
    }
    llvm::Value* rounds = expander.expandCodeFor(asked.unlessNone, asked.unlessNone->getType(), before);
    return builder.CreateOr(all, builder.CreateIsNull(rounds));
}

// One flag, true where every check passes in every round.
llvm::Value* ChecksAhead::allHold(const std::vector<Asked>& asked, llvm::SCEVExpander& expander,
                                  llvm::Instruction* before) const {
    llvm::Value* all = llvm::ConstantInt::getTrue(function.getContext());
    for (const Asked& one : asked) {
        llvm::Value* passes = holds(one, expander, before);
        all = llvm::IRBuilder<>(before).CreateAnd(all, passes);
    }
    return all;
}

// What the loop gives to the code after it now comes from either copy.
void ChecksAhead::joinExits(llvm::Loop& loop, const llvm::ValueToValueMapTy& copies) {
    llvm::SmallVector<llvm::BasicBlock*> exits;
    loop.getUniqueExitBlocks(exits);
    for (llvm::BasicBlock* exit : exits) {
        for (llvm::PHINode& phi : exit->phis()) {
            const unsigned count = phi.getNumIncomingValues();
            for (unsigned which = 0; which < count; ++which) {
                llvm::Value* value = phi.getIncomingValue(which);
                llvm::Value* copy = copies.lookup(value);
                phi.addIncoming(copy ? copy : value,
                                llvm::cast<llvm::BasicBlock>(copies.lookup(phi.getIncomingBlock(which))));
            }
            evolution.forgetLcssaPhiWithNewPredecessor(&loop, &phi);
        }
    }
}

// Blocks after the loop that only it led to are now reached from the fork, by either copy.
void ChecksAhead::moveBelow(const llvm::Loop& loop, llvm::BasicBlock* fork) {
    std::vector<llvm::BasicBlock*> after;
    for (llvm::BasicBlock* block : loop.blocks()) {
        for (const llvm::DomTreeNode* below : tree.getNode(block)->children()) {
            if (!loop.contains(below->getBlock())) {
                after.push_back(below->getBlock());
            }
        }
    }
    for (llvm::BasicBlock* block : after) {
        tree.changeImmediateDominator(block, fork);
    }
}

void ChecksAhead::copyUnchecked(llvm::Loop& loop, const std::vector<Asked>& asked, llvm::Value* allFit) {
    llvm::BasicBlock* fork = loop.getLoopPreheader();
    llvm::BasicBlock* checkedStart = llvm::SplitBlock(fork, fork->getTerminator(), &tree, &loops);
    llvm::ValueToValueMapTy copies;
    llvm::SmallVector<llvm::BasicBlock*> blocks;
    llvm::cloneLoopWithPreheader(checkedStart, fork, &loop, copies, ".unchecked", &loops, &tree, blocks);
    llvm::remapInstructionsInBlocks(blocks, copies);
    joinExits(loop, copies);
    moveBelow(loop, fork);
    evolution.forgetBlockAndLoopDispositions();

    llvm::LLVMContext& context = function.getContext();
    for (const Asked& one : asked) {
        auto* copy = llvm::cast<llvm::CondBrInst>(copies.lookup(one.check.branch));
        copy->setCondition(llvm::ConstantInt::getBool(context, one.check.passesWhenTrue));
    }
    auto* uncheckedStart = llvm::cast<llvm::BasicBlock>(copies.lookup(checkedStart));
    fork->getTerminator()->eraseFromParent();
    llvm::IRBuilder<> builder(fork);
    builder.CreateCondBr(allFit, uncheckedStart, checkedStart, llvm::MDBuilder(context).createLikelyBranchWeights());
}

bool ChecksAhead::askAhead(llvm::Loop& loop) {
    const std::vector<Check> checks = checksOf(loop);
    if (checks.empty() || !canCopy(loop)) {
        return false;
    }
    const std::optional<Ending> ending = endingOf(loop);
    if (!ending) {
        return false;
    }
    llvm::Instruction* before = loop.getLoopPreheader()->getTerminator();
    llvm::SCEVExpander expander(evolution, "ahead");
    if (!expander.isSafeToExpandAt(ending->rounds, before)) {
        return false;
    }
    std::vector<Asked> asked;
    for (const Check& check : checks) {
        Asked one = whatToAsk(loop, check, *ending);
        const bool isKnownBefore = llvm::all_of(one.less, [&](const Asked::Less& less) {
            return expander.isSafeToExpandAt(less.below, before) && expander.isSafeToExpandAt(less.limit, before);
        });
        if (!one.less.empty() && isKnownBefore) {
            asked.push_back(std::move(one));
        }
    }
    if (asked.empty()) {
        return false;
    }
    llvm::SCEVExpanderCleaner unused(expander);
    llvm::Value* allFit = allHold(asked, expander, before);
    // Known to fail: the copy would never run.
    if (llvm::isa<llvm::ConstantInt>(allFit) && llvm::cast<llvm::ConstantInt>(allFit)->isZero()) {
        return false;
    }
    unused.markResultUsed();
    copyUnchecked(loop, asked, allFit);
    return true;
}

struct ChecksAheadPass : llvm::PassInfoMixin<ChecksAheadPass> {
    int largest;

    explicit ChecksAheadPass(int largest) : largest(largest) {}

    llvm::PreservedAnalyses run(llvm::Function& function, llvm::FunctionAnalysisManager& analyses) const {
        if (!ChecksAhead(function, analyses, largest).run()) {
            return llvm::PreservedAnalyses::all();
        }
        llvm::PreservedAnalyses kept;
        kept.preserve<llvm::LoopAnalysis>();
        kept.preserve<llvm::DominatorTreeAnalysis>();
        kept.preserve<llvm::ScalarEvolutionAnalysis>();
        return kept;
    }
};

} // namespace

void askChecksAhead(llvm::PassBuilder& builder, const Options& options) {
    if (!options.checkLoopsAhead) {
        return;
    }
    const int largest = options.largestLoopCopied;
    builder.registerOptimizerEarlyEPCallback(
        [largest](llvm::ModulePassManager& passes, llvm::OptimizationLevel level, llvm::ThinOrFullLTOPhase) {
            if (level == llvm::OptimizationLevel::O0) {
                return;
            }
            llvm::FunctionPassManager functions;
            functions.addPass(llvm::LoopSimplifyPass());
            functions.addPass(llvm::LCSSAPass());
            functions.addPass(ChecksAheadPass(largest));
            passes.addPass(llvm::createModuleToFunctionPassAdaptor(std::move(functions)));
        });
}

} // namespace codegen
