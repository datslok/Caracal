#include "parse/parse.h"

#include <cstddef>
#include <string>
#include <vector>

namespace parse {

namespace {

enum class State {
    // An expression: a name or number, then its calls.
    expression,
    // After an expression: a `(` starts a call.
    calls,
    // After a call's argument: its `)`.
    callEnd,
    // The line's end.
    statementEnd,
};

class Parser {
public:
    Parser(const lex::TokenizedFile& tokens, const source::SourceFiles& files, diagnostics::Collector& collector)
        : tokens(tokens), files(files), collector(collector) {}

    Tree run() {
        while (kind() != lex::TokenKind::endOfFile) {
            parseStatement();
        }
        return std::move(tree);
    }

private:
    void parseStatement() {
        statementStart = tree.size();
        failed = false;
        states = {State::statementEnd, State::expression};
        while (!states.empty()) {
            const State state = states.back();
            states.pop_back();
            step(state);
        }
    }

    void step(State state) {
        switch (state) {
        case State::expression:
            return expression();
        case State::calls:
            return calls();
        case State::callEnd:
            return callEnd();
        case State::statementEnd:
            return statementEnd();
        }
    }

    void expression() {
        if (kind() == lex::TokenKind::name) {
            add(NodeKind::name);
        } else if (kind() == lex::TokenKind::integer) {
            add(NodeKind::integer);
        } else {
            fail(diagnostics::Kind::expectedExpression, "expected an expression, such as a name or a number");
            return;
        }
        ++current;
        states.push_back(State::calls);
    }

    void calls() {
        if (kind() != lex::TokenKind::leftParen) {
            return;
        }
        add(NodeKind::callStart);
        ++current;
        if (kind() == lex::TokenKind::rightParen) {
            add(NodeKind::call);
            ++current;
            states.push_back(State::calls);
            return;
        }
        states.push_back(State::calls);
        states.push_back(State::callEnd);
        states.push_back(State::expression);
    }

    void callEnd() {
        if (kind() != lex::TokenKind::rightParen) {
            fail(diagnostics::Kind::expectedClosingBracket, "expected `)` to close the call");
            return;
        }
        add(NodeKind::call);
        ++current;
    }

    void statementEnd() {
        if (kind() != lex::TokenKind::endOfLine && !failed) {
            fail(diagnostics::Kind::expectedEndOfLine, "expected the end of the line; one statement goes on a line");
        }
        // Recovery: skip what's left of the line (Rust's recover_stmt, made simple by lines).
        while (kind() != lex::TokenKind::endOfLine && kind() != lex::TokenKind::endOfFile) {
            ++current;
        }
        if (failed) {
            tree.truncate(statementStart);
        }
        tree.push({.kind = NodeKind::statement, .hasError = failed, .token = lex::TokenIndex{.value = current}});
        if (kind() == lex::TokenKind::endOfLine) {
            ++current;
        }
    }

    // One message per line: the first problem is reported, the rest of the line skipped. An error token already
    // has its message from the lexer, so it adds none.
    void fail(diagnostics::Kind messageKind, std::string message) {
        if (!failed && kind() != lex::TokenKind::error) {
            const lex::TokenIndex at{.value = current};
            const lex::Token& token = tokens.tokens[at];
            collector.report(
                {.kind = messageKind,
                 .span = base::Span{.start = files.position(tokens.file, token.offset()), .length = tokens.lengths[at]},
                 .message = std::move(message)});
        }
        failed = true;
        // Only the line's end is left to do, which skips the rest of the line.
        if (states.size() > 1) {
            states.resize(1);
        }
    }

    lex::TokenKind kind() const {
        return tokens.tokens[lex::TokenIndex{.value = current}].kind();
    }

    void add(NodeKind nodeKind) {
        tree.push({.kind = nodeKind, .token = lex::TokenIndex{.value = current}});
    }

    const lex::TokenizedFile& tokens;
    const source::SourceFiles& files;
    diagnostics::Collector& collector;
    Tree tree;
    std::vector<State> states;
    std::uint32_t current = 0;
    std::size_t statementStart = 0;
    bool failed = false;
};

} // namespace

Tree parseFile(const lex::TokenizedFile& tokens, const source::SourceFiles& files, diagnostics::Collector& collector) {
    return Parser(tokens, files, collector).run();
}

} // namespace parse
