#include "codegen/checks_ahead.h"

#include <llvm/Analysis/AliasAnalysis.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/Analysis/LoopIterator.h>
#include <llvm/Analysis/ScalarEvolution.h>
#include <llvm/Analysis/ScalarEvolutionExpressions.h>
#include <llvm/Analysis/ValueTracking.h>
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
    std::optional<Check> check; // none: only that the loop has a round
    // Set for a check standing after the loop's own end: with no rounds it isn't reached, whatever `less` says.
    const SCEV* unlessNone = nullptr;
    // `below < limit`, both unsigned.
    struct Less {
        const SCEV* below;
        const SCEV* limit;
    };
    std::vector<Less> less;
};

// A read giving the same in every round, a row's length or address say, so it can be done once before the loop.
struct Read {
    llvm::LoadInst* load = nullptr;
    std::size_t after = 0; // how many of the questions must have been answered yes first
};

// What is asked and read before a loop, in the order of the loop's first round.
struct Front {
    std::vector<Asked> asked;
    std::vector<Read> reads;

    bool isRead(const llvm::Instruction* instruction) const {
        return llvm::any_of(reads, [&](const Read& read) { return read.load == instruction; });
    }
};

class ChecksAhead {
public:
    ChecksAhead(llvm::Function& function, llvm::FunctionAnalysisManager& analyses, int largest)
        : function(function), loops(analyses.getResult<llvm::LoopAnalysis>(function)),
          tree(analyses.getResult<llvm::DominatorTreeAnalysis>(function)),
          evolution(analyses.getResult<llvm::ScalarEvolutionAnalysis>(function)),
          aliases(analyses.getResult<llvm::AAManager>(function)), largest(largest) {}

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
    llvm::AAResults& aliases;
    int largest;

    bool askAhead(llvm::Loop& loop);
    bool canCopy(const llvm::Loop& loop) const;
    std::optional<Check> checkIn(const llvm::Loop& loop, llvm::BasicBlock& block) const;
    std::optional<Ending> endingOf(const llvm::Loop& loop) const;
    bool isChanged(const llvm::Loop& loop, const llvm::LoadInst& load) const;
    bool isKnownAhead(const llvm::Loop& loop, const SCEV* value, const Front& front) const;
    bool canReadAhead(const llvm::Loop& loop, llvm::Instruction& instruction, const Front& front) const;
    Front whatToDoAhead(llvm::Loop& loop, const Ending& ending) const;
    Asked whatToAsk(const llvm::Loop& loop, const Check& check, const Ending& ending, const Front& front) const;
    std::vector<Asked::Less> passes(const llvm::Loop& loop, const Check& check, const SCEV* lastRound,
                                    const Front& front) const;
    std::vector<Asked::Less> fits(const llvm::SCEVAddRecExpr* moving, const SCEV* length, const SCEV* lastRound) const;
    bool isKnownToFail(const Asked& asked) const;
    llvm::Value* holds(const Asked& asked, llvm::SCEVExpander& expander, llvm::ValueToSCEVMapTy& known,
                       llvm::Instruction* before) const;
    void copyUnchecked(llvm::Loop& loop, const Front& front);
    void leaveOut(const Check& check, const llvm::ValueToValueMapTy& copies);
    void askInFront(const Front& front, llvm::BasicBlock* fork, llvm::BasicBlock* checkedStart,
                    const llvm::ValueToValueMapTy& copies);
    llvm::BasicBlock* goOnIf(llvm::Value* all, llvm::BasicBlock* at, llvm::BasicBlock* uncheckedStart,
                             llvm::BasicBlock* checkedStart);
    void readInFront(llvm::LoadInst& load, llvm::SCEVExpander& expander, llvm::ValueToSCEVMapTy& known,
                     llvm::Instruction* before, const llvm::ValueToValueMapTy& copies);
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

std::optional<Check> ChecksAhead::checkIn(const llvm::Loop& loop, llvm::BasicBlock& block) const {
    auto* branch = llvm::dyn_cast<llvm::CondBrInst>(block.getTerminator());
    if (!branch) {
        return std::nullopt;
    }
    const bool staysWhenTrue = loop.contains(branch->getSuccessor(0));
    const llvm::BasicBlock* left = branch->getSuccessor(staysWhenTrue ? 1 : 0);
    if (staysWhenTrue == loop.contains(branch->getSuccessor(1)) || !llvm::IsBlockFollowedByDeoptOrUnreachable(left)) {
        return std::nullopt;
    }
    return Check{.branch = branch, .passesWhenTrue = staysWhenTrue};
}

// A loop may have several ends, a `break` among them; any one that is counted says how many rounds there are at most.
std::optional<Ending> ChecksAhead::endingOf(const llvm::Loop& loop) const {
    llvm::SmallVector<llvm::BasicBlock*> leaving;
    loop.getExitingBlocks(leaving);
    for (llvm::BasicBlock* block : leaving) {
        const SCEV* rounds = evolution.getExitCount(&loop, block);
        if (!checkIn(loop, *block) && !llvm::isa<llvm::SCEVCouldNotCompute>(rounds)) {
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

bool ChecksAhead::isChanged(const llvm::Loop& loop, const llvm::LoadInst& load) const {
    const llvm::MemoryLocation place = llvm::MemoryLocation::get(&load);
    return llvm::any_of(loop.blocks(), [&](const llvm::BasicBlock* block) {
        return llvm::any_of(*block, [&](const llvm::Instruction& instruction) {
            return instruction.mayWriteToMemory() && llvm::isModSet(aliases.getModRefInfo(&instruction, place));
        });
    });
}

// Whether it is the same in every round and made only of what is there before the loop or read there.
bool ChecksAhead::isKnownAhead(const llvm::Loop& loop, const SCEV* value, const Front& front) const {
    const llvm::Instruction* before = loop.getLoopPreheader()->getTerminator();
    return !llvm::SCEVExprContains(value, [&](const SCEV* part) {
        if (const auto* moving = llvm::dyn_cast<llvm::SCEVAddRecExpr>(part)) {
            return moving->getLoop() == &loop || !moving->getLoop()->contains(&loop);
        }
        const auto* unknown = llvm::dyn_cast<llvm::SCEVUnknown>(part);
        const auto* made = unknown ? llvm::dyn_cast<llvm::Instruction>(unknown->getValue()) : nullptr;
        return made && !tree.dominates(made, before) && !front.isRead(made);
    });
}

// Only for an instruction the first round is sure to reach: then what it reads is there before the loop too.
bool ChecksAhead::canReadAhead(const llvm::Loop& loop, llvm::Instruction& instruction, const Front& front) const {
    auto* load = llvm::dyn_cast<llvm::LoadInst>(&instruction);
    if (!load || !load->isSimple()) {
        return false;
    }
    const SCEV* place = evolution.getSCEV(load->getPointerOperand());
    return isKnownAhead(loop, place, front) && !isChanged(loop, *load);
}

// What has to hold for the check to pass up to that round; nothing where it can't be asked ahead.
std::vector<Asked::Less> ChecksAhead::passes(const llvm::Loop& loop, const Check& check, const SCEV* lastRound,
                                             const Front& front) const {
    const SCEV* stopsIn = evolution.getExitCount(&loop, check.branch->getParent());
    if (!llvm::isa<llvm::SCEVCouldNotCompute>(stopsIn)) {
        llvm::Type* wide = evolution.getWiderType(stopsIn->getType(), lastRound->getType());
        return {{.below = evolution.getNoopOrZeroExtend(lastRound, wide),
                 .limit = evolution.getNoopOrZeroExtend(stopsIn, wide)}};
    }
    // LLVM may have answered it before the loop, and only the branch is left.
    const SCEV* answer = evolution.getSCEV(check.branch->getCondition());
    if (isKnownAhead(loop, answer, front)) {
        if (check.passesWhenTrue) {
            return {{.below = evolution.getZero(answer->getType()), .limit = answer}};
        }
        return {{.below = answer, .limit = evolution.getOne(answer->getType())}};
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
    // How LLVM writes that index 0 is below a length.
    if (sign == llvm::CmpInst::ICMP_NE && length->isZero()) {
        std::swap(index, length);
        sign = llvm::CmpInst::ICMP_ULT;
    }
    if (sign != llvm::CmpInst::ICMP_ULT || !isKnownAhead(loop, length, front)) {
        return {};
    }
    // Moved by an outer loop alone, say, it stays the same in this one.
    if (isKnownAhead(loop, index, front)) {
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
Asked ChecksAhead::whatToAsk(const llvm::Loop& loop, const Check& check, const Ending& ending,
                             const Front& front) const {
    const llvm::BasicBlock* block = check.branch->getParent();
    if (!tree.dominates(ending.block, block)) {
        return {.check = check, .less = passes(loop, check, ending.rounds, front)};
    }
    const SCEV* before = evolution.getMinusSCEV(ending.rounds, evolution.getOne(ending.rounds->getType()));
    return {.check = check, .unlessNone = ending.rounds, .less = passes(loop, check, before, front)};
}

/*
 * Goes through the loop's first round in order. A row may be looked up ahead only where that round is sure to look it
 * up as well, or it could lie past its grid's end: every check before it asked, and no other way out of the round,
 * a `break` or a call that may stop the program. The loop's own end is one too, so past it the loop must have a round.
 */
Front ChecksAhead::whatToDoAhead(llvm::Loop& loop, const Ending& ending) const {
    Front front;
    const llvm::SCEVExpander expander(evolution, "ahead");
    const auto canBeAsked = [&](const Asked& asked) {
        return !asked.less.empty() && llvm::all_of(asked.less, [&](const Asked::Less& less) {
            return isKnownAhead(loop, less.below, front) && expander.isSafeToExpand(less.below) &&
                   isKnownAhead(loop, less.limit, front) && expander.isSafeToExpand(less.limit);
        });
    };
    bool isSureToReach = true;
    bool isPastTheEnd = false;
    llvm::LoopBlocksRPO blocks(&loop);
    blocks.perform(&loops);
    for (llvm::BasicBlock* block : blocks) {
        const bool isInEveryRound = tree.dominates(block, loop.getLoopLatch());
        for (llvm::Instruction& instruction : *block) {
            if (isSureToReach && isInEveryRound && canReadAhead(loop, instruction, front)) {
                if (isPastTheEnd) {
                    const SCEV* none = evolution.getZero(ending.rounds->getType());
                    front.asked.push_back({.check = std::nullopt, .less = {{.below = none, .limit = ending.rounds}}});
                    isPastTheEnd = false;
                }
                front.reads.push_back({.load = llvm::cast<llvm::LoadInst>(&instruction), .after = front.asked.size()});
            }
            isSureToReach = isSureToReach && llvm::isGuaranteedToTransferExecutionToSuccessor(&instruction);
        }
        if (const std::optional<Check> check = checkIn(loop, *block)) {
            Asked one = whatToAsk(loop, *check, ending, front);
            if (canBeAsked(one)) {
                front.asked.push_back(std::move(one));
            } else {
                isSureToReach = false;
            }
        } else if (block == ending.block) {
            isPastTheEnd = true;
        } else if (loop.isLoopExiting(block)) {
            isSureToReach = false;
        }
    }
    return front;
}

// Then the copy would never run.
bool ChecksAhead::isKnownToFail(const Asked& asked) const {
    return !asked.unlessNone && llvm::any_of(asked.less, [&](const Asked::Less& less) {
        return evolution.isKnownPredicate(llvm::CmpInst::ICMP_UGE, less.below, less.limit);
    });
}

// `known` holds what was read in front of the loop in place of the loop's own reads.
llvm::Value* ChecksAhead::holds(const Asked& asked, llvm::SCEVExpander& expander, llvm::ValueToSCEVMapTy& known,
                                llvm::Instruction* before) const {
    llvm::IRBuilder<> builder(before);
    const auto worked = [&](const SCEV* value) {
        const SCEV* ahead = llvm::SCEVParameterRewriter::rewrite(value, evolution, known);
        return expander.expandCodeFor(ahead, ahead->getType(), before);
    };
    llvm::Value* all = builder.getTrue();
    for (const Asked::Less& less : asked.less) {
        if (evolution.isKnownPredicate(llvm::CmpInst::ICMP_ULT, less.below, less.limit)) {
            continue;
        }
        llvm::Value* below = worked(less.below);
        llvm::Value* limit = worked(less.limit);
        all = builder.CreateAnd(all, builder.CreateICmpULT(below, limit));
    }
    if (!asked.unlessNone || evolution.isKnownNonZero(asked.unlessNone)) {
        return all;
    }
    return builder.CreateOr(all, builder.CreateIsNull(worked(asked.unlessNone)));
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

// The check's way out goes from the copy: a loop left at its own end alone is the easiest for LLVM's vectoriser.
void ChecksAhead::leaveOut(const Check& check, const llvm::ValueToValueMapTy& copies) {
    auto* branch = llvm::cast<llvm::CondBrInst>(copies.lookup(check.branch));
    llvm::BasicBlock* block = branch->getParent();
    llvm::BasicBlock* stays = branch->getSuccessor(check.passesWhenTrue ? 0 : 1);
    llvm::BasicBlock* leaves = branch->getSuccessor(check.passesWhenTrue ? 1 : 0);
    leaves->removePredecessor(block, /*KeepOneInputPHIs=*/true);
    llvm::IRBuilder<>(branch).CreateBr(stays);
    branch->eraseFromParent();
    tree.deleteEdge(block, leaves);
}

// Goes on where all of it holds, else to the loop as it is.
llvm::BasicBlock* ChecksAhead::goOnIf(llvm::Value* all, llvm::BasicBlock* at, llvm::BasicBlock* uncheckedStart,
                                      llvm::BasicBlock* checkedStart) {
    const bool isFork = at->getTerminator()->getSuccessor(0) == uncheckedStart;
    llvm::BasicBlock* next = isFork ? uncheckedStart : llvm::SplitBlock(at, at->getTerminator(), &tree, &loops);
    llvm::Instruction* end = at->getTerminator();
    llvm::MDNode* likely = llvm::MDBuilder(function.getContext()).createLikelyBranchWeights();
    llvm::IRBuilder<>(end).CreateCondBr(all, next, checkedStart, likely);
    end->eraseFromParent();
    return next;
}

void ChecksAhead::readInFront(llvm::LoadInst& load, llvm::SCEVExpander& expander, llvm::ValueToSCEVMapTy& known,
                              llvm::Instruction* before, const llvm::ValueToValueMapTy& copies) {
    const SCEV* place =
        llvm::SCEVParameterRewriter::rewrite(evolution.getSCEV(load.getPointerOperand()), evolution, known);
    llvm::Value* address = expander.expandCodeFor(place, load.getPointerOperandType(), before);
    auto* ahead = llvm::cast<llvm::LoadInst>(load.clone());
    ahead->setOperand(llvm::LoadInst::getPointerOperandIndex(), address);
    ahead->setDebugLoc(llvm::DebugLoc());
    ahead->insertBefore(before->getIterator());
    known[&load] = evolution.getSCEV(ahead);

    auto* copy = llvm::cast<llvm::Instruction>(copies.lookup(&load));
    evolution.forgetValue(copy);
    copy->replaceAllUsesWith(ahead);
    copy->eraseFromParent();
}

// The questions share a block until something is to be read, which is safe only once those before it are answered yes.
void ChecksAhead::askInFront(const Front& front, llvm::BasicBlock* fork, llvm::BasicBlock* checkedStart,
                             const llvm::ValueToValueMapTy& copies) {
    auto* uncheckedStart = llvm::cast<llvm::BasicBlock>(copies.lookup(checkedStart));
    llvm::Instruction* end = fork->getTerminator();
    llvm::IRBuilder<>(end).CreateBr(uncheckedStart);
    end->eraseFromParent();

    llvm::SCEVExpander expander(evolution, "ahead");
    llvm::ValueToSCEVMapTy known;
    llvm::Value* all = llvm::ConstantInt::getTrue(function.getContext());
    llvm::BasicBlock* at = fork;
    auto read = front.reads.begin();
    const auto readUpTo = [&](std::size_t answered) {
        if (read == front.reads.end() || read->after != answered) {
            return;
        }
        if (answered > 0) {
            at = goOnIf(all, at, uncheckedStart, checkedStart);
            all = llvm::ConstantInt::getTrue(function.getContext());
        }
        for (; read != front.reads.end() && read->after == answered; ++read) {
            readInFront(*read->load, expander, known, at->getTerminator(), copies);
        }
    };
    for (std::size_t which = 0; which < front.asked.size(); ++which) {
        readUpTo(which);
        llvm::Value* one = holds(front.asked[which], expander, known, at->getTerminator());
        llvm::IRBuilder<> builder(at->getTerminator());
        // A check no round reaches may compare a value LLVM calls poison, which must not spread to the other answers.
        all = builder.CreateAnd(all, llvm::isa<llvm::Constant>(one) ? one : builder.CreateFreeze(one));
    }
    readUpTo(front.asked.size());
    if (at == fork || !llvm::isa<llvm::ConstantInt>(all)) {
        goOnIf(all, at, uncheckedStart, checkedStart);
    }
}

void ChecksAhead::copyUnchecked(llvm::Loop& loop, const Front& front) {
    llvm::BasicBlock* fork = loop.getLoopPreheader();
    llvm::BasicBlock* checkedStart = llvm::SplitBlock(fork, fork->getTerminator(), &tree, &loops);
    llvm::ValueToValueMapTy copies;
    llvm::SmallVector<llvm::BasicBlock*> blocks;
    llvm::cloneLoopWithPreheader(checkedStart, fork, &loop, copies, ".unchecked", &loops, &tree, blocks);
    llvm::remapInstructionsInBlocks(blocks, copies);
    joinExits(loop, copies);
    moveBelow(loop, fork);
    askInFront(front, fork, checkedStart, copies);
    for (const Asked& one : front.asked) {
        if (one.check) {
            leaveOut(*one.check, copies);
        }
    }
    evolution.forgetBlockAndLoopDispositions();
}

bool ChecksAhead::askAhead(llvm::Loop& loop) {
    const bool hasCheck =
        llvm::any_of(loop.blocks(), [&](llvm::BasicBlock* block) { return checkIn(loop, *block).has_value(); });
    if (!hasCheck || !canCopy(loop)) {
        return false;
    }
    const std::optional<Ending> ending = endingOf(loop);
    if (!ending || !isKnownAhead(loop, ending->rounds, {}) ||
        !llvm::SCEVExpander(evolution, "ahead").isSafeToExpand(ending->rounds)) {
        return false;
    }
    const Front front = whatToDoAhead(loop, *ending);
    const bool leavesOne = llvm::any_of(front.asked, [](const Asked& asked) { return asked.check.has_value(); });
    if (!leavesOne || llvm::any_of(front.asked, [&](const Asked& asked) { return isKnownToFail(asked); })) {
        return false;
    }
    copyUnchecked(loop, front);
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
