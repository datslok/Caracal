#pragma once

#include "base/big_integer.h"
#include "base/index.h"
#include "base/interner.h"
#include "diagnostics/collector.h"
#include "lex/options.h"
#include "lex/token.h"
#include "source/source_files.h"

#include <cstdint>
#include <map>

namespace lex {

// One file's tokens and the values they name. Names are interned in the interner shared by every file.
struct TokenizedFile {
    source::FileId file;
    base::IndexVector<TokenIndex, Token> tokens;
    // Each token's length in bytes, for the span a message underlines.
    base::IndexVector<TokenIndex, std::uint32_t> lengths;
    base::IndexVector<IntegerId, base::BigInteger> integers;
    // Each error token's receipt for the message it stands for (docs/research/ERROR_RECEIPTS.md).
    std::map<TokenIndex, diagnostics::Reported> errorReceipts = {};
};

/*
 * Text into tokens, every problem a message and an error token, never a stop (docs/architecture/lexer.md). Blank
 * lines give no tokens; the last line always ends with an end of line, then any blocks still open end, then the
 * end of file.
 */
TokenizedFile tokenize(const source::SourceFiles& files, source::FileId file, base::Interner& names,
                       const Options& options, diagnostics::Collector& collector);

} // namespace lex
