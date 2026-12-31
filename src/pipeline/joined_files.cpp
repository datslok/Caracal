#include "pipeline/joined_files.h"

#include "program/joined_files.h"
#include "runtime/car_files.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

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

// The token after the `)` closing the `(` at the token; the last one if none does.
std::uint32_t afterBrackets(const lex::TokenizedFile& tokens, std::uint32_t index) {
    int open = 0;
    for (; index + 1 < tokens.tokens.size(); ++index) {
        const TokenKind kind = tokens.tokens[TokenIndex{.value = index}].kind();
        open += kind == TokenKind::leftParen ? 1 : 0;
        open -= kind == TokenKind::rightParen ? 1 : 0;
        if (open == 0) {
            return index + 1;
        }
    }
    return index;
}

// Whether a line outside every block defines the name, a function's too, `animate(…) := …`. One inside a block hides
// it only there, and a struct's field or method hides nothing.
bool definesForAll(const lex::TokenizedFile& tokens, base::NameId name) {
    int depth = 0;
    for (std::uint32_t index = 0; index + 1 < tokens.tokens.size(); ++index) {
        const lex::Token& token = tokens.tokens[TokenIndex{.value = index}];
        depth += token.kind() == TokenKind::blockStart ? 1 : 0;
        depth -= token.kind() == TokenKind::blockEnd ? 1 : 0;
        if (depth > 0 || token.kind() != TokenKind::name || token.payload() != name.value ||
            !startsLine(tokens, index)) {
            continue;
        }
        TokenKind after = tokens.tokens[TokenIndex{.value = index + 1}].kind();
        if (after == TokenKind::leftParen) {
            after = tokens.tokens[TokenIndex{.value = afterBrackets(tokens, index + 1)}].kind();
            if (after == TokenKind::arrow) {
                return true;
            }
        }
        if (after == TokenKind::colonEqual || after == TokenKind::colon || after == TokenKind::leftSquare) {
            return true;
        }
    }
    return false;
}

void join(lex::TokenizedFile& tokens, std::string_view fileName, std::span<const unsigned char> text,
          source::SourceFiles& files, base::Interner& names, const lex::Options& options,
          diagnostics::Collector& collector) {
    const std::optional<source::FileId> file =
        files.add(std::string(fileName), std::string(text.begin(), text.end()), collector);
    if (!file) {
        return;
    }
    const lex::TokenizedFile joined = lex::tokenize(files, *file, names, options, collector);
    // Offsets count from the program's first byte, and its file's positions are followed by this one's.
    const std::uint32_t moved = files.position(*file, 0).value - files.position(tokens.file, 0).value;
    const auto integersBefore = static_cast<std::uint32_t>(tokens.integers.size());
    // The program's end of file, for the joined one's.
    tokens.tokens.truncate(tokens.tokens.size() - 1);
    tokens.lengths.truncate(tokens.lengths.size() - 1);
    for (const lex::Token& token : joined.tokens) {
        const std::uint32_t payload = token.payload() + (token.kind() == TokenKind::integer ? integersBefore : 0);
        tokens.tokens.push(lex::Token(token.kind(), token.spaceBefore(), payload, token.offset() + moved));
    }
    for (const std::uint32_t length : joined.lengths) {
        tokens.lengths.push(length);
    }
    for (const base::BigInteger& integer : joined.integers) {
        tokens.integers.push(integer);
    }
}

} // namespace

void joinFiles(lex::TokenizedFile& tokens, source::SourceFiles& files, base::Interner& names,
               const lex::Options& options, diagnostics::Collector& collector) {
    const std::optional<base::NameId> window = names.find(program::windowName);
    const bool animates = std::ranges::any_of(program::animateNames, [&](std::string_view name) {
        const std::optional<base::NameId> animate = names.find(name);
        return animate && !definesForAll(tokens, *animate);
    });
    // animate.car draws in the built-in window, whatever the program calls so.
    const bool needsWindow = animates || (window && !defines(tokens, *window));
    if (animates) {
        join(tokens, "animate.car", runtime::animateCar(), files, names, options, collector);
    }
    if (needsWindow) {
        join(tokens, "window.car", runtime::windowCar(), files, names, options, collector);
    }
}

} // namespace pipeline
