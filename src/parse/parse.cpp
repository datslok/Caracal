#include "parse/parser.h"

namespace parse {

Tree Parser::run() {
    while (true) {
        closeFinishedIfChain();
        if (kind() == lex::TokenKind::endOfFile) {
            break;
        }
        if (kind() == lex::TokenKind::blockEnd) {
            closeBlock();
        } else if (kind() == lex::TokenKind::blockStart &&
                   (inside(Opened::structBlock) || inside(Opened::interfaceBlock))) {
            skipIndentedInStruct();
        } else if (kind() == lex::TokenKind::blockStart) {
            startStrayBlock(
                diagnostics::Kind::unexpectedIndent,
                "this line is indented, but no `if`, `for`, `while` or function line above it starts a block");
        } else {
            parseLine();
        }
    }
    return std::move(tree);
}

// An if chain ends at the first line that isn't one of its clauses, or right after its else.
void Parser::closeFinishedIfChain() {
    if (opens.empty() || opens.back().kind != Opened::ifChain) {
        return;
    }
    const bool clauseFollows = kind() == lex::TokenKind::elifKeyword || kind() == lex::TokenKind::elseKeyword;
    if (clauseFollows && !opens.back().closed) {
        return;
    }
    add(NodeKind::ifStatement, opens.back().token);
    opens.pop_back();
}

void Parser::closeBlock() {
    const OpenBlock opened = opens.back();
    opens.pop_back();
    if (opened.kind != Opened::strayBlock) {
        add(NodeKind::block, here());
    }
    ++current;
    finishOpened(opened);
}

// The node that closes what a block belonged to, once the block is done.
void Parser::finishOpened(const OpenBlock& opened) {
    switch (opened.kind) {
    case Opened::elifBlock:
        add(NodeKind::elifClause, opened.token);
        return;
    case Opened::elseBlock:
        add(NodeKind::elseClause, opened.token);
        opens.back().closed = true;
        return;
    case Opened::whileBlock:
        add(NodeKind::whileStatement, opened.token);
        return;
    case Opened::forBlock:
        add(NodeKind::forStatement, opened.token);
        return;
    case Opened::functionBlock:
        add(NodeKind::function, opened.token);
        return;
    case Opened::structBlock:
        add(NodeKind::structure, opened.token);
        return;
    case Opened::interfaceBlock:
        add(NodeKind::interfaceDefinition, opened.token);
        return;
    case Opened::ifChain:
    case Opened::ifBlock:
    case Opened::strayBlock:
        return;
    }
}

// Lines indented with no header above them: one message, then they are read as if they weren't, so their own
// mistakes are still found.
void Parser::startStrayBlock(diagnostics::Kind messageKind, std::string message) {
    ++current;
    report(messageKind, here(), std::move(message));
    opens.push_back({.kind = Opened::strayBlock, .token = here()});
}

bool Parser::inside(Opened kind) const {
    return !opens.empty() && opens.back().kind == kind;
}

// Lines indented under a field, a one-line method or an interface's line: one message, then skipped, as they may be no
// fields at all.
void Parser::skipIndentedInStruct() {
    addError(NodeKind::errorStatement, {.value = current + 1},
             report(diagnostics::Kind::unexpectedIndent, {.value = current + 1},
                    "this line is indented more than the line above it"));
    skipBlock();
}

void Parser::parseLine() {
    const bool isClause = kind() == lex::TokenKind::elifKeyword || kind() == lex::TokenKind::elseKeyword;
    if (skippingClauses && isClause) {
        skipLine();
        return;
    }
    skippingClauses = false;
    const std::size_t lineStart = tree.size();
    const std::size_t opensAtLineStart = opens.size();
    const lex::TokenIndex firstToken = here();
    failure = std::nullopt;
    definedNames.clear();
    const bool parsed = inside(Opened::structBlock)      ? parseField()
                        : inside(Opened::interfaceBlock) ? parseRequirement()
                                                         : parseStatement();
    if (!parsed) {
        recover(lineStart, opensAtLineStart, firstToken);
    }
}

// A line that couldn't be read: what was built of it is dropped, leaving one error node, and the rest of the line
// and any block it starts are skipped, so the next line starts clean (docs/research/PARSER_AND_ERRORS.md).
void Parser::recover(std::size_t lineStart, std::size_t opensAtLineStart, lex::TokenIndex firstToken) {
    tree.truncate(lineStart);
    opens.resize(opensAtLineStart);
    const diagnostics::Reported receipt = failure.value();
    if (definedNames.empty()) {
        addError(NodeKind::errorStatement, firstToken, receipt);
    }
    for (const lex::TokenIndex name : definedNames) {
        addError(NodeKind::invalidDefinition, name, receipt);
    }
    skippingClauses = skippingClauses || tokens.tokens[firstToken].kind() == lex::TokenKind::ifKeyword;
    skipLine();
}

void Parser::skipLine() {
    while (kind() != lex::TokenKind::endOfLine && kind() != lex::TokenKind::endOfFile) {
        ++current;
    }
    if (kind() == lex::TokenKind::endOfLine) {
        ++current;
    }
    if (kind() == lex::TokenKind::blockStart) {
        skipBlock();
    }
}

void Parser::skipBlock() {
    int depth = 0;
    do {
        if (kind() == lex::TokenKind::blockStart) {
            ++depth;
        } else if (kind() == lex::TokenKind::blockEnd) {
            --depth;
        } else if (kind() == lex::TokenKind::endOfFile) {
            return;
        }
        ++current;
    } while (depth > 0);
}

// After a header's `:` or a function's `:=`: a body on the same line, or the end of the line and an indented block.
// With neither, an empty block is reported and the header's statement finished, so the lines below are read at their
// own level.
bool Parser::openBlock(Opened opened, lex::TokenIndex token) {
    if (kind() != lex::TokenKind::endOfLine) {
        return parseLineBody(opened, token);
    }
    ++current;
    if (kind() == lex::TokenKind::blockStart) {
        const NodeIndex startNode = {.value = static_cast<std::uint32_t>(tree.size())};
        take(NodeKind::blockStart);
        opens.push_back({.kind = opened, .token = token, .firstToken = here(), .startNode = startNode});
        return true;
    }
    const diagnostics::Reported receipt =
        report(diagnostics::Kind::expectedBlock, here(), "expected an indented block below the line ending in `:`");
    addError(NodeKind::blockStart, here(), receipt);
    addError(NodeKind::block, here(), receipt);
    finishOpened({.kind = opened, .token = token});
    return true;
}

// A short body on its header's line, read as a block of that one line (docs/design/syntax.md). Never another header,
// as an `else` below couldn't tell which `if` it joins, and never with an indented block below as well.
bool Parser::parseLineBody(Opened opened, lex::TokenIndex token) {
    const std::string colon(lex::spelling(kindAt(current - 1)));
    if (startsHeader()) {
        const std::string header = kind() == lex::TokenKind::name ? "a function"
                                   : operatorDefined()            ? "an operator's definition"
                                                                  : "`" + std::string(lex::spelling(kind())) + "`";
        fail(diagnostics::Kind::headerAfterColon,
             header + " can't share a line with the `" + colon + "` before it; start it on the line below, indented");
        return false;
    }
    // The body's own definition doesn't make the header's line one, should the body fail.
    const std::vector<lex::TokenIndex> headerDefinedNames = definedNames;
    const lex::TokenIndex first = here();
    add(NodeKind::blockStart, first);
    const bool parsed = parseStatement();
    definedNames = headerDefinedNames;
    if (!parsed) {
        return false;
    }
    add(NodeKind::block, first);
    finishOpened({.kind = opened, .token = token});
    if (kind() == lex::TokenKind::blockStart) {
        // The block's lines are read on their own, outside the if chain, as any unexpected indent's are.
        closeFinishedIfChain();
        startStrayBlock(diagnostics::Kind::bodyAndBlock,
                        "this block is below a line that already has its body after `" + colon +
                            "`; a body goes after it or in a block below, not both");
    }
    return true;
}

// A header's `:`; one forgotten at the end of the line is reported and taken as written, as Rust does a `;`.
bool Parser::endHeader(lex::TokenIndex keyword) {
    const std::string message =
        "expected `:` at the end of the `" + std::string(lex::spelling(tokens.tokens[keyword].kind())) + "` line";
    if (kind() == lex::TokenKind::colon) {
        ++current;
        return true;
    }
    if (kind() == lex::TokenKind::endOfLine) {
        // Taken as written, so the fix is sure (Clang's rule); it goes right after the line's last token, before
        // any comment.
        const lex::TokenIndex last = lex::TokenIndex{.value = here().value - 1};
        const base::Position end = files.position(tokens.file, tokens.tokens[last].offset() + tokens.lengths[last]);
        report(diagnostics::Kind::expectedColon, here(), message,
               {{.text = "add `:`",
                 .fix = diagnostics::Fix{.sureness = diagnostics::Sureness::sure,
                                         .edits = {{.span = {.start = end, .length = 0}, .text = ":"}}}}});
        return true;
    }
    fail(diagnostics::Kind::expectedColon, message);
    return false;
}

bool Parser::endLine() {
    if (kind() != lex::TokenKind::endOfLine) {
        fail(diagnostics::Kind::expectedEndOfLine, "expected the end of the line; one statement goes on a line");
        return false;
    }
    ++current;
    return true;
}

// One message per line: the first problem is reported, the rest of the line skipped. An error token already has its
// message from the lexer, so it adds none.
void Parser::fail(diagnostics::Kind messageKind, std::string message, std::vector<diagnostics::Help> help) {
    if (failure) {
        return;
    }
    help.append_range(keywordHelp(messageKind));
    failure = kind() == lex::TokenKind::error ? tokens.errorReceipts.at(here())
                                              : report(messageKind, here(), std::move(message), std::move(help));
}

diagnostics::Reported Parser::report(diagnostics::Kind messageKind, lex::TokenIndex at, std::string message,
                                     std::vector<diagnostics::Help> help) {
    return collector
        .report({.kind = messageKind, .span = tokenSpan(at), .message = std::move(message), .help = std::move(help)})
        .value();
}

base::Span Parser::tokenSpan(lex::TokenIndex token) const {
    return {.start = files.position(tokens.file, tokens.tokens[token].offset()), .length = tokens.lengths[token]};
}

Tree parseFile(const lex::TokenizedFile& tokens, const source::SourceFiles& files, diagnostics::Collector& collector) {
    return Parser(tokens, files, collector).run();
}

} // namespace parse
