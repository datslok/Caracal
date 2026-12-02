#pragma once

#include "base/index.h"
#include "diagnostics/collector.h"
#include "lex/tokenized_file.h"
#include "parse/tree.h"
#include "source/source_files.h"

#include <cstddef>
#include <vector>

namespace parse {

using Tree = base::IndexVector<NodeIndex, Node>;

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

} // namespace parse
