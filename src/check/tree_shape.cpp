#include "check/tree_shape.h"

#include <stdexcept>

namespace check {

namespace {

// A finished subtree waiting for its parent: where it begins and its root node.
struct Pending {
    std::uint32_t begin;
    std::uint32_t root;
};

} // namespace

TreeShape::TreeShape(const parse::Tree& tree, parse::NodeRange range)
    : offset(static_cast<std::uint32_t>(range.begin)), begins(range.end - range.begin),
      closings(range.end - range.begin) {
    std::vector<Pending> pending;
    for (auto node = static_cast<std::uint32_t>(range.begin); node < range.end; ++node) {
        const parse::NodeKind kind = tree[parse::NodeIndex{.value = node}].kind;
        const parse::Shape shape = parse::shapeOf(kind);
        std::uint32_t begin = node;
        if (shape.children == parse::untilStart) {
            while (true) {
                if (pending.empty()) {
                    throw std::logic_error(std::string("no start node for a ") + parse::nameOf(kind));
                }
                const Pending child = pending.back();
                pending.pop_back();
                if (tree[parse::NodeIndex{.value = child.root}].kind == shape.start) {
                    begin = child.begin;
                    closings[child.root - offset] = node;
                    break;
                }
            }
        } else if (shape.children > 0) {
            const auto children = static_cast<std::size_t>(shape.children);
            if (pending.size() < children) {
                throw std::logic_error(std::string("too few children for a ") + parse::nameOf(kind));
            }
            begin = pending[pending.size() - children].begin;
            pending.resize(pending.size() - children);
        }
        begins[node - offset] = begin;
        closings[node - offset] = node;
        pending.push_back({.begin = begin, .root = node});
    }
}

} // namespace check
