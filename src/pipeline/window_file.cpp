#include "pipeline/window_file.h"

#include "program/window_functions.h"
#include "runtime/window_car.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string>

namespace pipeline {

namespace {

using lex::TokenIndex;
using lex::TokenKind;

// Whether a line starts at the token, a const's too.
bool startsLine(const lex::TokenizedFile& tokens, std::uint32_t index) {
    if (index == 0) {
        return true;
    }
    const TokenKind before = tokens.tokens[TokenIndex{.value = index - 1}].kind();
    return before == TokenKind::endOfLine || before == TokenKind::blockStart || before == TokenKind::blockEnd ||
           before == TokenKind::constKeyword;
}

// Whether a line defines the name, `Window := …`, `Window: …` or `Window[T] := …`.
bool defines(const lex::TokenizedFile& tokens, base::NameId name) {
    for (std::uint32_t index = 0; index + 1 < tokens.tokens.size(); ++index) {
        const lex::Token& token = tokens.tokens[TokenIndex{.value = index}];
        if (token.kind() != TokenKind::name || token.payload() != name.value || !startsLine(tokens, index)) {
            continue;
        }
        const TokenKind after = tokens.tokens[TokenIndex{.value = index + 1}].kind();
        if (after == TokenKind::colonEqual || after == TokenKind::colon || after == TokenKind::leftSquare) {
            return true;
        }
    }
    return false;
}

} // namespace

void joinWindowFile(lex::TokenizedFile& tokens, source::SourceFiles& files, base::Interner& names,
                    const lex::Options& options, diagnostics::Collector& collector) {
    const std::optional<base::NameId> name = names.find(program::windowName);
    if (!name || defines(tokens, *name)) {
        return;
    }
    const std::span<const unsigned char> text = runtime::windowCar();
    const std::optional<source::FileId> file =
        files.add("window.car", std::string(text.begin(), text.end()), collector);
    if (!file) {
        return;
    }
    const lex::TokenizedFile window = lex::tokenize(files, *file, names, options, collector);
    // Offsets count from the program's first byte, and its file's positions are followed by this one's.
    const std::uint32_t moved = files.position(*file, 0).value - files.position(tokens.file, 0).value;
    const auto integersBefore = static_cast<std::uint32_t>(tokens.integers.size());
    // The program's end of file, for the joined one's.
    tokens.tokens.truncate(tokens.tokens.size() - 1);
    tokens.lengths.truncate(tokens.lengths.size() - 1);
    for (const lex::Token& token : window.tokens) {
        const std::uint32_t payload = token.payload() + (token.kind() == TokenKind::integer ? integersBefore : 0);
        tokens.tokens.push(lex::Token(token.kind(), token.spaceBefore(), payload, token.offset() + moved));
    }
    for (const std::uint32_t length : window.lengths) {
        tokens.lengths.push(length);
    }
    for (const base::BigInteger& integer : window.integers) {
        tokens.integers.push(integer);
    }
}

} // namespace pipeline
