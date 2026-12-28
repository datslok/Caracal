#pragma once

#include "base/interner.h"
#include "diagnostics/collector.h"
#include "lex/options.h"
#include "lex/tokenized_file.h"
#include "source/source_files.h"

namespace pipeline {

/*
 * Joins window.car's tokens to the end of a program that names `Window` and defines none of its own, so the two are
 * parsed and checked as one (docs/architecture/desktop-window.md). Any other program costs one lookup of the name.
 */
void joinWindowFile(lex::TokenizedFile& tokens, source::SourceFiles& files, base::Interner& names,
                    const lex::Options& options, diagnostics::Collector& collector);

} // namespace pipeline
