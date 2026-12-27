#pragma once

#include "program/program.h"

#include <optional>
#include <vector>

namespace program {

// What holds a list, or a tuple or struct with lists in it: a variable, by the local whose storage it is, or no name,
// as in `[1, 2].len()`: the instruction that made it.
struct ListOwner {
    std::optional<LocalId> local = std::nullopt;
    InstructionId made = {};
};

// A list nothing uses any more once the instruction is done. On one starting a branch or a loop's body: on the way in,
// as only the other way uses it; on a loopEnd: once the loop has ended, however it did.
struct LastUse {
    InstructionId at;
    ListOwner owner;
};

// Where a body's lists are used last (docs/architecture/last-uses.md), each once on every path from its making to a
// return or the body's end, in the order of the instructions and then of the lists' making.
struct LastUses {
    std::vector<LastUse> after;
    // The same on the path that skips code using the list: an andStart's or orStart's when its left side decides, an
    // ifEnd's when its `if` has no `else` and isn't taken.
    std::vector<LastUse> whenSkipped;
    // By the instruction starting a branch or a choice's side: a list only the other way makes, freed where both have
    // met. This way leaves it empty, so that free does nothing.
    std::vector<LastUse> empty;
};

LastUses findLastUses(const Program& program, const Function& function);

} // namespace program
