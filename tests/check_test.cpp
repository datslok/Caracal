#include "test.h"

#include "compile_helpers.h"
#include "program_text.h"

#include <format>
#include <string>
#include <vector>

namespace {

// The one message a text gives, or an empty one when it gives none or several.
diagnostics::Diagnostic onlyMessage(const std::string& text, const lex::Options& options = {}) {
    auto front = runFrontEnd(text, Through::check, options);
    REQUIRE_EQUAL(front->collector.sorted().size(), 1);
    return front->collector.sorted()[0];
}

std::vector<std::string> checked(const std::string& text, std::string_view function = "script") {
    auto front = runFrontEnd(text);
    CHECK(front->collector.empty());
    return programText(front->program, front->names, function);
}

} // namespace

TEST(printOfANumberIsChecked) {
    CHECK_EQUAL(checked("print(42)\n"), (Lines{"0: integer i64 42", "1: print %0"}));
}

TEST(printsRunInTheOrderWritten) {
    CHECK_EQUAL(checked("print(3)\nprint(1)\n"),
                (Lines{"0: integer i64 3", "1: print %0", "2: integer i64 1", "3: print %2"}));
}

TEST(theLargestI64Fits) {
    CHECK_EQUAL(checked("print(9223372036854775807)\n"), (Lines{"0: integer i64 9223372036854775807", "1: print %0"}));
}

// A bare name or number on its own line is checked like any expression; nothing is emitted.
// Written whole numbers are exact at any size; only the final value must fit (docs/design/numbers.md).
TEST(everyU64Fits) {
    CHECK_EQUAL(checked("x: u64 = 18446744073709551615\n"),
                (Lines{"0: integer u64 18446744073709551615", "1: writeLocal L0 %0"}));
}

TEST(aStepPastAnI64IsFineWhenTheAnswerFits) {
    CHECK_EQUAL(
        checked("print(9223372036854775807 + 1 - 1)\nprint(-9223372036854775808)\nprint(18446744073709551616 // 4)\n"),
        (Lines{"0: integer i64 9223372036854775807", "1: print %0", "2: integer i64 -9223372036854775808",
               "3: print %2", "4: integer i64 4611686018427387904", "5: print %4"}));
}

TEST(aWrittenWholeNumberPastAnI64BecomesTheNearestDecimal) {
    CHECK_EQUAL(checked("x: f64 = 36893488147419103231\n"),
                (Lines{"0: decimal f64 36893488147419103232", "1: writeLocal L0 %0"}));
}

TEST(aWholeNumberPastADecimalsLargestDoesntFit) {
    const std::string tooLargeForF32 = "x: f32 = 1" + std::string(39, '0') + "\n";
    CHECK_EQUAL(onlyMessage(tooLargeForF32).message,
                "`1" + std::string(39, '0') + "` is too large for an f32; the largest is about 3.4e38");
    const std::string tooLargeForF64 = "x: f64 = 1" + std::string(309, '0') + "\n";
    CHECK_EQUAL(onlyMessage(tooLargeForF64).message,
                "`1" + std::string(309, '0') + "` is too large for an f64; the largest is about 1.8e308");
    CHECK_EQUAL(checked("x: f32 = 1" + std::string(38, '0') + "\n").size(), 2);
}

TEST(aStepPastTheLimitIsRefused) {
    const diagnostics::Diagnostic message =
        onlyMessage("x: u64 = 18446744073709551615 * 2 // 4\n", {.wholeNumberBits = 64});
    CHECK(message.kind == diagnostics::Kind::numberDoesntFit);
    CHECK_EQUAL(message.message,
                "`18446744073709551615 * 2` is too large to work out while compiling; the limit is 64 bits");
    REQUIRE_EQUAL(message.help.size(), 1);
    CHECK_EQUAL(message.help[0].text, "a larger limit: `--set wholeNumberBits=128`");
}

TEST(aBareNumberLineIsAnError) {
    CHECK(onlyMessage("42\n").kind == diagnostics::Kind::unusedValue);
}

TEST(definitionsAndChangesWriteLocals) {
    CHECK_EQUAL(checked("x := 1\nx += 2\nprint(x)\n"),
                (Lines{"0: integer i64 1", "1: writeLocal L0 %0", "2: readLocal i64 L0", "3: integer i64 2",
                       "4: add i64 %2 %3", "5: writeLocal L0 %4", "6: readLocal i64 L0", "7: print %6"}));
}

TEST(aWrittenNumberTakesTheTypeItMeets) {
    CHECK_EQUAL(checked("g := 9.81\ny := 2 * g\n"),
                (Lines{"0: decimal f64 9.81", "1: writeLocal L0 %0", "2: decimal f64 2", "3: readLocal f64 L0",
                       "4: multiply f64 %2 %3", "5: writeLocal L1 %4"}));
}

TEST(dividingWholeNumbersGivesADecimal) {
    CHECK_EQUAL(checked("n := 7\nh := n / 2\n"),
                (Lines{"0: integer i64 7", "1: writeLocal L0 %0", "2: readLocal i64 L0", "3: integer i64 2",
                       "4: divide f64 %2 %3", "5: writeLocal L1 %4"}));
}

// As Python: `//` rounds down and `%` takes the divisor's sign.
TEST(writtenNumbersAreWorkedOutWhileCompiling) {
    CHECK_EQUAL(checked("x := 7 // 2 + (10 % 4)\ny := -7 % 3\nz := -7 // 2\n"),
                (Lines{"0: integer i64 5", "1: writeLocal L0 %0", "2: integer i64 2", "3: writeLocal L1 %2",
                       "4: integer i64 -4", "5: writeLocal L2 %4"}));
}

// `0 < x <= 10` is `x > 0 and x <= 10` (a written number goes on the right), with `x` read once.
TEST(aChainComparesItsMiddleOnce) {
    CHECK_EQUAL(checked("x := 5\nok := 0 < x <= 10\n"),
                (Lines{"0: integer i64 5", "1: writeLocal L0 %0", "2: readLocal i64 L0", "3: integer i64 0",
                       "4: greater boolean %2 %3", "5: andStart %4", "6: integer i64 10", "7: lessEqual boolean %2 %6",
                       "8: shortCircuitEnd boolean %7", "9: writeLocal L1 %8"}));
}

TEST(theRightSideOfAnOrIsInsideIt) {
    CHECK_EQUAL(checked("x := 5\nok := x < 0 or x > 9\n"),
                (Lines{"0: integer i64 5", "1: writeLocal L0 %0", "2: readLocal i64 L0", "3: integer i64 0",
                       "4: less boolean %2 %3", "5: orStart %4", "6: readLocal i64 L0", "7: integer i64 9",
                       "8: greater boolean %6 %7", "9: shortCircuitEnd boolean %8", "10: writeLocal L1 %9"}));
}

// The condition's instructions first; then each side with its conversion, the second side's before the first's, as
// both types are known only then (docs/architecture/program.md).
TEST(choiceConvertsEachSideInItsOwnBranch) {
    CHECK_EQUAL(
        checked("n := 3\nx := if n > 1 then n else 0.5\n"),
        (Lines{"0: integer i64 3", "1: writeLocal L0 %0", "2: readLocal i64 L0", "3: integer i64 1",
               "4: greater boolean %2 %3", "5: choiceStart %4", "6: choiceElse", "7: decimal f64 0.5", "8: choiceFirst",
               "9: readLocal i64 L0", "10: convert f64 %9", "11: choiceEnd f64 %10 %7", "12: writeLocal L1 %11"}));
}

TEST(anIfWithElifAndElseNestsItsBlocks) {
    CHECK_EQUAL(checked("x := 5\nif x < 0 then\n    print(1)\nelif x < 9 then\n    print(2)\nelse\n    print(3)\n"),
                (Lines{"0: integer i64 5",      "1: writeLocal L0 %0", "2: readLocal i64 L0", "3: integer i64 0",
                       "4: less boolean %2 %3", "5: ifStart %4",       "6: integer i64 1",    "7: print %6",
                       "8: elseStart",          "9: readLocal i64 L0", "10: integer i64 9",   "11: less boolean %9 %10",
                       "12: ifStart %11",       "13: integer i64 2",   "14: print %13",       "15: elseStart",
                       "16: integer i64 3",     "17: print %16",       "18: ifEnd",           "19: ifEnd"}));
}

TEST(loopsMarkTheirBlocks) {
    CHECK_EQUAL(checked(R"(n := 3
while n > 0 do
    n -= 1
    if n == 1 then
        break
for i in 1 .. n do
    continue
)"),
                (Lines{"0: integer i64 3",
                       "1: writeLocal L0 %0",
                       "2: loopStart",
                       "3: readLocal i64 L0",
                       "4: integer i64 0",
                       "5: greater boolean %3 %4",
                       "6: exitUnless %5",
                       "7: readLocal i64 L0",
                       "8: integer i64 1",
                       "9: subtract i64 %7 %8",
                       "10: writeLocal L0 %9",
                       "11: readLocal i64 L0",
                       "12: integer i64 1",
                       "13: equal boolean %11 %12",
                       "14: ifStart %13",
                       "15: breakLoop",
                       "16: ifEnd",
                       "17: loopEnd",
                       "18: integer i64 1",
                       "19: readLocal i64 L0",
                       "20: makeInterval Interval[i64] %18..%19",
                       "21: forStart i64 L1 %20",
                       "22: continueLoop",
                       "23: loopEnd"}));
}

// Defined in every branch, `dt` lives on after the `if` as one variable: each branch's local shares one storage.
TEST(aNameDefinedInEveryBranchIsOneVariable) {
    auto front = runFrontEnd("if 1 < 2 then\n    dt := 1\nelse\n    dt := 2\nprint(dt)\n");
    CHECK(front->collector.empty());
    const program::Function& script = front->program.functions[front->program.script];
    REQUIRE_EQUAL(script.locals.size(), 2u);
    CHECK_EQUAL(script.locals[program::LocalId{.value = 0}].storage.value, 0u);
    CHECK_EQUAL(script.locals[program::LocalId{.value = 1}].storage.value, 0u);
}

// `half` is used above its definition; its return type comes from its returns, the written 0 taking f64.
TEST(aReturnTypeIsWorkedOutFromTheReturns) {
    const std::string text = "x := half(3)\nhalf(n: i64) :=\n    if n < 0 then\n        return 0\n    return n / 2\n";
    CHECK_EQUAL(checked(text, "half"),
                (Lines{"0: readLocal i64 L0", "1: integer i64 0", "2: less boolean %0 %1", "3: ifStart %2",
                       "4: decimal f64 0", "5: returnValue f64 %4", "6: ifEnd", "7: readLocal i64 L0",
                       "8: integer i64 2", "9: divide f64 %7 %8", "10: returnValue f64 %9"}));
    CHECK_EQUAL(checked(text), (Lines{"0: integer i64 3", "1: call f64 half %0", "2: writeLocal L0 %1"}));
}

TEST(aOneLineFunctionReturnsItsExpression) {
    CHECK_EQUAL(
        checked("area(w: f64, h: f64) := w * h\n", "area"),
        (Lines{"0: readLocal f64 L0", "1: readLocal f64 L1", "2: multiply f64 %0 %1", "3: returnValue f64 %2"}));
}

// Each function waits for the next one's return type: the waiting bodies are on the checker's own stack, so a chain
// far longer than the compiler's stack could hold is checked, its last return type reaching the first.
TEST(aLongChainOfWorkedOutReturnTypesIsChecked) {
    const int length = 100'000;
    std::string text = "print(step0())\n";
    for (int index = 0; index + 1 < length; ++index) {
        text += std::format("step{}() := step{}() + 1\n", index, index + 1);
    }
    text += std::format("step{}() := 0.5\n", length - 1);
    CHECK_EQUAL(checked(text), (Lines{"0: call f64 step0", "1: print %0"}));
}

// A body paused in the middle of an `and`, to check the called function, picks up inside the short circuit.
TEST(aBodyPausedInsideAnAndPicksUpThere) {
    const std::string text = "f(n: i64) := n > 0 and g(n) > 1\ng(m: i64) := m * 2\n";
    CHECK_EQUAL(checked(text, "f"),
                (Lines{"0: readLocal i64 L0", "1: integer i64 0", "2: greater boolean %0 %1", "3: andStart %2",
                       "4: readLocal i64 L0", "5: call i64 g %4", "6: integer i64 1", "7: greater boolean %5 %6",
                       "8: shortCircuitEnd boolean %7", "9: returnValue boolean %8"}));
}

// A parameter with no type is what each call gives: one copy per argument types, a written number an i64 or an f64,
// and a second call with the same types uses the same copy (docs/design/functions.md).
TEST(anUntypedParameterGetsACopyPerArgumentTypes) {
    const std::string text = "print(double(3))\nprint(double(2.5))\nprint(double(4))\ndouble(x) := 2 * x\n";
    CHECK_EQUAL(checked(text), (Lines{"0: integer i64 3", "1: call i64 double(i64) %0", "2: print %1",
                                      "3: decimal f64 2.5", "4: call f64 double(f64) %3", "5: print %4",
                                      "6: integer i64 4", "7: call i64 double(i64) %6", "8: print %7"}));
    CHECK_EQUAL(checked(text, "double(i64)"),
                (Lines{"0: integer i64 2", "1: readLocal i64 L0", "2: multiply i64 %0 %1", "3: returnValue i64 %2"}));
    CHECK_EQUAL(checked(text, "double(f64)"),
                (Lines{"0: decimal f64 2", "1: readLocal f64 L0", "2: multiply f64 %0 %1", "3: returnValue f64 %2"}));
    // The script and two copies: the third call reuses the first's.
    CHECK_EQUAL(runFrontEnd(text)->program.functions.size(), 3U);
}

// A typed argument gives its own type; a typed parameter keeps its type, a written number meeting it.
TEST(aCopyIsKeyedByTypedArgumentsAndKeepsWrittenTypes) {
    const std::string text = "small: u8 = 3\nprint(scale(small, 2))\nscale(x, factor: f64) := x * factor\n";
    CHECK_EQUAL(checked(text), (Lines{"0: integer u8 3", "1: writeLocal L0 %0", "2: readLocal u8 L0",
                                      "3: decimal f64 2", "4: call f64 scale(u8, f64) %2 %3", "5: print %4"}));
}

// A function nothing calls makes no copy, nor do the calls in its body, checked for their mistakes alone; one with
// every type written is checked all the same.
TEST(anUncalledUntypedFunctionMakesNoCopy) {
    auto front = runFrontEnd("double(x) := 2 * x\nhalf(x: f64) := x / 2\nquad(x) := double(double(3)) + x\n");
    CHECK(front->collector.empty());
    CHECK_EQUAL(front->program.functions.size(), 2U);
    CHECK_EQUAL(programText(front->program, front->names, "half").size(), 4U);
}

// A copy calling itself with the same types calls itself; with others, it makes the copy for those.
TEST(aCopyCallsItselfOrAnotherCopy) {
    const std::string text = R"(print(countdown(3))
countdown(n) -> i64 :=
    if n < 1 then
        return 0
    return countdown(n - 1) + countdown(n - 0.5)
)";
    const std::vector<std::string> wholeCopy = checked(text, "countdown(i64)");
    CHECK_EQUAL(wholeCopy[10], "10: call i64 countdown(i64) %9");
    CHECK_EQUAL(wholeCopy[15], "15: call i64 countdown(f64) %14");
    const std::vector<std::string> decimalCopy = checked(text, "countdown(f64)");
    CHECK_EQUAL(decimalCopy[10], "10: call i64 countdown(f64) %9");
    CHECK_EQUAL(decimalCopy[14], "14: call i64 countdown(f64) %13");
}
