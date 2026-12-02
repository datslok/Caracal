#include "check/check.h"

#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace check {

namespace {

// What an expression turned out to be, kept on a stack while the tree is read children first.
enum class OperandKind {
    integer,
    // A call that gives no value, such as print(1).
    nothing,
    // The built-in function print itself, before it is called.
    print,
    // Where a call's arguments begin.
    callStart,
    // Something already reported: every check accepts it in silence, so one mistake gives one message.
    error,
};

struct Operand {
    OperandKind kind;
    base::Span span;
    program::ValueId value = {};
};

class Checker {
public:
    Checker(const parse::Tree& tree, const lex::TokenizedFile& tokens, const base::Interner& names,
            const source::SourceFiles& files, diagnostics::Collector& collector)
        : tree(tree), tokens(tokens), names(names), files(files), collector(collector), print(names.find("print")) {}

    program::Program run() {
        for (const parse::NodeRange& statement : parse::topLevelStatements(tree)) {
            checkStatement(statement);
        }
        return std::move(result);
    }

private:
    // So far a line holding calls, names and whole numbers; anything else the parser reads gets one message until
    // the `checker` step (ROADMAP.md). A line the parser couldn't read already has its message.
    void checkStatement(const parse::NodeRange& statement) {
        const parse::NodeKind root = nodeAt(statement.end - 1).kind;
        if (root == parse::NodeKind::errorStatement || root == parse::NodeKind::invalidDefinition) {
            return;
        }
        if (root != parse::NodeKind::expressionStatement || !onlyCalls(statement)) {
            report(diagnostics::Kind::notBuiltYet, spanOf(nodeAt(statement.begin).token),
                   "not built yet; so far Caracal runs only `print` of whole numbers");
            return;
        }
        for (std::size_t index = statement.begin; index < statement.end; ++index) {
            visit(nodeAt(index));
        }
    }

    bool onlyCalls(const parse::NodeRange& statement) const {
        for (std::size_t index = statement.begin; index + 1 < statement.end; ++index) {
            switch (nodeAt(index).kind) {
            case parse::NodeKind::name:
            case parse::NodeKind::integer:
            case parse::NodeKind::callStart:
            case parse::NodeKind::call:
                break;
            default:
                return false;
            }
        }
        return true;
    }

    const parse::Node& nodeAt(std::size_t index) const {
        return tree[parse::NodeIndex{.value = static_cast<std::uint32_t>(index)}];
    }

    void visit(const parse::Node& node) {
        switch (node.kind) {
        case parse::NodeKind::name:
            return name(node);
        case parse::NodeKind::integer:
            return integer(node);
        case parse::NodeKind::callStart:
            operands.push_back({.kind = OperandKind::callStart, .span = spanOf(node.token)});
            return;
        case parse::NodeKind::call:
            return call(node);
        case parse::NodeKind::expressionStatement:
            operands.pop_back();
            return;
        default:
            throw std::logic_error(std::string("the checker can't visit a ") + parse::nameOf(node.kind));
        }
    }

    void name(const parse::Node& node) {
        const base::Span span = spanOf(node.token);
        const base::NameId id{.value = tokens.tokens[node.token].payload()};
        if (print && id == *print) {
            operands.push_back({.kind = OperandKind::print, .span = span});
            return;
        }
        report(diagnostics::Kind::unknownName, span, std::format("`{}` isn't defined", names.text(id)));
        operands.push_back({.kind = OperandKind::error, .span = span});
    }

    void integer(const parse::Node& node) {
        const base::Span span = spanOf(node.token);
        const std::uint64_t value = tokens.integers[lex::IntegerId{.value = tokens.tokens[node.token].payload()}];
        if (value > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
            report(diagnostics::Kind::numberTooLarge, span,
                   std::format("`{}` is too large for an i64; the largest is 9223372036854775807", value));
            operands.push_back({.kind = OperandKind::error, .span = span});
            return;
        }
        const program::ValueId id =
            result.values.push({.type = program::Type::i64, .integer = static_cast<std::int64_t>(value)});
        operands.push_back({.kind = OperandKind::integer, .span = span, .value = id});
    }

    void call(const parse::Node& node) {
        std::vector<Operand> arguments;
        while (operands.back().kind != OperandKind::callStart) {
            arguments.insert(arguments.begin(), operands.back());
            operands.pop_back();
        }
        operands.pop_back();
        const Operand callee = operands.back();
        operands.pop_back();
        const base::Span closing = spanOf(node.token);
        const base::Span whole = {.start = callee.span.start,
                                  .length = closing.start.value + closing.length - callee.span.start.value};
        operands.push_back({.kind = checkCall(callee, arguments), .span = whole});
    }

    OperandKind checkCall(const Operand& callee, const std::vector<Operand>& arguments) {
        if (callee.kind == OperandKind::error) {
            return OperandKind::error;
        }
        if (callee.kind != OperandKind::print) {
            report(diagnostics::Kind::notCallable, callee.span, "this can't be called; it isn't a function");
            return OperandKind::error;
        }
        if (arguments.size() != 1) {
            report(diagnostics::Kind::wrongArgumentCount, callee.span,
                   std::format("`print` takes 1 argument, but was given {}", arguments.size()));
            return OperandKind::error;
        }
        const Operand& argument = arguments.front();
        if (argument.kind == OperandKind::error) {
            return OperandKind::error;
        }
        if (argument.kind != OperandKind::integer) {
            report(diagnostics::Kind::wrongArgumentType, argument.span,
                   argument.kind == OperandKind::nothing ? "this gives no value for `print` to print"
                                                         : "`print` can't print a function");
            return OperandKind::error;
        }
        result.topLevel.push_back({.kind = program::StatementKind::print, .argument = argument.value});
        return OperandKind::nothing;
    }

    base::Span spanOf(lex::TokenIndex token) const {
        return {.start = files.position(tokens.file, tokens.tokens[token].offset()), .length = tokens.lengths[token]};
    }

    void report(diagnostics::Kind kind, base::Span span, std::string message) {
        collector.report({.kind = kind, .span = span, .message = std::move(message)});
    }

    const parse::Tree& tree;
    const lex::TokenizedFile& tokens;
    const base::Interner& names;
    const source::SourceFiles& files;
    diagnostics::Collector& collector;
    std::optional<base::NameId> print;
    std::vector<Operand> operands;
    program::Program result;
};

} // namespace

program::Program checkFile(const parse::Tree& tree, const lex::TokenizedFile& tokens, const base::Interner& names,
                           const source::SourceFiles& files, diagnostics::Collector& collector) {
    return Checker(tree, tokens, names, files, collector).run();
}

} // namespace check
