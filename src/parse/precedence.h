#pragma once

#include "lex/token.h"

#include <cstdint>
#include <optional>

namespace parse {

// Operators that share a row of the table in docs/design/syntax.md, "Brackets when the order is unclear".
enum class Group : std::uint8_t {
    power,
    sign,
    notOperator,
    multiply,
    // `/` and `//`, after which nothing of their row may follow without brackets.
    divide,
    remainder,
    add,
    // `->`, after whose type nothing tighter may follow without brackets.
    convert,
    range,
    // `by`, once, after an interval: `0 .. n by 2`.
    step,
    compare,
    andOperator,
    orOperator,
};

// The group of a token standing between two operands, or nothing when it isn't a binary operator.
std::optional<Group> binaryGroup(lex::TokenKind kind);

// The group of a token standing before an operand, or nothing when it isn't a prefix operator.
std::optional<Group> prefixGroup(lex::TokenKind kind);

// `=`, `+=` and the like, which change a variable.
bool isAssignment(lex::TokenKind kind);

enum class Order : std::uint8_t {
    // The operator on the left takes the operand between them.
    leftFirst,
    rightFirst,
    // Readers disagree: brackets are needed.
    ambiguous,
    // Two comparisons: a chain, if they point the same way.
    chain,
};

// Which of two operators takes the operand between them; `left` came first, `right` is binary. Carbon's
// GetPriority (docs/research/PARSER_AND_ERRORS.md): a partial order, so it can answer that neither does.
Order order(Group left, Group right);

// Whether a prefix operator may stand right after `left`: `a == not b` and `not not a` need brackets.
bool prefixMayFollow(Group left, Group prefix);

// Whether two comparisons may chain: all `<` and `<=`, all `>` and `>=`, or all `==`; `!=` and `in` never
// (docs/design/syntax.md).
bool comparisonsChain(lex::TokenKind left, lex::TokenKind right);

} // namespace parse
