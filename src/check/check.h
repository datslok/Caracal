#pragma once

#include "base/interner.h"
#include "diagnostics/collector.h"
#include "lex/tokenized_file.h"
#include "parse/parse.h"
#include "program/program.h"
#include "source/source_files.h"

namespace check {

/*
 * Names and types: the tree into the checked program. So far the first program's: `print` with one whole number. A
 * failed part is an error value every later check accepts in silence, so one mistake gives one message
 * (docs/research/PARSER_AND_ERRORS.md). The `checker` step brings the rest (ROADMAP.md).
 */
program::Program checkFile(const parse::Tree& tree, const lex::TokenizedFile& tokens, const base::Interner& names,
                           const source::SourceFiles& files, diagnostics::Collector& collector);

} // namespace check
