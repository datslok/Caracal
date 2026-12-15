#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"
#include "lex/token.h"
#include "parse/precedence.h"
#include "tree_text.h"

#include <string>
#include <vector>

// Lines going on to the next without brackets (docs/design/lines.md), `longLine` in every name.

namespace {

using Kinds = std::vector<std::string>;

std::string treeOf(const std::string& text) {
    const auto front = runFrontEnd(text, Through::parse);
    return treeText(front->tree, front->tokens, front->files);
}

Kinds messagesOf(const std::string& text, Through through = Through::check) {
    Kinds kinds;
    for (const diagnostics::Diagnostic& message : runFrontEnd(text, through)->collector.sorted()) {
        kinds.emplace_back(diagnostics::stableName(message.kind));
    }
    return kinds;
}

// The second text is the first on one line: the same tree, and no message for either.
void checkSameTree(const std::string& split, const std::string& whole) {
    CHECK_EQUAL(treeOf(split), treeOf(whole));
    CHECK_EQUAL(messagesOf(split, Through::parse), Kinds{});
}

} // namespace

TEST(longLineGoesOnAfterOrBeforeAnOperator) {
    checkSameTree("t := a +\n    b -\n    c\nf()\n", "t := a + b - c\nf()\n");
    checkSameTree("t := a\n    + b\n    - c\nf()\n", "t := a + b - c\nf()\n");
    checkSameTree("t := a\n        - b\n  * c\n", "t := a - b * c\n");
    checkSameTree("t = f(\n    a\n)\n    \U00002212 b\n", "t = f(a) - b\n");
    checkSameTree("t := a\n    \U00002264 b\n    and c\n    and\n    d\n", "t := a <= b and c and d\n");
}

// A comment, a blank line or CR LF between the two changes nothing.
TEST(longLineGoesOnPastCommentsAndBlankLines) {
    checkSameTree("t := a + # one\n# two\n\n    b\n", "t := a + b\n");
    checkSameTree("t := a # one\n\n  # two\n    + b\n", "t := a + b\n");
    checkSameTree("t := a\r\n    + b\r\n", "t := a + b\r\n");
}

// Inside a block the next line is indented more than the block's own lines.
TEST(longLineGoesOnInsideABlock) {
    checkSameTree("if a then\n    t = b\n        + c\n    f()\n", "if a then\n    t = b + c\n    f()\n");
    checkSameTree("if a then t = b\n    + c\nelse f()\n", "if a then t = b + c\nelse f()\n");
}

// Every operator between two values joins lines, and no other token but `not` at a line's end.
TEST(longLineJoinsAtEveryBinaryOperator) {
    for (int value = 0; value <= static_cast<int>(lex::TokenKind::thisTypeKeyword); ++value) {
        const auto kind = static_cast<lex::TokenKind>(value);
        CHECK_EQUAL(lex::isBinaryOperator(kind), parse::binaryGroup(kind).has_value());
        if (lex::isBinaryOperator(kind)) {
            const std::string symbol(lex::spelling(kind));
            const std::string right = kind == lex::TokenKind::arrow ? "f64" : "b";
            CHECK_EQUAL(treeOf("t := a " + symbol + "\n    " + right + "\n"), treeOf("t := a " + symbol + " " + right));
            CHECK_EQUAL(treeOf("t := a\n    " + symbol + " " + right + "\n"), treeOf("t := a " + symbol + " " + right));
        }
    }
    checkSameTree("t := not\n    a\n", "t := not a\n");
}

// What starts or ends a line but isn't an operator between two values joins nothing.
TEST(longLineNeedsAnOperator) {
    CHECK_EQUAL(messagesOf("f()\n    g()\n", Through::parse), (Kinds{"unexpected-indent"}));
    CHECK_EQUAL(messagesOf("a = b\n    android()\n", Through::parse), (Kinds{"unexpected-indent"}));
    CHECK_EQUAL(messagesOf("f()\n    else g()\n", Through::parse), (Kinds{"unexpected-indent", "misplaced-clause"}));
    checkSameTree("f(x) :=\n    -x\n", "f(x) := -x\n");
    checkSameTree("f(x) :=\n    return g()\n        - x\n", "f(x) :=\n    return g() - x\n");
}

TEST(longLineNotIndentedIsAnError) {
    CHECK_EQUAL(messagesOf("k := 5\np := 2\nt := k -\np\n"), (Kinds{"expected-expression", "unused-value"}));
    CHECK_EQUAL(messagesOf("k := 5\np := 2\nt := k\n- p\nprint(t)\n"), (Kinds{"unused-value"}));
    // Only a body's first line, a value, goes on at its own indent.
    CHECK_EQUAL(messagesOf("f(x: i64) :=\n    y := x\n    - x\n    return y\n"), (Kinds{"unused-value"}));
}

// At its own indent a line goes on only from a function body's first.
TEST(longLineAtTheSameIndentIsALineOfItsOwn) {
    const std::string two = "(expressionStatement (call f)) (expressionStatement (- p))";
    CHECK_EQUAL(treeOf("f()\n- p\n"), two);
    CHECK_EQUAL(treeOf("if a then\n    f()\n    - p\n"), "(ifStatement a (block " + two + "))");
    CHECK_EQUAL(treeOf("g() :=\n    h()\n    f()\n    - p\n"),
                "(function g (parameters) (block (expressionStatement (call h)) " + two + "))");
}

TEST(longLineHeaderIsIndentedMoreThanItsBlock) {
    checkSameTree("if a\n        and b then\n    f()\n", "if a and b then\n    f()\n");
    checkSameTree("while a and\n        b do\n    f()\n", "while a and b do\n    f()\n");
    checkSameTree("for i in\n        1 .. n do\n    f()\n", "for i in 1 .. n do\n    f()\n");
    checkSameTree("if a then f()\nelif b\n        or c then\n    g()\n", "if a then f()\nelif b or c then\n    g()\n");
    const std::string lined = "if a\n    and b then\n    f()\ng()\n";
    CHECK_EQUAL(messagesOf(lined, Through::parse), (Kinds{"continued-line-indent"}));
    CHECK_EQUAL(treeOf(lined), treeOf("if a and b then\n    f()\ng()\n"));
    // The line indented least counts, and a line inside brackets doesn't.
    CHECK_EQUAL(messagesOf("if a\n        and b\n    and c then\n    f()\n", Through::parse),
                (Kinds{"continued-line-indent"}));
    checkSameTree("if f(\n    a) then\n    g()\n", "if f(a) then\n    g()\n");
    // The next statement starts afresh.
    checkSameTree("t := a\n    + b\nif c then\n    f()\n", "t := a + b\nif c then\n    f()\n");
}

TEST(longLineGoesOnAtAnElse) {
    checkSameTree("t := if a then 1\n    else if b then 0\n    else 2\n", "t := if a then 1 else if b then 0 else 2\n");
    checkSameTree("t := if a\n    then 1\n    else 2\n", "t := if a then 1 else 2\n");
    checkSameTree("if a then t = if b then 1\n    else 2\nelse f()\n", "if a then t = if b then 1 else 2\nelse f()\n");
}

// One value below a function's `:=` is what it gives, as on the `:=` line.
TEST(longLineBodyOfOneValueIsWhatAFunctionGives) {
    checkSameTree("s(x) :=\n    if x > 0 then 1\n    else if x == 0 then 0\n    else -1\nf()\n",
                  "s(x) := if x > 0 then 1 else if x == 0 then 0 else -1\nf()\n");
    checkSameTree("e(m, v) :=\n    0.5 * m\n    + v\n        - 2\n", "e(m, v) := 0.5 * m + v - 2\n");
    checkSameTree("V := struct\n    x: f64\n    size(self) :=\n        self.x\n    y: f64\n",
                  "V := struct\n    x: f64\n    size(self) := self.x\n    y: f64\n");
    checkSameTree("f(x) :=\n    g(y) :=\n        y\n    return g(x)\n", "f(x) :=\n    g(y) := y\n    return g(x)\n");
    checkSameTree("f(x) := g(x)\n", "f(x) :=\n    g(x)\n");
}

// More lines need `return`; calls may stand alone, as before.
TEST(longLineBodyOfMoreLinesNeedsReturn) {
    CHECK_EQUAL(messagesOf("f(x: i64) :=\n    print(x)\n    x + 1\nf(1)\n"), (Kinds{"unused-value"}));
    CHECK_EQUAL(messagesOf("f(x: i64) :=\n    if x > 0 then 1\n    else 2\n    print(x)\nf(1)\n"),
                (Kinds{"unused-value"}));
    CHECK_EQUAL(messagesOf("f(x: i64) :=\n    print(x)\n    print(x)\nf(1)\n"), Kinds{});
}

TEST(longLineProgramsRun) {
    const ProgramRun run = buildAndRun("longLines", R"(sign(x) :=
    if x > 0 then 1
    else if x == 0 then 0
    else -1

energy(m: f64, v: f64, h: f64) :=
    0.5 * m * v^2
    + m * 10 * h

five() := 5
viaBlock() :=
    five()
greet() :=
    print(42)

print(sign(7), sign(0), sign(-2.5))
print(energy(2, 3, 1))
print(viaBlock())
greet()
k := 5
p := 2
t := k
    - p
u := k +
    p
print(t, u)
if k > 3
        and p > 3 then
    print(1)
elif k > 3 and
        p > 1 then
    print(2)
)");
    CHECK_EQUAL(run.output, "1 0 -1\n29.0\n5\n42\n3 7\n2\n");
}
