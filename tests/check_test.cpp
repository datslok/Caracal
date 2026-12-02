#include "test.h"

#include "compile_helpers.h"

#include <cstdint>
#include <vector>

namespace {

std::vector<std::int64_t> printedBy(const FrontEnd& front) {
    std::vector<std::int64_t> numbers;
    for (const program::Statement& statement : front.program.topLevel) {
        numbers.push_back(front.program.values[statement.argument].integer);
    }
    return numbers;
}

} // namespace

TEST(printOfANumberIsChecked) {
    auto front = runFrontEnd("print(42)\n");
    CHECK(front->collector.empty());
    CHECK_EQUAL(printedBy(*front), (std::vector<std::int64_t>{42}));
    CHECK(front->program.values[program::ValueId{.value = 0}].type == program::Type::i64);
}

TEST(printsRunInTheOrderWritten) {
    auto front = runFrontEnd("print(3)\nprint(1)\nprint(2)\n");
    CHECK_EQUAL(printedBy(*front), (std::vector<std::int64_t>{3, 1, 2}));
}

TEST(theLargestI64Fits) {
    auto front = runFrontEnd("print(9223372036854775807)\n");
    CHECK(front->collector.empty());
    CHECK_EQUAL(printedBy(*front), (std::vector<std::int64_t>{9223372036854775807}));
}

TEST(oneMoreThanTheLargestI64IsAMessage) {
    const std::string expected = "1:7 number-too-large: `9223372036854775808` " + tooLargeForI64 + " (19)";
    CHECK_EQUAL(messagesFor("print(9223372036854775808)\n"), (Lines{expected}));
}

TEST(anUnknownNameIsAMessage) {
    CHECK_EQUAL(messagesFor("prnt(42)\n"), (Lines{"1:1 unknown-name: `prnt` isn't defined (4)"}));
}

TEST(aNumberCantBeCalled) {
    CHECK_EQUAL(messagesFor("42(1)\n"), (Lines{"1:1 not-callable: this can't be called; it isn't a function (2)"}));
}

TEST(printTakesOneArgument) {
    CHECK_EQUAL(messagesFor("print()\n"),
                (Lines{"1:1 wrong-argument-count: `print` takes 1 argument, but was given 0 (5)"}));
}

TEST(printCantPrintNothing) {
    CHECK_EQUAL(messagesFor("print(print(1))\n"),
                (Lines{"1:7 wrong-argument-type: this gives no value for `print` to print (8)"}));
}

TEST(printCantPrintAFunction) {
    CHECK_EQUAL(messagesFor("print(print)\n"), (Lines{"1:7 wrong-argument-type: `print` can't print a function (5)"}));
}

// One mistake, one message: the error value is accepted in silence by every later check.
TEST(oneMistakeGivesOneMessage) {
    CHECK_EQUAL(messagesFor("print(prnt(1))\nprnt(1)(2)\n"),
                (Lines{"1:7 unknown-name: `prnt` isn't defined (4)", "2:1 unknown-name: `prnt` isn't defined (4)"}));
}

// Every mistake in the file is reported in one run, in the order of the file.
TEST(everyMistakeIsReportedInOrder) {
    CHECK_EQUAL(messagesFor("prnt(1)\nprint(1\nprint(2)\nx\n"),
                (Lines{"1:1 unknown-name: `prnt` isn't defined (4)",
                       "2:8 expected-closing-bracket: expected `)` to close the call (0)",
                       "4:1 unknown-name: `x` isn't defined (1)"}));
}

// A bare name or number on its own line is checked like any expression; nothing is printed.
TEST(aBareNumberLineIsFine) {
    auto front = runFrontEnd("42\nprint\n");
    CHECK(front->collector.empty());
    CHECK(front->program.topLevel.empty());
}
