#pragma once

#include "base/interner.h"
#include "check/options.h"
#include "diagnostics/collector.h"
#include "lex/options.h"
#include "lex/tokenized_file.h"
#include "parse/parse.h"
#include "program/program.h"
#include "source/source_files.h"

namespace check {

/*
 * Names and types: the tree into the checked program (docs/architecture/checker.md). Every function's first line is
 * read before any body, so functions may be used above where they are defined. A failed part is an error value
 * every later check accepts in silence, so one mistake gives one message (docs/research/PARSER_AND_ERRORS.md).
 */
program::Program checkFile(const parse::Tree& tree, const lex::TokenizedFile& tokens, const base::Interner& names,
                           const lex::Options& options, const Options& checkOptions, const source::SourceFiles& files,
                           diagnostics::Collector& collector);

} // namespace check
