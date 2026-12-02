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

// A bare name or number on its own line is checked like any expression; nothing is printed.
TEST(aBareNumberLineIsFine) {
    auto front = runFrontEnd("42\nprint\n");
    CHECK(front->collector.empty());
    CHECK(front->program.topLevel.empty());
}
