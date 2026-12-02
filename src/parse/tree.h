#pragma once

#include "base/index.h"
#include "lex/token.h"

#include <cstdint>

namespace parse {

/*
 * The syntax tree as one flat list, children before their parent (Carbon's postorder, docs/research/
 * PARSER_AND_ERRORS.md): `print(42)` is name `print`, call start `(`, integer `42`, call `)`, statement. Each kind
 * has a fixed shape, so the checker reads the list front to back with a stack and never needs pointers.
 */
enum class NodeKind : std::uint8_t {
    name,
    integer,
    // The `(` after a callee; the arguments follow, then the call itself.
    callStart,
    // The `)`: its children are the callee, the call start and the arguments.
    call,
    // An expression on a line of its own, at its end of line. With an error it has no children: the parser drops
    // what it had built of a line it couldn't read, so the tree keeps its shape.
    statement,
};

using NodeIndex = base::Index<struct NodeTag>;

struct Node {
    NodeKind kind;
    bool hasError = false;
    lex::TokenIndex token;
};

static_assert(sizeof(Node) == 8);

} // namespace parse
