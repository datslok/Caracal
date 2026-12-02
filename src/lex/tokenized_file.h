#pragma once

#include "base/index.h"
#include "base/interner.h"
#include "diagnostics/collector.h"
#include "lex/token.h"
#include "source/source_files.h"

#include <cstdint>

namespace lex {

// One file's tokens and the values they name. Names are interned in the interner shared by every file.
struct TokenizedFile {
    source::FileId file;
    base::IndexVector<TokenIndex, Token> tokens;
    // Each token's length in bytes, for the span a message underlines.
    base::IndexVector<TokenIndex, std::uint32_t> lengths;
    base::IndexVector<IntegerId, std::uint64_t> integers;
};

/*
 * Text into tokens, every problem a message and an error token, never a stop. So far the first program's
 * handful: ASCII names, whole numbers, brackets, line ends and comments. The `lexer` step brings the rest
 * (ROADMAP.md). Blank lines give no tokens; the last line always ends with an end of line, then the end of file.
 */
TokenizedFile tokenize(const source::SourceFiles& files, source::FileId file, base::Interner& names,
                       diagnostics::Collector& collector);

} // namespace lex
