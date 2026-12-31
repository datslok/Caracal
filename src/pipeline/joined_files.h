#pragma once

#include "base/interner.h"
#include "diagnostics/collector.h"
#include "lex/options.h"
#include "lex/tokenized_file.h"
#include "source/source_files.h"

namespace pipeline {

/*
 * Joins the tokens of the files written in Caracal to the end of a program that needs them, so all are parsed and
 * checked as one: animate.car if it names `animate` or `animateAll` (docs/architecture/animate.md), and window.car for
 * that, or if it names `Window` (docs/architecture/desktop-window.md), each only without one of its own. Any other
 * program costs one lookup of each name.
 */
void joinFiles(lex::TokenizedFile& tokens, source::SourceFiles& files, base::Interner& names,
               const lex::Options& options, diagnostics::Collector& collector);

} // namespace pipeline
