// A line that couldn't be read, `return x / 2 * 3`, and the block skipped with it: it may have returned, said a list's
// type or made a name. What it may have done is taken as wrong too, so that it wasn't done is not told (one mistake,
// one message).

#include "check/checker.h"

namespace check {

namespace {

// The token after a line and the block indented below it.
lex::TokenIndex afterLine(const lex::TokenizedFile& file, lex::TokenIndex token) {
    const auto kind = [&] { return file.tokens[token].kind(); };
    while (kind() != lex::TokenKind::endOfLine && kind() != lex::TokenKind::endOfFile) {
        ++token.value;
    }
    if (kind() == lex::TokenKind::endOfLine) {
        ++token.value;
    }
    int depth = 0;
    while (kind() != lex::TokenKind::endOfFile && (depth > 0 || kind() == lex::TokenKind::blockStart)) {
        if (kind() == lex::TokenKind::blockStart) {
            ++depth;
        } else if (kind() == lex::TokenKind::blockEnd) {
            --depth;
        }
        ++token.value;
    }
    return token;
}

// The token after all the parser skipped: the line, its block, and an `if`'s other branches.
lex::TokenIndex afterUnread(const lex::TokenizedFile& file, lex::TokenIndex first) {
    const auto startsClause = [&](lex::TokenIndex token) {
        const lex::TokenKind kind = file.tokens[token].kind();
        return kind == lex::TokenKind::elifKeyword || kind == lex::TokenKind::elseKeyword;
    };
    lex::TokenIndex end = afterLine(file, first);
    while (file.tokens[first].kind() == lex::TokenKind::ifKeyword && startsClause(end)) {
        end = afterLine(file, end);
    }
    return end;
}

} // namespace

void BodyChecker::skipUnreadLine(std::uint32_t node) {
    const ErrorCause told = context.tree.errorReceipts.at({.value = node});
    noteMayHaveReturned(told);
    const lex::TokenIndex first = context.node(node).token;
    noteNamesUnread(first, told);
    if (context.tokens.tokens[first].kind() == lex::TokenKind::ifKeyword) {
        breakNamesMade(first, told);
    }
}

// At a line that couldn't be read, or a block that isn't there.
void BodyChecker::noteMayHaveReturned(const ErrorCause& told) {
    if (info != nullptr) {
        statementReturns(true);
        breakReturn(told);
    }
}

// Lists and structs still waiting for their type, named in what was skipped from the token on.
void BodyChecker::noteNamesUnread(lex::TokenIndex first, const ErrorCause& told) {
    const lex::TokenIndex end = afterUnread(context.tokens, first);
    for (lex::TokenIndex token = first; token.value < end.value; ++token.value) {
        if (context.tokens.tokens[token].kind() != lex::TokenKind::name) {
            continue;
        }
        const Binding binding = context.scopes.find({.value = context.tokens.tokens[token].payload()});
        if (binding.kind == BindingKind::local) {
            noteGivenBroken({.kind = OperandKind::local, .type = typeOfLocal(binding.id), .id = binding.id}, told);
        }
    }
}

// What a skipped `if`'s branches make, `y := 1` or `a, b := 1, 2`, may live on after it: broken, unless there already.
void BodyChecker::breakNamesMade(lex::TokenIndex first, const ErrorCause& told) {
    const lex::TokenIndex end = afterUnread(context.tokens, first);
    // Those before a `:=` on its line, but for a type's, `y: f64 := 1`.
    std::vector<lex::TokenIndex> names;
    bool inType = false;
    for (lex::TokenIndex token = first; token.value < end.value; ++token.value) {
        const lex::TokenKind kind = context.tokens.tokens[token].kind();
        if (kind == lex::TokenKind::name && !inType) {
            names.push_back(token);
        } else if (kind == lex::TokenKind::colon) {
            inType = true;
        } else if (kind == lex::TokenKind::colonEqual) {
            for (const lex::TokenIndex made : names) {
                const base::NameId name{.value = context.tokens.tokens[made].payload()};
                const BindingKind existing = context.scopes.findTaken(name).kind;
                if (existing == BindingKind::none || existing == BindingKind::partial) {
                    context.scopes.define(name, Binding::broken(told, context.spanOf(made).start));
                }
            }
            names.clear();
        } else if (kind == lex::TokenKind::endOfLine || kind == lex::TokenKind::thenKeyword ||
                   kind == lex::TokenKind::elseKeyword) {
            names.clear();
            inType = false;
        }
    }
}

} // namespace check
