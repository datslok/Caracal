#pragma once

#include "program/program.h"

#include <cstdint>
#include <map>
#include <utility>
#include <vector>

namespace check {

/*
 * Follows a finished body's instructions front to back, branches and loops too, keeping what is known at each: `State`,
 * a map of facts. Two ways meeting know what either knew, so a fact holds where some path brings it, and one that can't
 * run brings none. The warnings and errors about what may happen later in a body are found so (changed_since.cpp,
 * looks.cpp).
 *
 * `Derived` gives `visit(index)`, which changes `now` by an instruction that isn't a branch's or a loop's, a `forStart`
 * among them, once for each round; `join(into, other)`; and where it needs them `arrive(index)`, before any
 * instruction and once at the body's end, and `startAgain()`, before each walk over the body.
 */
template <typename State, typename Derived>
class FlowFollower {
protected:
    explicit FlowFollower(const program::Function& function) : instructions(function.instructions) {}

    // Again until no loop brings anything new back to its start: what is known only grows, so it ends.
    void follow() {
        std::map<std::uint32_t, State> before;
        do {
            before = broughtBack;
            now.clear();
            reached = true;
            self().startAgain();
            for (std::uint32_t index = 0; index < instructions.size(); ++index) {
                self().arrive(index);
                step(index);
            }
            self().arrive(static_cast<std::uint32_t>(instructions.size()));
        } while (broughtBack != before);
    }

    void arrive(std::uint32_t) {}
    void startAgain() {}

    State now;
    // Whether this instruction can run at all: not right after a `return` or a `break`.
    bool reached = true;

private:
    struct Branch {
        State start;
        bool startReached;
        // The first branch's end, once an `else` began.
        State first = {};
        bool firstReached = false;
        bool hasElse = false;
    };
    struct Loop {
        std::uint32_t start;
        State after = {};
        bool left = false;
    };

    Derived& self() {
        return static_cast<Derived&>(*this);
    }

    void startBranch() {
        branches.push_back({.start = now, .startReached = reached});
    }

    void otherBranch() {
        Branch& branch = branches.back();
        branch.first = std::move(now);
        branch.firstReached = reached;
        branch.hasElse = true;
        now = branch.start;
        reached = branch.startReached;
    }

    void endBranch() {
        const Branch branch = std::move(branches.back());
        branches.pop_back();
        if (!(branch.hasElse ? branch.firstReached : branch.startReached)) {
            return;
        }
        if (!reached) {
            now.clear();
        }
        Derived::join(now, branch.hasElse ? branch.first : branch.start);
        reached = true;
    }

    void startLoop(std::uint32_t index) {
        loops.push_back({.start = index});
        Derived::join(now, broughtBack[index]);
    }

    void leaveLoop() {
        if (reached) {
            Derived::join(loops.back().after, now);
            loops.back().left = true;
        }
    }

    void goRound() {
        if (reached) {
            Derived::join(broughtBack[loops.back().start], now);
        }
    }

    void endLoop() {
        goRound();
        now = std::move(loops.back().after);
        reached = loops.back().left;
        loops.pop_back();
    }

    void step(std::uint32_t index) {
        using program::Op;
        switch (instructions[program::InstructionId{.value = index}].op) {
        case Op::ifStart:
        case Op::choiceStart:
            startBranch();
            return;
        case Op::elseStart:
        case Op::choiceElse:
            otherBranch();
            return;
        case Op::ifEnd:
        case Op::choiceEnd:
            endBranch();
            return;
        case Op::loopStart:
            startLoop(index);
            return;
        case Op::forStart:
            startLoop(index);
            self().visit(index);
            leaveLoop();
            return;
        case Op::exitUnless:
            leaveLoop();
            return;
        case Op::continueLoop:
            goRound();
            reached = false;
            return;
        case Op::breakLoop:
            leaveLoop();
            reached = false;
            return;
        case Op::loopEnd:
            endLoop();
            return;
        case Op::returnValue:
            reached = false;
            return;
        default:
            self().visit(index);
            return;
        }
    }

    const base::IndexVector<program::InstructionId, program::Instruction>& instructions;
    std::vector<Branch> branches;
    std::vector<Loop> loops;
    // By a loop's start: what its rounds end with.
    std::map<std::uint32_t, State> broughtBack;
};

} // namespace check
