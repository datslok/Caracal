#pragma once

#include "base/index.h"
#include "diagnostics/collector.h"
#include "lex/tokenized_file.h"
#include "parse/tree.h"
#include "source/source_files.h"

#include <cstddef>
#include <map>
#include <string_view>
#include <vector>

namespace parse {

// The list method whose brackets hold a position, so `last` may stand there (docs/design/taking-out.md).
inline constexpr std::string_view positionMethod = "remove";

// The nodes, and each error node's receipt for the message its line got (docs/research/ERROR_RECEIPTS.md).
class Tree : public base::IndexVector<NodeIndex, Node> {
public:
    std::map<NodeIndex, diagnostics::Reported> errorReceipts = {};
};

/*
 * Tokens into the flat tree, with loops and stacks instead of recursion, so deep nesting can't overflow the
 * compiler's stack (docs/architecture/parser.md). A line it can't read is one message and an error node; the parser
 * goes on at the next line, skipping the block the broken line started.
 */
Tree parseFile(const lex::TokenizedFile& tokens, const source::SourceFiles& files, diagnostics::Collector& collector);

// Where each top-level statement's nodes begin and end (one past its last), in order; worked out from the shapes.
struct NodeRange {
    std::size_t begin;
    std::size_t end;
};
std::vector<NodeRange> topLevelStatements(const Tree& tree);

// Whether the type starting at token `start` is a function's: an arrow outside brackets, before the parameter ends.
// Its `mut` and `keep` are its inputs', `f: mut List[f64] -> nothing`, never the parameter's.
bool isFunctionType(const lex::TokenizedFile& tokens, std::uint32_t start);

} // namespace parse
