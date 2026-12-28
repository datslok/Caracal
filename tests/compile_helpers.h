#pragma once

#include "base/interner.h"
#include "check/check.h"
#include "diagnostics/collector.h"
#include "lex/options.h"
#include "lex/tokenized_file.h"
#include "parse/parse.h"
#include "pipeline/window_file.h"
#include "program/program.h"
#include "source/source_files.h"

#include <memory>
#include <string>
#include <vector>

// The front end run on a piece of text, everything kept for the test to look at.
struct FrontEnd {
    source::SourceFiles files;
    base::Interner names;
    diagnostics::Collector collector;
    source::FileId file;
    lex::TokenizedFile tokens;
    parse::Tree tree;
    program::Program program;
};

// The last layer to run: a layer's tests see only its own messages and those of the layers below it.
enum class Through { parse, check };

inline std::unique_ptr<FrontEnd> runFrontEnd(std::string text, Through through = Through::check,
                                             const lex::Options& options = {},
                                             const check::Options& checkOptions = {}) {
    auto front = std::make_unique<FrontEnd>();
    front->file = *front->files.add("test.car", std::move(text), front->collector);
    front->tokens = lex::tokenize(front->files, front->file, front->names, options, front->collector);
    pipeline::joinWindowFile(front->tokens, front->files, front->names, options, front->collector);
    front->tree = parse::parseFile(front->tokens, front->files, front->collector);
    if (through == Through::check) {
        front->program = check::checkFile(front->tree, front->tokens, front->names, options, checkOptions, front->files,
                                          front->collector);
    }
    return front;
}

using Lines = std::vector<std::string>;
