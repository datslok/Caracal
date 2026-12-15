#include "test.h"

#include "compile_helpers.h"
#include "tree_text.h"

#include <string>
#include <vector>

namespace {

struct Parsed {
    std::string tree;
    // Each message's stable name, in the order of the source.
    std::vector<std::string> messages;
};

Parsed parsed(std::string text) {
    auto front = runFrontEnd(std::move(text), Through::parse);
    Parsed result{.tree = treeText(front->tree, front->tokens, front->files), .messages = {}};
    for (const diagnostics::Diagnostic& message : front->collector.sorted()) {
        result.messages.emplace_back(diagnostics::stableName(message.kind));
    }
    return result;
}

// One line holding an expression, printed without its statement around it.
std::string expression(const std::string& text) {
    const Parsed result = parsed(text + "\n");
    const std::string prefix = "(expressionStatement ";
    if (!result.messages.empty() || !result.tree.starts_with(prefix)) {
        return "not one expression: " + result.tree;
    }
    return result.tree.substr(prefix.size(), result.tree.size() - prefix.size() - 1);
}

// The one message an expression gives, its line becoming an error statement.
std::string refused(const std::string& text) {
    const Parsed result = parsed(text + "\n");
    if (result.tree != "errorStatement!" || result.messages.size() != 1) {
        return "not one refused line: " + result.tree;
    }
    return result.messages.front();
}

using Messages = std::vector<std::string>;

} // namespace

// Calls

TEST(aCallIsItsCalleeThenItsArguments) {
    CHECK_EQUAL(expression("print(42)"), "(call print 42)");
    CHECK_EQUAL(expression("f(1, 2, x)"), "(call f 1 2 x)");
    CHECK_EQUAL(expression("f()"), "(call f)");
}

TEST(callsNestAndChain) {
    CHECK_EQUAL(expression("f(g(1))"), "(call f (call g 1))");
    CHECK_EQUAL(expression("f(1)(2)"), "(call (call f 1) 2)");
    CHECK_EQUAL(expression("f(a + 1, -b)"), "(call f (+ a 1) (- b))");
}

TEST(anArgumentMayBeNamed) {
    CHECK_EQUAL(expression("simulate(1000, damping = 0.3)"), "(call simulate 1000 (namedArgument damping 0.3))");
    CHECK_EQUAL(expression("f(a = g(b = 1), c = x + 1)"),
                "(call f (namedArgument a (call g (namedArgument b 1))) (namedArgument c (+ x 1)))");
}

// Which parameter an unnamed one after a named one meant is known only to the checker, which names it in its fix.
TEST(anUnnamedArgumentAfterANamedOneIsReadForTheChecker) {
    CHECK_EQUAL(expression("f(a = 1, 2)"), "(call f (namedArgument a 1) 2)");
}

TEST(onlyACallsArgumentIsNamedWithEqual) {
    CHECK_EQUAL(refused("print((a = 1))"), "expected-closing-bracket");
    CHECK_EQUAL(refused("print(a[b = 1])"), "expected-closing-bracket");
}

// Maths order

TEST(timesComesBeforePlus) {
    CHECK_EQUAL(expression("a + b * c"), "(+ a (* b c))");
    CHECK_EQUAL(expression("a * b + c"), "(+ (* a b) c)");
}

TEST(plusAndMinusGoLeftToRight) {
    CHECK_EQUAL(expression("a - b - c"), "(- (- a b) c)");
    CHECK_EQUAL(expression("a - b + c"), "(+ (- a b) c)");
}

TEST(timesThenDivideIsFine) {
    CHECK_EQUAL(expression("a * b / c"), "(/ (* a b) c)");
    CHECK_EQUAL(expression("a * b // c"), "(// (* a b) c)");
    CHECK_EQUAL(expression("a / b + c"), "(+ (/ a b) c)");
}

TEST(aSignComesAfterAPowerAsInMaths) {
    CHECK_EQUAL(expression("-x^2"), "(- (^ x 2))");
    CHECK_EQUAL(expression("-a * b"), "(* (- a) b)");
    CHECK_EQUAL(expression("-a % b"), "(% (- a) b)");
    CHECK_EQUAL(expression("+x"), "(+ x)");
}

TEST(aTowerOfPowersReadsTopDown) {
    CHECK_EQUAL(expression("2^3^2"), "(^ 2 (^ 3 2))");
    CHECK_EQUAL(expression("x^-1"), "(^ x (- 1))");
    CHECK_EQUAL(expression("2^-x^2"), "(^ 2 (- (^ x 2)))");
}

TEST(superscriptsArePowers) {
    CHECK_EQUAL(expression("x\U000000B2 + 1"), "(+ (^ x \U000000B2) 1)");
    CHECK_EQUAL(expression("r\U0000207B\U000000B9"), "(^ r (- \U000000B9))");
}

TEST(bracketsAreKept) {
    CHECK_EQUAL(expression("(a + b) * c"), "(* (paren (+ a b)) c)");
    CHECK_EQUAL(expression("((1))"), "(paren (paren 1))");
}

TEST(decimalsAreOperands) {
    CHECK_EQUAL(expression("0.5 * m * v^2"), "(* (* 0.5 m) (^ v 2))");
}

TEST(rangesTakeWholeSums) {
    CHECK_EQUAL(expression("1 .. n - 1"), "(.. 1 (- n 1))");
    CHECK_EQUAL(expression("0 ..< n"), "(..< 0 n)");
}

// All four of maths' intervals (docs/design/intervals.md).
TEST(aLessBesideAnEndLeavesItOut) {
    CHECK_EQUAL(expression("0 <.. 1"), "(<.. 0 1)");
    CHECK_EQUAL(expression("0 <..< 1"), "(<..< 0 1)");
    CHECK_EQUAL(expression("a + 1 <..< b - 1"), "(<..< (+ a 1) (- b 1))");
}

// `by` binds below `..`, its step a whole sum (docs/design/syntax.md, the table).
TEST(aStepComesAfterAnInterval) {
    CHECK_EQUAL(expression("0 .. n - 1 by 2"), "(by (.. 0 (- n 1)) 2)");
    CHECK_EQUAL(expression("10 .. 0 by -1"), "(by (.. 10 0) (- 1))");
    CHECK_EQUAL(expression("0.0 <.. 1.0 by dt * 2"), "(by (<.. 0.0 1.0) (* dt 2))");
    CHECK_EQUAL(expression("r by 2"), "(by r 2)");
}

TEST(inTestsAgainstAWholeInterval) {
    CHECK_EQUAL(expression("x in 0 .. n - 1"), "(in x (.. 0 (- n 1)))");
    CHECK_EQUAL(expression("x \U00002208 0 <.. 1"), "(in x (<.. 0 1))");
    CHECK_EQUAL(expression("x in 0 .. 10 by 2"), "(in x (by (.. 0 10) 2))");
    CHECK_EQUAL(expression("x in a .. b and y in c .. d"), "(and (in x (.. a b)) (in y (.. c d)))");
    CHECK_EQUAL(expression("(x in r) == found"), "(== (paren (in x r)) found)");
}

// `[ ]` after a name labels a box or indexes (docs/design/syntax.md, brackets); its parts are whole expressions.
TEST(squareBracketsFollowAnOperand) {
    CHECK_EQUAL(expression("Interval[f64]"), "(index Interval f64)");
    CHECK_EQUAL(expression("u[i - 1] + u[i + 1]"), "(+ (index u (- i 1)) (index u (+ i 1)))");
    CHECK_EQUAL(expression("grid[i, j]"), "(index grid i j)");
    CHECK_EQUAL(expression("f(x)[0]"), "(index (call f x) 0)");
    CHECK_EQUAL(expression("u[f(i)]"), "(index u (call f i))");
}

TEST(aBracketClosesWithItsOwnKind) {
    CHECK_EQUAL(refused("u[i)"), "expected-closing-bracket");
    CHECK_EQUAL(refused("f(i]"), "expected-closing-bracket");
    CHECK_EQUAL(refused("[1, 2)"), "expected-closing-bracket");
    CHECK_EQUAL(refused("(1, 2]"), "expected-closing-bracket");
}

// `[ ]` where an operand starts is a list, its elements whole expressions (docs/design/lists.md); `[]` holds none.
TEST(squareBracketsAloneMakeAList) {
    CHECK_EQUAL(parsed("xs := [1, 2.5]\n").tree, "(definition xs (list 1 2.5))");
    CHECK_EQUAL(parsed("xs := []\n").tree, "(definition xs (list))");
    CHECK_EQUAL(expression("[f(x), a + b, [1]]"), "(list (call f x) (+ a b) (list 1))");
    CHECK_EQUAL(expression("[1, 2][0]"), "(index (list 1 2) 0)");
    CHECK_EQUAL(expression("-[1][0]"), "(- (index (list 1) 0))");
}

// `last` is the last position, only inside `[ ]` after a value (docs/design/intervals.md). Messages:
// tests/messages/parse/fail_last_outside_brackets.car
TEST(lastIsAPositionOnlyInsideIndexBrackets) {
    CHECK_EQUAL(expression("u[last]"), "(index u last)");
    CHECK_EQUAL(expression("u[last - 1] + u[f(last)]"), "(+ (index u (- last 1)) (index u (call f last)))");
    CHECK_EQUAL(parsed("x := last\n").messages, Messages{"last-outside-brackets"});
    CHECK_EQUAL(refused("f(last)"), "last-outside-brackets");
    CHECK_EQUAL(refused("[last]"), "last-outside-brackets");
}

// Messages: tests/messages/parse/fail_brackets_needed.car
TEST(aRangeTakesOneStep) {
    CHECK_EQUAL(refused("0 .. 10 by 2 by 3"), "brackets-needed");
    CHECK_EQUAL(refused("0 .. 10 by 2 .. 20"), "brackets-needed");
    CHECK_EQUAL(refused("0 <.. 1 ..< 2"), "brackets-needed");
}

// `in` never chains (the user's rule, docs/design/syntax.md). Messages: tests/messages/parse/fail_mixed_chain.car
TEST(inNeverChains) {
    CHECK_EQUAL(refused("a < b in r"), "mixed-chain");
    CHECK_EQUAL(refused("x in r == found"), "mixed-chain");
    CHECK_EQUAL(refused("x in r in s"), "mixed-chain");
    CHECK_EQUAL(refused("not x in r"), "brackets-needed");
}

// Conversions (docs/design/syntax.md): `->` below arithmetic, above comparisons.

TEST(anArrowConvertsAllOnItsLeft) {
    CHECK_EQUAL(expression("x -> f32"), "(-> x f32)");
    CHECK_EQUAL(expression("a + b -> f64"), "(-> (+ a b) f64)");
    CHECK_EQUAL(expression("-x^2 -> f64"), "(-> (- (^ x 2)) f64)");
    CHECK_EQUAL(expression("a -> f64 -> f32"), "(-> (-> a f64) f32)");
    CHECK_EQUAL(expression("(i -> f64) * dt"), "(* (paren (-> i f64)) dt)");
    CHECK_EQUAL(expression("f(x -> f64, y)"), "(call f (-> x f64) y)");
}

TEST(comparisonsComeAfterAnArrow) {
    CHECK_EQUAL(expression("speed -> f64 < limit"), "(< (-> speed f64) limit)");
    CHECK_EQUAL(expression("limit > speed -> f64"), "(> limit (-> speed f64))");
    CHECK_EQUAL(expression("0 < x -> f64 < 1"), "(chain< (< 0 (-> x f64)) 1)");
}

// Messages: tests/messages/parse/fail_brackets_needed.car
TEST(anOperatorAfterAnArrowsTypeNeedsBrackets) {
    CHECK_EQUAL(refused("i -> f64 * dt"), "brackets-needed");
    CHECK_EQUAL(refused("a + b -> f64 * 2"), "brackets-needed");
    CHECK_EQUAL(refused("i -> f64 + 1"), "brackets-needed");
    CHECK_EQUAL(refused("i -> f64 / 2"), "brackets-needed");
    CHECK_EQUAL(refused("i -> i64 % 2"), "brackets-needed");
    CHECK_EQUAL(refused("x -> f64 ^ 2"), "brackets-needed");
}

TEST(anArrowBesideARangeNeedsBrackets) {
    CHECK_EQUAL(refused("1 .. n -> u8"), "brackets-needed");
    CHECK_EQUAL(refused("i -> u8 .. n"), "brackets-needed");
}

TEST(anArrowTakesATypeName) {
    CHECK_EQUAL(refused("x -> 2"), "expected-name");
    CHECK_EQUAL(refused("x -> (f64)"), "expected-name");
    CHECK_EQUAL(refused("x -> -f64"), "expected-name");
}

// Comparisons and logic

TEST(comparisonsComeAfterArithmetic) {
    CHECK_EQUAL(expression("a < b + 1"), "(< a (+ b 1))");
    CHECK_EQUAL(expression("n * 2 >= m"), "(>= (* n 2) m)");
}

TEST(comparisonsPointingOneWayChain) {
    CHECK_EQUAL(expression("0 < x <= 1"), "(chain<= (< 0 x) 1)");
    CHECK_EQUAL(expression("0 < x \U00002264 1"), "(chain<= (< 0 x) 1)");
    CHECK_EQUAL(expression("a > b >= c"), "(chain>= (> a b) c)");
    CHECK_EQUAL(expression("a == b == c"), "(chain== (== a b) c)");
    CHECK_EQUAL(expression("a < b < c < d"), "(chain< (chain< (< a b) c) d)");
    CHECK_EQUAL(expression("a < b + 1 < c"), "(chain< (< a (+ b 1)) c)");
}

TEST(notAndAndOrComeLast) {
    CHECK_EQUAL(expression("not a and b"), "(and (not a) b)");
    CHECK_EQUAL(expression("a < b and c"), "(and (< a b) c)");
    CHECK_EQUAL(expression("a and b and c"), "(and (and a b) c)");
    CHECK_EQUAL(expression("a or b or c"), "(or (or a b) c)");
    CHECK_EQUAL(expression("(a and b) or c"), "(or (paren (and a b)) c)");
    CHECK_EQUAL(expression("not (a == b)"), "(not (paren (== a b)))");
    CHECK_EQUAL(expression("a and not b"), "(and a (not b))");
}

// Brackets when the order is unclear (docs/design/syntax.md); messages: tests/messages/parse/fail_brackets_needed.car

TEST(remainderMixedWithArithmeticNeedsBrackets) {
    CHECK_EQUAL(refused("i + 1 % n"), "brackets-needed");
    CHECK_EQUAL(refused("a % b + c"), "brackets-needed");
    CHECK_EQUAL(refused("a % b * c"), "brackets-needed");
    CHECK_EQUAL(refused("a * b % c"), "brackets-needed");
    CHECK_EQUAL(refused("a % b % c"), "brackets-needed");
    CHECK_EQUAL(expression("(i + 1) % n"), "(% (paren (+ i 1)) n)");
}

TEST(anythingAfterADivisionNeedsBrackets) {
    CHECK_EQUAL(refused("x / 2 * pi"), "brackets-needed");
    CHECK_EQUAL(refused("a / b / c"), "brackets-needed");
    CHECK_EQUAL(refused("a // b * c"), "brackets-needed");
    CHECK_EQUAL(refused("a / b // c"), "brackets-needed");
    CHECK_EQUAL(refused("a + b / c * d"), "brackets-needed");
}

TEST(andWithOrNeedsBrackets) {
    CHECK_EQUAL(refused("a and b or c"), "brackets-needed");
    CHECK_EQUAL(refused("a or b and c"), "brackets-needed");
}

TEST(notBeforeAComparisonNeedsBrackets) {
    CHECK_EQUAL(refused("not a == b"), "brackets-needed");
    CHECK_EQUAL(refused("not a < b"), "brackets-needed");
    CHECK_EQUAL(refused("not a + b"), "brackets-needed");
    CHECK_EQUAL(refused("not not a"), "brackets-needed");
    CHECK_EQUAL(refused("a == not b"), "brackets-needed");
    CHECK_EQUAL(refused("a + not b"), "brackets-needed");
}

TEST(aRangeIsMadeOnce) {
    CHECK_EQUAL(refused("1 .. 2 .. 3"), "brackets-needed");
    CHECK_EQUAL(refused("1 .. 2 ..< 3"), "brackets-needed");
}

// Messages: tests/messages/parse/fail_mixed_chain.car
TEST(comparisonsPointingDifferentWaysDontChain) {
    CHECK_EQUAL(refused("a < b > c"), "mixed-chain");
    CHECK_EQUAL(refused("a <= b >= c"), "mixed-chain");
    CHECK_EQUAL(refused("a == b < c"), "mixed-chain");
    CHECK_EQUAL(refused("a != b != c"), "mixed-chain");
    CHECK_EQUAL(refused("a < b != c"), "mixed-chain");
}

// Statements

TEST(definitionsAndChanges) {
    CHECK_EQUAL(parsed("x := 1 + 2\n").tree, "(definition x (+ 1 2))");
    CHECK_EQUAL(parsed("speed: f32 = 5.5\n").tree, "(typedDefinition speed (typeAnnotation f32) 5.5)");
    CHECK_EQUAL(parsed("x = 3\n").tree, "(= x 3)");
    CHECK_EQUAL(parsed("x += a * b\n").tree, "(+= x (* a b))");
    CHECK_EQUAL(parsed("x %= 7\n").tree, "(%= x 7)");
}

TEST(aConstIsADefinitionMarkedConst) {
    CHECK_EQUAL(parsed("const g := 9.81\n").tree, "(constDefinition g 9.81)");
    CHECK_EQUAL(parsed("const h: f32 = 2 * 9.81\n").tree, "(typedConstDefinition h (typeAnnotation f32) (* 2 9.81))");
    CHECK_EQUAL(parsed("f(t: f32) :=\n    const g := 9.81\n").tree,
                "(function f (parameters (typedParameter t (typeAnnotation f32))) (block (constDefinition g 9.81)))");
}

// Only `const name := value` and `const name: Type = value` are consts; a broken one still names what it defines.
TEST(aConstNeedsANameAndAValue) {
    CHECK_EQUAL(parsed("const 1 := 2\n").messages, (Messages{"expected-name"}));
    CHECK_EQUAL(parsed("const 1 := 2\n").tree, "errorStatement!");
    CHECK_EQUAL(parsed("const g\n").messages, (Messages{"expected-equal"}));
    CHECK_EQUAL(parsed("const g = 9.81\n").messages, (Messages{"expected-equal"}));
    CHECK_EQUAL(parsed("const f(x) := x\n").messages, (Messages{"expected-equal"}));
    CHECK_EQUAL(parsed("const g\n").tree, "invalidDefinition!");
    CHECK_EQUAL(parsed("const h: f32\n").messages, (Messages{"expected-equal"}));
    CHECK_EQUAL(parsed("const g := 1 +\n").tree, "invalidDefinition!");
}

// Unpacking: names, `_` and brackets of them, two or more, before `:=` (docs/design/tuples.md).
TEST(unpackingNamesThePartsOfATuple) {
    CHECK_EQUAL(parsed("a, b := r\n").tree, "(unpacking a b r)");
    CHECK_EQUAL(parsed("x, (y, _) := pair\n").tree, "(unpacking x (unpackGroup y ignoredPart) pair)");
    CHECK_EQUAL(parsed("(a, b), c := t\n").tree, "(unpacking (unpackGroup a b) c t)");
    CHECK_EQUAL(parsed("_, z := t[1]\n").tree, "(unpacking ignoredPart z (index t 1))");
    CHECK_EQUAL(parsed("(a + b) * c\n").tree, "(expressionStatement (* (paren (+ a b)) c))");
}

// Names go bare, without brackets around them all (the user's choice): the brackets are reported, with a sure fix
// taking them out, and the line is read as if they weren't there.
TEST(unpackingNamesGoWithoutBracketsAroundThemAll) {
    CHECK_EQUAL(parsed("(x, _) := pair\n").messages, (Messages{"names-in-brackets"}));
    CHECK_EQUAL(parsed("(x, _) := pair\n").tree, "(unpacking x ignoredPart pair)");
    CHECK_EQUAL(parsed("(x, (y, z)) := t\n").tree, "(unpacking x (unpackGroup y z) t)");
    CHECK_EQUAL(parsed("(a, b), c := t\n").messages, (Messages{}));
}

// Several names take a right side without brackets (the user's rule): `:=` defines them, `=` changes them, its names
// looked up rather than defined.
TEST(severalNamesTakeValuesWithoutBrackets) {
    CHECK_EQUAL(parsed("a, b := 1, 2\n").tree, "(unpacking a b 1 2)");
    CHECK_EQUAL(parsed("a, (b, _) := 1, (f(x), 3)\n").tree,
                "(unpacking a (unpackGroup b ignoredPart) 1 (tuple (call f x) 3))");
    CHECK_EQUAL(parsed("a, b = b, a + 1\n").tree, "(severalChanged a b b (+ a 1))");
    CHECK_EQUAL(parsed("a, (b, _) = t\n").tree, "(severalChanged a (unpackGroup b ignoredPart) t)");
    CHECK_EQUAL(parsed("(a, b), c = t\n").tree, "(severalChanged (unpackGroup a b) c t)");
    CHECK_EQUAL(parsed("a, b = 1, 2\n").messages, (Messages{}));
}

// One name takes one value: a comma outside brackets is reported, with a sure fix adding them, and the line is read
// as if they were there.
TEST(oneNameTakesATupleOnlyInBrackets) {
    CHECK_EQUAL(parsed("r := 1, 2\n").messages, (Messages{"tuple-needs-brackets"}));
    CHECK_EQUAL(parsed("r := 1, 2\n").tree, "(definition r (tuple 1 2))");
    CHECK_EQUAL(parsed("r = f(1, 2), 3\n").tree, "(= r (tuple (call f 1 2) 3))");
    CHECK_EQUAL(parsed("r: T = 1, 2\n").messages, (Messages{"tuple-needs-brackets"}));
    CHECK_EQUAL(parsed("const k := 1, 2\n").messages, (Messages{"tuple-needs-brackets"}));
    CHECK_EQUAL(parsed("r := f(1, 2)\n").messages, (Messages{}));
}

// A broken unpacking still names what it defines, so later uses of them stay silent; `_` is never read.
TEST(aBrokenUnpackingStillNamesWhatItDefines) {
    CHECK_EQUAL(parsed("a, b := 1 +\n").tree, "invalidDefinition! invalidDefinition!");
    CHECK_EQUAL(parsed("a, 1 := r\n").messages, (Messages{"expected-name"}));
    CHECK_EQUAL(parsed("a, (b) := r\n").messages, (Messages{"too-few-parts"}));
    CHECK_EQUAL(parsed("a, (b c) := r\n").messages, (Messages{"expected-closing-bracket"}));
    CHECK_EQUAL(parsed("_ := 5\n").messages, (Messages{"too-few-parts"}));
    CHECK_EQUAL(parsed("a, b\n").messages, (Messages{"expected-equal"}));
    CHECK_EQUAL(parsed("a, b += 1, 2\n").messages, (Messages{"expected-equal"}));
    CHECK_EQUAL(parsed("a, b += 1, 2\n").tree, "errorStatement!");
    CHECK_EQUAL(parsed("print(_)\n").messages, (Messages{"underscore-holds-nothing"}));
    CHECK_EQUAL(parsed("_ + 1\n").messages, (Messages{"underscore-holds-nothing"}));
}

TEST(returnBreakAndContinue) {
    CHECK_EQUAL(parsed("return\n").tree, "returnNothing");
    CHECK_EQUAL(parsed("return a + 1\n").tree, "(returnValue (+ a 1))");
    CHECK_EQUAL(parsed("break\ncontinue\n").tree, "breakStatement continueStatement");
}

TEST(eachLineIsAStatement) {
    CHECK_EQUAL(parsed("x\n42\n").tree, "(expressionStatement x) (expressionStatement 42)");
}

// Blocks

TEST(anIfHoldsItsConditionAndBlock) {
    CHECK_EQUAL(parsed("if x > 0 then\n    f()\n    g()\n").tree,
                "(ifStatement (> x 0) (block (expressionStatement (call f)) (expressionStatement (call g))))");
}

TEST(elifAndElseJoinTheirIf) {
    const std::string text = "if a then\n    f()\nelif b then\n    g()\nelse\n    h()\nk()\n";
    const std::string ifPart = "(ifStatement a (block (expressionStatement (call f)))";
    const std::string elifPart = " (elifClause b (block (expressionStatement (call g))))";
    const std::string elsePart = " (elseClause (block (expressionStatement (call h)))))";
    CHECK_EQUAL(parsed(text).tree, ifPart + elifPart + elsePart + " (expressionStatement (call k))");
}

TEST(anIfEndsWhereItsBlockEnds) {
    CHECK_EQUAL(parsed("if a then\n    f()\ng()\n").tree,
                "(ifStatement a (block (expressionStatement (call f)))) (expressionStatement (call g))");
}

TEST(blocksNest) {
    const std::string text = "if a then\n    if b then\n        f()\ng()\n";
    CHECK_EQUAL(parsed(text).tree, "(ifStatement a (block (ifStatement b (block (expressionStatement (call f))))))" +
                                       std::string(" (expressionStatement (call g))"));
}

TEST(anElseAfterANestedIfBelongsToItsOwnLevel) {
    const std::string text = "if a then\n    if b then\n        f()\nelse\n    g()\n";
    const std::string inner = "(ifStatement b (block (expressionStatement (call f))))";
    CHECK_EQUAL(parsed(text).tree,
                "(ifStatement a (block " + inner + ") (elseClause (block (expressionStatement (call g)))))");
}

TEST(whileAndForLoops) {
    CHECK_EQUAL(parsed("while i < n do\n    i += 1\n").tree, "(whileStatement (< i n) (block (+= i 1)))");
    CHECK_EQUAL(parsed("for i in 1 .. n do\n    print(i)\n").tree,
                "(forStatement i (.. 1 n) (block (expressionStatement (call print i))))");
}

// `_` for a loop that only repeats (docs/design/names.md).
TEST(forLoopsMayIgnoreTheirNumberInTheTree) {
    CHECK_EQUAL(parsed("for _ in 1 .. n do f()\n").tree,
                "(forStatement ignoredPart (.. 1 n) (block (expressionStatement (call f))))");
    CHECK_EQUAL(parsed("for _ 1 .. n do f()\n").messages, (Messages{"expected-in"}));
}

// A body on its header's line is a block of that one line (docs/design/syntax.md).
TEST(aShortBodyMayShareItsHeadersLine) {
    CHECK_EQUAL(parsed("if a then f()\ng()\n").tree,
                "(ifStatement a (block (expressionStatement (call f)))) (expressionStatement (call g))");
    CHECK_EQUAL(parsed("while i < n do i += 1\n").tree, "(whileStatement (< i n) (block (+= i 1)))");
    CHECK_EQUAL(parsed("for i in 1 .. n do x := i\n").tree, "(forStatement i (.. 1 n) (block (definition x i)))");
    CHECK_EQUAL(parsed("for i in 0 <.. n by 2 do x := i\n").tree,
                "(forStatement i (by (<.. 0 n) 2) (block (definition x i)))");
}

TEST(clausesMayFollowAOneLineIf) {
    const std::string text = "if a then return 1\nelif b then break\nelse\n    continue\n";
    CHECK_EQUAL(parsed(text).tree, "(ifStatement a (block (returnValue 1)) (elifClause b (block breakStatement)) " +
                                       std::string("(elseClause (block continueStatement)))"));
    CHECK_EQUAL(parsed("if a then\n    f()\nelse return\n").tree,
                "(ifStatement a (block (expressionStatement (call f))) (elseClause (block returnNothing)))");
}

TEST(aOneLineBodyInsideABlock) {
    CHECK_EQUAL(parsed("f(n) :=\n    if n < 2 then return n\n    return n\n").tree,
                "(function f (parameters (parameter n)) (block (ifStatement (< n 2) (block (returnValue n))) " +
                    std::string("(returnValue n)))"));
}

TEST(aHeaderMayNotFollowAHeadersWord) {
    const Parsed result = parsed("if a then if b then f()\ng()\nh() := while c do f()\nif a then k() := 1\n");
    CHECK_EQUAL(result.tree, "errorStatement! (expressionStatement (call g)) invalidDefinition! errorStatement!");
    CHECK_EQUAL(result.messages, (Messages{"header-after-header", "header-after-header", "header-after-header"}));
}

TEST(aBodyOnTheHeaderLineMayNotHaveABlockBelowToo) {
    const Parsed result = parsed("if a then f()\n    g()\nh()\n");
    CHECK_EQUAL(result.tree, "(ifStatement a (block (expressionStatement (call f)))) " +
                                 std::string("(expressionStatement (call g)) (expressionStatement (call h))"));
    CHECK_EQUAL(result.messages, (Messages{"body-and-block"}));
}

TEST(aBrokenBodyOnTheHeaderLineBreaksTheLine) {
    const Parsed result = parsed("if a then x := \ng()\n");
    CHECK_EQUAL(result.tree, "errorStatement! (expressionStatement (call g))");
    CHECK_EQUAL(result.messages, (Messages{"expected-expression"}));
}

TEST(semicolonsDontJoinStatements) {
    CHECK_EQUAL(parsed("if a then f(); g()\n").tree, "errorStatement!");
}

// Functions

TEST(aOneLineFunctionMayChangeSomething) {
    CHECK_EQUAL(parsed("step() := total += 1\n").tree, "(function step (parameters) (block (+= total 1)))");
}

TEST(aOneLineFunction) {
    CHECK_EQUAL(parsed("square(x: f64) := x^2\n").tree,
                "(function square (parameters (typedParameter x (typeAnnotation f64))) (^ x 2))");
    CHECK_EQUAL(parsed("double(x) := 2 * x\n").tree, "(function double (parameters (parameter x)) (* 2 x))");
}

TEST(aFunctionWithABlockAndReturnType) {
    const std::string text =
        "fib(n: i64) -> i64 :=\n    if n < 2 then\n        return n\n    return fib(n - 1) + fib(n - 2)\n";
    const std::string header = "(function fib (parameters (typedParameter n (typeAnnotation i64))) (returnType i64)";
    const std::string condition = " (block (ifStatement (< n 2) (block (returnValue n)))";
    const std::string body = condition + " (returnValue (+ (call fib (- n 1)) (call fib (- n 2))))))";
    CHECK_EQUAL(parsed(text).tree, header + body);
}

TEST(aFunctionWithNoParameters) {
    CHECK_EQUAL(parsed("main() :=\n    print(1)\n").tree, "(function main (parameters) (call print 1))");
    CHECK_EQUAL(parsed("area(w, h) := w * h\n").tree,
                "(function area (parameters (parameter w) (parameter h)) (* w h))");
}

TEST(aParameterMayHaveADefault) {
    const std::string steps = "(typedParameter steps (typeAnnotation i64))";
    const std::string dt = "(typedDefaultedParameter dt (typeAnnotation f64) (/ 1 120))";
    const std::string damping = "(defaultedParameter damping 0.0)";
    CHECK_EQUAL(parsed("simulate(steps: i64, dt: f64 = 1 / 120, damping = 0.0) := steps\n").tree,
                "(function simulate (parameters " + steps + " " + dt + " " + damping + ") steps)");
    const std::string sides = "(parameters (parameter width) (defaultedParameter height width))";
    CHECK_EQUAL(parsed("rectangle(width, height = width) := width * height\n").tree,
                "(function rectangle " + sides + " (* width height))");
}

// A named argument's `=` changes nothing, so the body is still the call's value.
TEST(aOneLineBodyMayNameArguments) {
    CHECK_EQUAL(parsed("f() := g(x = 1)\n").tree, "(function f (parameters) (call g (namedArgument x 1)))");
}

TEST(aParameterWithoutADefaultMayNotFollowOneWithIt) {
    const Parsed result = parsed("line(start = 0, stop) := stop\n");
    CHECK_EQUAL(result.messages, Messages{"defaults-last"});
    CHECK_EQUAL(result.tree, "(function line (parameters (defaultedParameter start 0) (parameter stop)) stop)");
}

TEST(aCallLineIsNotADefinition) {
    CHECK_EQUAL(parsed("f(x)\n").tree, "(expressionStatement (call f x))");
    CHECK_EQUAL(parsed("f(x) + 1\n").tree, "(expressionStatement (+ (call f x) 1))");
}

// Deep nesting runs on the parser's own stack, not the compiler's.
TEST(deepNestingDoesNotOverflow) {
    const int depth = 100000;
    std::string calls;
    std::string brackets;
    std::string signs;
    for (int level = 0; level < depth; ++level) {
        calls += "f(";
        brackets += "(";
        signs += "-";
    }
    auto front = runFrontEnd(calls + "1" + std::string(depth, ')') + "\n", Through::parse);
    CHECK_EQUAL(front->tree.size(), 3 * depth + 2);
    front = runFrontEnd(brackets + "1" + std::string(depth, ')') + "\n", Through::parse);
    CHECK_EQUAL(front->tree.size(), 2 * depth + 2);
    front = runFrontEnd(signs + "1\n", Through::parse);
    CHECK_EQUAL(front->tree.size(), depth + 2);
    CHECK(front->collector.empty());
}

TEST(deeplyNestedBlocksParse) {
    const int depth = 2000;
    std::string text;
    for (int level = 0; level < depth; ++level) {
        text += std::string(level, ' ') + "if a then\n";
    }
    text += std::string(depth, ' ') + "f()\n";
    auto front = runFrontEnd(text, Through::parse);
    CHECK(front->collector.empty());
    // Each level: if start, the name, the block start, the block, the if; then the call's three nodes and its
    // statement.
    CHECK_EQUAL(front->tree.size(), 5 * depth + 4);
}

// Recovery: tests/messages/parse/ holds the messages.

TEST(parsingGoesOnAtTheNextLine) {
    const Parsed result = parsed("print(42 7)\nprint(1)\n)\nprint(2)\n");
    CHECK_EQUAL(result.tree, "errorStatement! (expressionStatement (call print 1)) errorStatement! " +
                                 std::string("(expressionStatement (call print 2))"));
    CHECK_EQUAL(result.messages, (Messages{"expected-closing-bracket", "expected-expression"}));
}

TEST(aBrokenLineInABlockKeepsTheBlock) {
    const Parsed result = parsed("if a then\n    1 +\n    f()\n");
    CHECK_EQUAL(result.tree, "(ifStatement a (block errorStatement! (expressionStatement (call f))))");
    CHECK_EQUAL(result.messages, (Messages{"expected-expression"}));
}

TEST(aBrokenHeaderSkipsItsBlockAndItsOtherClauses) {
    const Parsed result = parsed("if a + then\n    x y\nelif b then\n    x y\nelse\n    x y\nh()\n");
    CHECK_EQUAL(result.tree, "errorStatement! (expressionStatement (call h))");
    CHECK_EQUAL(result.messages, (Messages{"expected-expression"}));
}

TEST(aBrokenElifKeepsItsIf) {
    const Parsed result = parsed("if a then\n    f()\nelif + then\n    x y\nelse\n    g()\n");
    const std::string elsePart = "(elseClause (block (expressionStatement (call g))))";
    CHECK_EQUAL(result.tree, "(ifStatement a (block (expressionStatement (call f))) errorStatement! " + elsePart + ")");
    CHECK_EQUAL(result.messages, (Messages{"expected-expression"}));
}

TEST(aForgottenThenOrDoIsReportedAndTakenAsWritten) {
    const Parsed result = parsed("if a\n    f()\nwhile b\n    g()\n");
    CHECK_EQUAL(result.tree, "(ifStatement a (block (expressionStatement (call f)))) " +
                                 std::string("(whileStatement b (block (expressionStatement (call g))))"));
    CHECK_EQUAL(result.messages, (Messages{"expected-then", "expected-do"}));
}

// A line starting with `if` picks a value only when an `else` follows its `then` outside brackets, before an `=`, a
// `return` or the like; a function's body of one value may line its `else` up below.
TEST(aLineWithThenIsABlockUnlessItPicksAValue) {
    const std::string block = "(ifStatement a (block ";
    CHECK_EQUAL(parsed("if a then x = if b then 1 else 2\n").tree, block + "(= x (choice b 1 2))))");
    CHECK_EQUAL(parsed("f() :=\n    if a then return if b then 1 else 2\n    return 3\n").tree,
                "(function f (parameters) (block " + block + "(returnValue (choice b 1 2)))) (returnValue 3)))");
    CHECK_EQUAL(parsed("if a then f(if b then 1 else 2)\n").tree,
                block + "(expressionStatement (call f (choice b 1 2)))))");
    CHECK_EQUAL(parsed("if a then 1 else 2\n").tree, "(expressionStatement (choice a 1 2))");
    CHECK_EQUAL(parsed("f() :=\n    if a then 1\n    else 2\n").tree, "(function f (parameters) (choice a 1 2))");
    CHECK_EQUAL(parsed("if a then f()\nelse g()\n").tree,
                block + "(expressionStatement (call f))) (elseClause (block (expressionStatement (call g)))))");
}

// Python's `:` reads as the word it stands for, so the program's shape is the same.
TEST(anOldColonIsReportedAndReadAsTheWord) {
    const Parsed result =
        parsed("if a:  # old form\n    f()\nelse: g()  # old form\nfor i in xs:  # old form\n    h()\n");
    CHECK_EQUAL(result.tree, parsed("if a then\n    f()\nelse g()\nfor i in xs do\n    h()\n").tree);
    CHECK_EQUAL(result.messages, (Messages{"header-colon", "header-colon", "header-colon"}));
}

TEST(aHeaderWithNoBlockGetsAnEmptyOne) {
    const Parsed result = parsed("if a then\nf()\n");
    CHECK_EQUAL(result.tree, "(ifStatement a (block!)) (expressionStatement (call f))");
    CHECK_EQUAL(result.messages, (Messages{"expected-block"}));
}

TEST(anUnexpectedIndentIsReportedAndItsLinesRead) {
    const Parsed result = parsed("f()\n    g()\n    1 +\nh()\n");
    CHECK_EQUAL(result.tree, "(expressionStatement (call f)) (expressionStatement (call g)) errorStatement! " +
                                 std::string("(expressionStatement (call h))"));
    CHECK_EQUAL(result.messages, (Messages{"unexpected-indent", "expected-expression"}));
}

TEST(anElifOrElseWithNoIfIsRefused) {
    const Parsed result = parsed("elif a then\n    x y\nelse\n    x y\nf()\n");
    CHECK_EQUAL(result.tree, "errorStatement! errorStatement! (expressionStatement (call f))");
    CHECK_EQUAL(result.messages, (Messages{"misplaced-clause", "misplaced-clause"}));
}

TEST(aBrokenDefinitionStillNamesWhatItDefines) {
    CHECK_EQUAL(parsed("x := 1 +\n").tree, "invalidDefinition!");
    CHECK_EQUAL(parsed("speed: f32\n").messages, (Messages{"expected-equal"}));
    CHECK_EQUAL(parsed("f(1) := 2\n").tree, "invalidDefinition!");
    CHECK_EQUAL(parsed("f(1) := 2\n").messages, (Messages{"expected-name"}));
    CHECK_EQUAL(parsed("f(x) :=\n    1 +\n").tree, "(function f (parameters (parameter x)) (block errorStatement!))");
}

TEST(aBrokenFunctionHeaderSkipsItsBody) {
    const Parsed result = parsed("f(x y) :=\n    x y\ng()\n");
    CHECK_EQUAL(result.tree, "invalidDefinition! (expressionStatement (call g))");
    CHECK_EQUAL(result.messages.size(), 1);
}

TEST(aForNeedsANameAndIn) {
    CHECK_EQUAL(parsed("for 1 in x do\n    f()\n").messages, (Messages{"expected-name"}));
    CHECK_EQUAL(parsed("for i x do\n    f()\n").messages, (Messages{"expected-in"}));
}

TEST(aLexerErrorGivesNoSecondMessage) {
    const Parsed result = parsed("print($)\nx := 1 + $\n");
    CHECK_EQUAL(result.tree, "errorStatement! invalidDefinition!");
    CHECK_EQUAL(result.messages, (Messages{"unexpected-character", "unexpected-character"}));
}
