#include "parse/parse.h"

#include <stdexcept>

namespace parse {

const char* nameOf(NodeKind kind) {
    switch (kind) {
#define CARACAL_NODE(name, children, start)                                                                            \
    case NodeKind::name:                                                                                               \
        return #name;
#include "parse/node_kinds.def"
#undef CARACAL_NODE
    }
    return "?";
}

// Each node's subtree begins where its first child's does; the subtrees left at the end are the statements.
std::vector<NodeRange> topLevelStatements(const Tree& tree) {
    struct Subtree {
        std::size_t begin;
        NodeKind kind;
    };
    std::vector<Subtree> subtrees;
    std::size_t index = 0;
    for (const Node& node : tree) {
        const Shape shape = shapeOf(node.kind);
        std::size_t begin = index;
        if (shape.children == untilStart) {
            while (!subtrees.empty() && subtrees.back().kind != shape.start) {
                subtrees.pop_back();
            }
            if (subtrees.empty()) {
                throw std::logic_error(std::string("a ") + nameOf(node.kind) + " node has no start");
            }
            begin = subtrees.back().begin;
            subtrees.pop_back();
        } else if (shape.children > 0) {
            if (subtrees.size() < static_cast<std::size_t>(shape.children)) {
                throw std::logic_error(std::string("a ") + nameOf(node.kind) + " node is missing children");
            }
            begin = subtrees[subtrees.size() - shape.children].begin;
            subtrees.resize(subtrees.size() - shape.children);
        }
        subtrees.push_back({.begin = begin, .kind = node.kind});
        ++index;
    }
    std::vector<NodeRange> statements;
    for (std::size_t position = 0; position < subtrees.size(); ++position) {
        const std::size_t end = position + 1 < subtrees.size() ? subtrees[position + 1].begin : tree.size();
        statements.push_back({.begin = subtrees[position].begin, .end = end});
    }
    return statements;
}

} // namespace parse
