#pragma once

#include "base/index.h"
#include "diagnostics/collector.h"
#include "lex/tokenized_file.h"
#include "parse/tree.h"
#include "source/source_files.h"

namespace parse {

using Tree = base::IndexVector<NodeIndex, Node>;

/*
 * Tokens into the flat tree, with a loop and a stack of states instead of recursion, so deep nesting can't overflow
 * the compiler's stack. So far the first program's grammar: a line holds one expression, a name or a whole number
 * followed by any calls `(argument)`. A line it can't read is one message and a statement marked with the error; the
 * parser goes on at the next line. The `parser` step brings the rest (ROADMAP.md).
 */
Tree parseFile(const lex::TokenizedFile& tokens, const source::SourceFiles& files, diagnostics::Collector& collector);

} // namespace parse
