#pragma once

#include "lower/types.h"
#include "program/program.h"

#include <cstdint>
#include <vector>

namespace lower {

// What a body does with its large values, by instruction (docs/architecture/large-structs.md). Both are empty for a
// body that has none.
struct LargeValues {
    // The last instruction that uses the value, or a part of it.
    std::vector<std::uint32_t> lastUse;
    // A variable read whose variable changes before that last use: only then is the read a copy.
    std::vector<bool> needsCopy;
};

// One walk back and one forward, so its cost grows with the body.
LargeValues findLargeValues(const program::Program& program, const program::Function& function, Types& types);

} // namespace lower
