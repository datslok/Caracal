#pragma once

#include "base/index.h"
#include "lex/token.h"

#include <cstdint>

namespace parse {

/*
 * The syntax tree as one flat list, children before their parent (Carbon's postorder, docs/research/
 * PARSER_AND_ERRORS.md): `print(42)` is name `print`, call start `(`, integer `42`, call `)`, expression statement.
 * Each kind has a fixed shape (node_kinds.def), so the checker reads the list front to back with a stack and never
 * needs pointers.
 */
enum class NodeKind : std::uint8_t {
#define CARACAL_NODE(name, children, start) name,
#include "parse/node_kinds.def"
#undef CARACAL_NODE
};

using NodeIndex = base::Index<struct NodeTag>;

struct Node {
    NodeKind kind;
    bool hasError = false;
    lex::TokenIndex token;
};

static_assert(sizeof(Node) == 8);

// Children counted back to a start node rather than fixed.
inline constexpr int untilStart = -1;

struct Shape {
    // A fixed count, or `untilStart`.
    int children;
    // For `untilStart`: the kind the children run back to.
    NodeKind start;
};

constexpr Shape shapeOf(NodeKind kind) {
    switch (kind) {
#define CARACAL_NODE(name, childCount, startKind)                                                                      \
    case NodeKind::name:                                                                                               \
        return {.children = childCount, .start = NodeKind::startKind};
#include "parse/node_kinds.def"
#undef CARACAL_NODE
    }
    return {.children = 0, .start = kind};
}

// The kind's name as written in the code, for tests and the compiler's own error reports.
const char* nameOf(NodeKind kind);

} // namespace parse
