#include "tree_text.h"

#include <cstdint>
#include <stdexcept>
#include <vector>

namespace {

// A subtree printed so far; a start stays apart until the node that runs back to it takes it.
struct Printed {
    parse::NodeKind kind;
    std::string text;
};

bool isOperator(parse::NodeKind kind) {
    return kind == parse::NodeKind::prefixOperator || kind == parse::NodeKind::infixOperator ||
           kind == parse::NodeKind::comparison || kind == parse::NodeKind::conversion ||
           kind == parse::NodeKind::assignment;
}

bool isLeafWithText(parse::NodeKind kind) {
    return kind == parse::NodeKind::name || kind == parse::NodeKind::integer || kind == parse::NodeKind::decimal ||
           kind == parse::NodeKind::boolean || kind == parse::NodeKind::bindingName ||
           kind == parse::NodeKind::targetName || kind == parse::NodeKind::argumentName ||
           kind == parse::NodeKind::functionStart || kind == parse::NodeKind::lastPosition;
}

class TreePrinter {
public:
    TreePrinter(const parse::Tree& tree, const lex::TokenizedFile& tokens, const source::SourceFiles& files)
        : tree(tree), tokens(tokens), files(files) {}

    void add(parse::NodeIndex index) {
        const parse::Node& node = tree[index];
        const parse::Shape shape = parse::shapeOf(node.kind);
        std::vector<Printed> children =
            shape.children == parse::untilStart ? takeUntil(shape.start) : takeLast(shape.children);
        printed.push_back({.kind = node.kind, .text = textOf(index, children)});
    }

    std::string finish() const {
        std::string text;
        for (const Printed& statement : printed) {
            text += (text.empty() ? "" : " ") + statement.text;
        }
        return text;
    }

private:
    std::vector<Printed> takeLast(int count) {
        if (static_cast<int>(printed.size()) < count) {
            throw std::logic_error("a node has fewer children than its shape says");
        }
        std::vector<Printed> children(printed.end() - count, printed.end());
        printed.resize(printed.size() - count);
        return children;
    }

    std::vector<Printed> takeUntil(parse::NodeKind start) {
        std::size_t first = printed.size();
        while (first > 0 && printed[first - 1].kind != start) {
            --first;
        }
        if (first == 0) {
            throw std::logic_error(std::string("no ") + parse::nameOf(start) + " before its node");
        }
        std::vector<Printed> children(printed.begin() + static_cast<std::ptrdiff_t>(first - 1), printed.end());
        printed.resize(first - 1);
        return children;
    }

    std::string textOf(parse::NodeIndex index, const std::vector<Printed>& children) const {
        const parse::Node& node = tree[index];
        const std::string mark = tree.errorReceipts.contains(index) ? "!" : "";
        if (isLeafWithText(node.kind)) {
            return std::string(tokenText(node.token)) + mark;
        }
        if (node.kind == parse::NodeKind::callStart || node.kind == parse::NodeKind::indexStart) {
            return children.front().text + mark;
        }
        std::string head = isOperator(node.kind) ? std::string(lex::spelling(kindOf(node.token)))
                                                 : std::string(parse::nameOf(node.kind));
        if (node.kind == parse::NodeKind::chainedComparison) {
            head = "chain" + std::string(lex::spelling(kindOf(node.token)));
        }
        std::string text = "(" + head + mark;
        for (const Printed& child : children) {
            // A start with no children of its own is only a bracket; a call's start is its callee.
            if (parse::shapeOf(child.kind).children == 0 && isStart(child.kind)) {
                continue;
            }
            text += " " + child.text;
        }
        if (children.empty() && !isStart(node.kind)) {
            return head + mark;
        }
        return text + ")";
    }

    static bool isStart(parse::NodeKind kind) {
        switch (kind) {
        case parse::NodeKind::parenStart:
        case parse::NodeKind::listStart:
        case parse::NodeKind::blockStart:
        case parse::NodeKind::ifStart:
        case parse::NodeKind::elifStart:
        case parse::NodeKind::elseStart:
        case parse::NodeKind::whileStart:
        case parse::NodeKind::forStart:
        case parse::NodeKind::parametersStart:
        case parse::NodeKind::unpackStart:
        case parse::NodeKind::valuesStart:
            return true;
        default:
            return false;
        }
    }

    lex::TokenKind kindOf(lex::TokenIndex token) const {
        return tokens.tokens[token].kind();
    }

    std::string_view tokenText(lex::TokenIndex token) const {
        return files.text(tokens.file).substr(tokens.tokens[token].offset(), tokens.lengths[token]);
    }

    const parse::Tree& tree;
    const lex::TokenizedFile& tokens;
    const source::SourceFiles& files;
    std::vector<Printed> printed;
};

} // namespace

std::string treeText(const parse::Tree& tree, const lex::TokenizedFile& tokens, const source::SourceFiles& files) {
    TreePrinter printer(tree, tokens, files);
    for (std::uint32_t index = 0; index < tree.size(); ++index) {
        printer.add({.value = index});
    }
    return printer.finish();
}
