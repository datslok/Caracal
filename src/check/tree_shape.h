#pragma once

#include "parse/parse.h"

#include <cstdint>
#include <vector>

namespace check {

/*
 * Where each node's subtree begins, and where each start node's bracketing node is, over a run of whole statements,
 * worked out once from the node shapes (parse/node_kinds.def). The checker reads the tree front to back, so it needs
 * these to know, before reading it, where the right side of an `and` starts, and to skip what it doesn't check yet.
 */
class TreeShape {
public:
    TreeShape(const parse::Tree& tree, parse::NodeRange range);

    std::uint32_t subtreeBegin(std::uint32_t node) const {
        return begins[node - offset];
    }

    // For a start node, its closing node; for any other node, itself.
    std::uint32_t closingOf(std::uint32_t node) const {
        return closings[node - offset];
    }

private:
    std::uint32_t offset;
    std::vector<std::uint32_t> begins;
    std::vector<std::uint32_t> closings;
};

} // namespace check
