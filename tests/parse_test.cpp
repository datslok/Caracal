#include "test.h"

#include "compile_helpers.h"

#include <string>
#include <vector>

namespace {

// The tree as text, a node per word, an error marked with "!".
std::string treeOf(const FrontEnd& front) {
    std::string text;
    for (const parse::Node& node : front.tree) {
        const char* names[] = {"name", "integer", "callStart", "call", "statement"};
        text +=
            (text.empty() ? "" : " ") + std::string(names[static_cast<int>(node.kind)]) + (node.hasError ? "!" : "");
    }
    return text;
}

} // namespace

TEST(aCallIsItsCalleeThenItsArgumentThenItself) {
    auto front = runFrontEnd("print(42)\n");
    CHECK_EQUAL(treeOf(*front), "name callStart integer call statement");
    CHECK(front->collector.empty());
}

TEST(callsNest) {
    auto front = runFrontEnd("f(g(1))\n");
    CHECK_EQUAL(treeOf(*front), "name callStart name callStart integer call call statement");
}

TEST(aCallMayHaveNoArgument) {
    auto front = runFrontEnd("f()\n");
    CHECK_EQUAL(treeOf(*front), "name callStart call statement");
}

TEST(callsChain) {
    auto front = runFrontEnd("f(1)(2)\n");
    CHECK_EQUAL(treeOf(*front), "name callStart integer call callStart integer call statement");
}

TEST(eachLineIsAStatement) {
    auto front = runFrontEnd("x\n42\n");
    CHECK_EQUAL(treeOf(*front), "name statement integer statement");
}

// Deep nesting runs on the parser's own stack, not the compiler's.
TEST(deepNestingDoesNotOverflow) {
    const int depth = 100000;
    std::string text;
    for (int level = 0; level < depth; ++level) {
        text += "f(";
    }
    text += "1" + std::string(depth, ')') + "\n";
    auto front = runFrontEnd(text);
    CHECK_EQUAL(front->tree.size(), 3 * depth + 2);
}

TEST(aMissingClosingBracketIsAMessage) {
    CHECK_EQUAL(messagesFor("print(42\n"), (Lines{"1:9 expected-closing-bracket: expected `)` to close the call (0)"}));
}

TEST(aMissingArgumentIsAMessage) {
    CHECK_EQUAL(messagesFor("print(()\n"),
                (Lines{"1:7 expected-expression: expected an expression, such as a name or a number (1)"}));
}

TEST(twoThingsOnALineIsAMessage) {
    CHECK_EQUAL(messagesFor("print 42\n"),
                (Lines{"1:7 expected-end-of-line: expected the end of the line; one statement goes on a line (2)"}));
}

// A line that couldn't be read is one message and an empty statement; the next line parses as usual.
TEST(parsingGoesOnAtTheNextLine) {
    auto front = runFrontEnd("print(42 7)\nprint(1)\n)\nprint(2)\n");
    const std::string firstTwoLines = "statement! name callStart integer call statement";
    const std::string lastTwoLines = "statement! name callStart integer call statement";
    CHECK_EQUAL(treeOf(*front), firstTwoLines + " " + lastTwoLines);
    CHECK_EQUAL(messagesOf(*front),
                (Lines{"1:10 expected-closing-bracket: expected `)` to close the call (1)",
                       "3:1 expected-expression: expected an expression, such as a name or a number (1)"}));
}

// The lexer already reported the bad character; the parser adds nothing about it.
TEST(anErrorTokenGivesNoSecondMessage) {
    CHECK_EQUAL(messagesFor("print($)\n"), (Lines{"1:7 unexpected-character: unexpected character `$` (1)"}));
}
