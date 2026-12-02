#pragma once

#include "base/interner.h"
#include "check/check.h"
#include "diagnostics/collector.h"
#include "lex/tokenized_file.h"
#include "parse/parse.h"
#include "program/program.h"
#include "source/source_files.h"

#include <format>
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

inline std::unique_ptr<FrontEnd> runFrontEnd(std::string text) {
    auto front = std::make_unique<FrontEnd>();
    front->file = *front->files.add("test.car", std::move(text), front->collector);
    front->tokens = lex::tokenize(front->files, front->file, front->names, front->collector);
    front->tree = parse::parseFile(front->tokens, front->files, front->collector);
    front->program = check::checkFile(front->tree, front->tokens, front->names, front->files, front->collector);
    return front;
}

// Each message as "line:column kind: text (length)", in the order they'd be shown.
inline std::vector<std::string> messagesOf(const FrontEnd& front) {
    std::vector<std::string> lines;
    for (const diagnostics::Diagnostic& message : front.collector.sorted()) {
        const source::Location at = front.files.locate(message.span->start);
        lines.push_back(std::format("{}:{} {}: {} ({})", at.line, at.column, diagnostics::stableName(message.kind),
                                    message.message, message.span->length));
    }
    return lines;
}

inline std::vector<std::string> messagesFor(std::string text) {
    return messagesOf(*runFrontEnd(std::move(text)));
}

using Lines = std::vector<std::string>;

// The end of number-too-large's message, which the lexer and the checker both give.
inline const std::string tooLargeForI64 = "is too large for an i64; the largest is 9223372036854775807";
