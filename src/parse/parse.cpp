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

// After a header's `then`, `do` or `else`, or a function's `:=`: a body on the same line, or the end of the line and an
// indented block. With neither, an empty block is reported and the header's statement finished, so the lines below are
// read at their own level.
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
    const lex::TokenKind opener = tokens.tokens[token].kind();
    const std::string line = opener == lex::TokenKind::colonEqual
                                 ? "the line ending in `:=`"
                                 : "the `" + std::string(lex::spelling(opener)) + "` line";
    const diagnostics::Reported receipt =
        report(diagnostics::Kind::expectedBlock, here(), "expected an indented block below " + line);
    addError(NodeKind::blockStart, here(), receipt);
    addError(NodeKind::block, here(), receipt);
    finishOpened({.kind = opened, .token = token});
    return true;
}

// A short body on its header's line, read as a block of that one line (docs/design/syntax.md). Never another header,
// as an `else` below couldn't tell which `if` it joins, and never with an indented block below as well.
bool Parser::parseLineBody(Opened opened, lex::TokenIndex token) {
    const std::string before(lex::spelling(kindAt(current - 1)));
    if (startsHeader()) {
        const std::string header = kind() == lex::TokenKind::name ? "a function"
                                   : operatorDefined()            ? "an operator's definition"
                                                                  : "`" + std::string(lex::spelling(kind())) + "`";
        fail(diagnostics::Kind::headerAfterHeader,
             header + " can't share a line with the `" + before + "` before it; start it on the line below, indented");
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
                        "this block is below a line that already has its body after `" + before +
                            "`; a body goes after it or in a block below, not both");
    }
    return true;
}

// A header's last word: `then` after `if` and `elif`, `do` after `while` and `for`, none after `else`
// (docs/design/syntax.md). Python's `:` there, or the word forgotten at the end of the line, is reported and taken as
// the word, as Rust does a forgotten `;`, so the block below is still read.
bool Parser::endHeader(lex::TokenIndex keyword) {
    const lex::TokenKind keywordKind = tokens.tokens[keyword].kind();
    const std::string keywordText(lex::spelling(keywordKind));
    const bool isLoop = keywordKind == lex::TokenKind::whileKeyword || keywordKind == lex::TokenKind::forKeyword;
    const std::optional<lex::TokenKind> word =
        keywordKind == lex::TokenKind::elseKeyword
            ? std::nullopt
            : std::optional(isLoop ? lex::TokenKind::doKeyword : lex::TokenKind::thenKeyword);
    if (word && kind() == *word) {
        ++current;
        return true;
    }
    if (kind() == lex::TokenKind::colon) {
        reportHeaderColon(keywordText, word);
        ++current;
        return true;
    }
    if (!word) {
        return true;
    }
    const std::string wordText(lex::spelling(*word));
    const diagnostics::Kind missing = isLoop ? diagnostics::Kind::expectedDo : diagnostics::Kind::expectedThen;
    const std::string message = "expected `" + wordText + "` at the end of the `" + keywordText + "` line";
    if (kind() != lex::TokenKind::endOfLine) {
        fail(missing, message);
        return false;
    }
    // Taken as written, so the fix is sure (Clang's rule); it goes right after the line's last token, before any
    // comment.
    const lex::TokenIndex last = lex::TokenIndex{.value = here().value - 1};
    const base::Position end = files.position(tokens.file, tokens.tokens[last].offset() + tokens.lengths[last]);
    report(missing, here(), message,
           {{.text = "add `" + wordText + "`",
             .fix = diagnostics::Fix{.sureness = diagnostics::Sureness::sure,
                                     .edits = {{.span = {.start = end, .length = 0}, .text = " " + wordText}}}}});
    return true;
}

// `if x > 0:`, Python's habit: the fix writes the word in the colon's place, or takes the colon out after `else`.
void Parser::reportHeaderColon(const std::string& keywordText, std::optional<lex::TokenKind> word) {
    const std::string article = keywordText == "if" || keywordText == "elif" || keywordText == "else" ? "an" : "a";
    const std::string lineName = article + " `" + keywordText + "` line";
    const std::string wordText = word ? std::string(lex::spelling(*word)) : "";
    const std::string message = word ? lineName + " ends with `" + wordText + "`, not `:`" : lineName + " needs no `:`";
    const std::string replacement = !word ? "" : tokens.tokens[here()].spaceBefore() ? wordText : " " + wordText;
    report(diagnostics::Kind::headerColon, here(), message,
           {{.text = word ? "write `" + wordText + "`" : "take out the `:`",
             .fix = diagnostics::Fix{.sureness = diagnostics::Sureness::sure,
                                     .edits = {{.span = tokenSpan(here()), .text = replacement}}}}});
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
