#include "test.h"

#include "build_helpers.h"

#include <string>

// Printing a list of structs or tuples (docs/design/list-printing.md): one line if it fits in 80 characters, otherwise
// an element a line; past 50 elements a summary. Each element prints as it does alone.

namespace {

const std::string balls = R"(Vec2 := struct
    x: f64
    y: f64

Ball := struct
    position: Vec2
    mass: f64
    alive: bool = true

)";

// The elements `(first, first)` to `(last, last)`, a line each, the last without its comma if nothing follows it.
std::string pairLines(int first, int last, bool isEnd) {
    std::string text;
    for (int number = first; number <= last; ++number) {
        const std::string digits = std::to_string(number);
        text += "    (" + digits + ", " + digits + ")";
        text += number == last && isEnd ? "\n" : ",\n";
    }
    return text;
}

} // namespace

TEST(aShortListOfStructsPrintsOnOneLine) {
    const std::string source = balls + R"(points := [Vec2(1, 2), Vec2(-3.5, 4)]
print(points)
print([Ball(Vec2(1, 2), 3, false)])
print([(1, 2.5), (3, 4)])
named: List[(low: f64, high: f64)] = [(low := 1, high := 2)]
print(named)
print(1, points, 2)
points.clear()
print(points)
)";
    CHECK_EQUAL(outputAtEveryLimit("structListOneLine", source), R"([Vec2(x = 1.0, y = 2.0), Vec2(x = -3.5, y = 4.0)]
[Ball(position = Vec2(x = 1.0, y = 2.0), mass = 3.0, alive = false)]
[(1, 2.5), (3, 4.0)]
[(low := 1.0, high := 2.0)]
1 [Vec2(x = 1.0, y = 2.0), Vec2(x = -3.5, y = 4.0)] 2
[]
)");
}

TEST(aListOfStructsTooWideForALinePrintsALineAnElement) {
    const std::string source = balls + R"(bs := [Ball(Vec2(1, 2), 3), Ball(Vec2(4, 5), 6, false)]
print(1, bs, 2)
)";
    CHECK_EQUAL(outputAtEveryLimit("structListRows", source), R"(1 [
    Ball(position = Vec2(x = 1.0, y = 2.0), mass = 3.0, alive = true),
    Ball(position = Vec2(x = 4.0, y = 5.0), mass = 6.0, alive = false)
] 2
)");
}

// Ten `(1, 2)`s take exactly 80 characters. Characters are counted, not bytes: six waves are 78, but 84 bytes.
TEST(aListOfStructsFitsInEightyCharacters) {
    const std::string source = R"(Wave := struct
    THETA: i64

ps: List[(i64, i64)] = []
for i in 0 ..< 10 do
    ps.append((1, 2))
print(ps)
ps[9][1] = 22
print(ps)
waves := [Wave(1)]
for i in 0 ..< 5 do
    waves.append(Wave(1))
print(waves)
)";
    const std::string theta = "\U000003B8";
    std::string expected = "[(1, 2), (1, 2), (1, 2), (1, 2), (1, 2), (1, 2), (1, 2), (1, 2), (1, 2), (1, 2)]\n[\n";
    for (int row = 0; row < 9; ++row) {
        expected += "    (1, 2),\n";
    }
    expected += "    (1, 22)\n]\n[";
    for (int wave = 0; wave < 6; ++wave) {
        expected += wave == 0 ? "" : ", ";
        expected += "Wave(" + theta + " = 1)";
    }
    const std::string inGreek = std::string(source).replace(source.find("THETA"), 5, theta);
    CHECK_EQUAL(outputAtEveryLimit("structListWidth", inGreek), expected + "]\n");
}

TEST(aLongListOfStructsPrintsAsASummary) {
    const std::string source = R"(ps: List[(i64, i64)] = []
for i in 1_000_000 ..< 1_000_050 do
    ps.append((i, i))
print(ps)
ps.append((1_000_050, 1_000_050))
print(ps)
print(ps, all = true)
few: List[(i64, i64)] = []
for i in 0 ..< 51 do
    few.append((i, 1))
print(few)
)";
    const std::string summary = "[\n" + pairLines(1'000'000, 1'000'002, false) + "    ...,\n" +
                                pairLines(1'000'048, 1'000'050, true) + "] (51 elements)\n";
    CHECK_EQUAL(outputAtEveryLimit("structListSummary", source),
                "[\n" + pairLines(1'000'000, 1'000'049, true) + "]\n" + summary + "[\n" +
                    pairLines(1'000'000, 1'000'050, true) +
                    "]\n[(0, 1), (1, 1), (2, 1), ..., (48, 1), (49, 1), (50, 1)] (51 elements)\n");
}

// Every kind of number and bool as alone, and `decimals` reaching each decimal inside, however deep.
TEST(anElementInAListPrintsAsItDoesAlone) {
    const std::string source = R"(Inner := struct
    thin: f32
    wide: f64
    yes: bool

Outer := struct
    small: i8
    byte: u8
    big: u64
    inner: Inner
    pair: (i64, f64)

o := Outer(-128, 255, 18446744073709551615, Inner(0.1, 1e-7, true), (-3, 2.25))
print([o], [(o.inner.thin, o.small)])
print(o)
print([o], decimals = 1)
print(o, decimals = 1)
)";
    const std::string whole = "Outer(small = -128, byte = 255, big = 18446744073709551615, inner = Inner(thin = 0.1, ";
    const std::string plain = whole + "wide = 1e-7, yes = true), pair = (-3, 2.25))\n";
    const std::string fixed = whole + "wide = 0.0, yes = true), pair = (-3, 2.2))\n";
    CHECK_EQUAL(outputAtEveryLimit("structListKinds", source),
                "[\n    " + plain + "] [(0.1, -128)]\n" + plain + "[\n    " + fixed + "]\n" + fixed);
}

// Far past one buffer's worth of text: many elements, one element alone, and one name.
TEST(aListOfStructsLongerThanItsBufferPrintsWhole) {
    const std::string many = outputAtEveryLimit("structListChunks", R"(ps: List[(i64, i64)] = []
for i in 1000 ..< 3000 do
    ps.append((i, i))
print(ps, all = true)
)");
    CHECK_EQUAL(many, "[\n" + pairLines(1000, 2999, true) + "]\n");

    // Three such numbers leave only `)]` in the buffer when the line is measured; five pass it twice.
    const std::string zeros(1000, '0');
    for (const int count : {3, 5}) {
        std::string written;
        std::string printed;
        for (int number = 1; number <= count; ++number) {
            const std::string between = number == 1 ? "" : ", ";
            written += between + std::to_string(number) + ".0";
            printed += between + std::to_string(number) + "." + zeros;
        }
        CHECK_EQUAL(outputAtEveryLimit("structListWide", "print([(" + written + ")], decimals = 1000)\n"),
                    "[\n    (" + printed + ")\n]\n");
    }

    const std::string name(5000, 'N');
    const std::string named =
        outputAtEveryLimit("structListName", name + " := struct\n    x: i64\n\nprint([" + name + "(7)])\n");
    CHECK_EQUAL(named, "[\n    " + name + "(x = 7)\n]\n");
}

TEST(aGenericFunctionPrintsAListOfStructs) {
    const std::string source = balls + R"(show[T](value: T) :=
    both := [value, value]
    print(both)

show(Vec2(1, 2))
show((1, true))
show(3)
)";
    CHECK_EQUAL(outputAtEveryLimit("structListGeneric", source),
                "[Vec2(x = 1.0, y = 2.0), Vec2(x = 1.0, y = 2.0)]\n[(1, true), (1, true)]\n[3, 3]\n");
}
