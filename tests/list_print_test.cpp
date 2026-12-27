#include "test.h"

#include "build_helpers.h"

#include <string>

// Printing a list (docs/design/list-printing.md): as written, `[1, 2, 3]`; past 1000 elements a summary, its first and
// last 3 and its length; `all = true` for every element. Messages: tests/messages/check/fail_print_options.car.

namespace {

// "[first, first + 1, …, last]", the whole numbers as a list prints them.
std::string wholeList(int first, int last) {
    std::string text = "[";
    for (int number = first; number <= last; ++number) {
        text += std::to_string(number);
        text += number < last ? ", " : "]";
    }
    return text;
}

} // namespace

TEST(aListPrintsAsItIsWritten) {
    const ProgramRun run = buildAndRun("listPrinted", R"(print([1, 2, 3])
print([1.5, 2.0, 0.1])
print([true, false])
empty: List[f64] = []
print(empty)
small: List[u8] = [0, 255]
print(small)
signed: List[i8] = [-128, 127]
print(signed)
big: List[u64] = [18446744073709551615]
print(big)
thin: List[f32] = [0.1, 2.5]
print(thin)
print(1, [2, 3], 4)
print([1.0, 2.25], decimals = 2)
)");
    const std::string numbers = "[1, 2, 3]\n[1.5, 2.0, 0.1]\n[true, false]\n[]\n[0, 255]\n[-128, 127]\n";
    const std::string types = "[18446744073709551615]\n[0.1, 2.5]\n1 [2, 3] 4\n[1.00, 2.25]\n";
    CHECK_EQUAL(run.output, numbers + types);
}

// A list of 1000 prints whole; one more, a summary; `all`, written or known only when running, prints every element.
TEST(aLongListPrintsAsASummary) {
    const ProgramRun run = buildAndRun("listSummary", R"(xs: List[i64] = []
for i in 0 ..< 1000 do
    xs.append(i)
print(xs)
xs.append(1000)
print(xs)
print(xs, all = true)
full := xs.len() > 5
print(xs, all = full)
print(xs, all = false)
)");
    const std::string summary = "[0, 1, 2, ..., 998, 999, 1000] (1,001 elements)\n";
    CHECK_EQUAL(run.output,
                wholeList(0, 999) + "\n" + summary + wholeList(0, 1000) + "\n" + wholeList(0, 1000) + "\n" + summary);
}

// Far past one buffer's worth of text, each element whole and in order.
TEST(aListLongerThanItsBufferPrintsWhole) {
    const ProgramRun run = buildAndRun("listChunks", R"(xs: List[i64] = []
for i in 1_000_000 ..< 1_005_000 do
    xs.append(i)
print(xs, all = true)
print(xs)
)");
    CHECK_EQUAL(run.output, wholeList(1'000'000, 1'004'999) +
                                "\n[1000000, 1000001, 1000002, ..., 1004997, 1004998, 1004999] (5,000 elements)\n");
}

// A whole variable among written decimals: the tuples share a type neither has alone, which once crashed the compiler.
TEST(tuplesOfAListWidenAWholeVariable) {
    CHECK_EQUAL(outputAtEveryLimit("listTuplesWiden", R"(n := 3
show(xs: List[(f64, f64)]) := print(xs)
print([(n, 0.5), (0.5, 1)])
show([(n, 0.5), (0.5, 1)])
)"),
                R"([(3.0, 0.5), (0.5, 1.0)]
[(3.0, 0.5), (0.5, 1.0)]
)");
}
