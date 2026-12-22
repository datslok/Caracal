#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"
#include "every_change_table.h"

#include <algorithm>
#include <array>
#include <format>
#include <string>
#include <vector>

// A plain name keeps its value (docs/design/plain-names.md): `first := ships[0]` only looks at a big element, so
// changing a part of it that `first` still reads is an error. The messages: tests/messages/check/fail_plain_names.car.

namespace {

// A ball in the world, a plain name for it or for what holds it, and the ball read through that name.
struct Named {
    std::string ball;
    std::string named;
    std::string read;
};

const std::vector<Named> names = {
    {.ball = "w.ball", .named = "w.ball", .read = "s"},
    {.ball = "w.balls[1]", .named = "w.balls[1]", .read = "s"},
    {.ball = "w.rows[1][0]", .named = "w.rows[1]", .read = "s[0]"},
    {.ball = "w.boxes[1].ball", .named = "w.boxes[1]", .read = "s.ball"},
    {.ball = "w.pair[0]", .named = "w.pair", .read = "s[0]"},
};

// Changed through what a function gave back or an `if` picked: which place that is, is not asked yet (ROADMAP.md).
bool isToldLater(const std::string& change) {
    const std::array<std::string, 11> later = {"head(@", "headOf(",   "headTwo(",   ".start(",  "allOf(", "allTwo(",
                                               ".all()", "numberOf(", "numberTwo(", ".number(", "cell("};
    return change.contains(" if ") ||
           std::ranges::any_of(later, [&](const std::string& call) { return change.contains(call); });
}

int lineOf(const FrontEnd& front, const diagnostics::Diagnostic& told) {
    const std::string_view text = front.files.text(front.file);
    return static_cast<int>(std::ranges::count(text.substr(0, told.span->start.value), '\n'));
}

} // namespace

// Each in a function of its own, the ball read by its plain name afterwards; and again never read, which is fine.
TEST(everyChangeUnderAPlainNameIsTold) {
    std::vector<std::string> all = changes;
    all.append_range(exchanges);
    std::string program = declarations;
    // By the line: the function it is in, if the change there is to be told.
    std::vector<std::string> functionOfLine(static_cast<std::size_t>(std::ranges::count(program, '\n')));
    std::vector<std::string> expected;
    int number = 0;
    for (const Named& name : names) {
        for (const std::string& change : all) {
            for (const bool isRead : {true, false}) {
                const std::string changed = replaced(replaced(change, '@', name.ball), '#', "");
                const std::string read = isRead ? std::format("print({0}.n, {0}.points)\n", name.read) : "";
                const std::string code =
                    std::format("case{}(mut w: World, r: i64) :=\n    i, k, other := 1, 7, [8, 9]\n{}", number++,
                                indented(std::format("s := {}\n{}\n{}print(k)\n", name.named, changed, read)));
                program += code;
                functionOfLine.resize(functionOfLine.size() + static_cast<std::size_t>(std::ranges::count(code, '\n')),
                                      code);
                if (isRead && !isToldLater(change)) {
                    expected.push_back(code);
                }
            }
        }
    }
    const auto front = runFrontEnd(program);
    std::vector<std::string> told;
    for (const diagnostics::Diagnostic& one : front->collector.sorted()) {
        if (diagnostics::severity(one.kind) == diagnostics::Severity::warning) {
            continue;
        }
        if (one.kind != diagnostics::Kind::lookedInto) {
            CHECK_EQUAL(one.message, "a program with no other mistake");
            continue;
        }
        const std::string& code = functionOfLine[static_cast<std::size_t>(lineOf(*front, one))];
        // One message for each change.
        told.push_back(code);
    }
    std::string wrong;
    for (const std::string& code : expected) {
        if (!std::ranges::contains(told, code)) {
            wrong += "not told:\n" + code;
        }
    }
    for (const std::string& code : told) {
        if (!std::ranges::contains(expected, code) || std::ranges::count(told, code) > 1) {
            wrong += "told, but fine or told already:\n" + code;
        }
    }
    CHECK_EQUAL(wrong, "");
}

// By part, and only what is read afterwards.
TEST(aPlainNameKeepsWhatIsntChanged) {
    const std::string source = R"(Ship := struct
    fuel: i64
    speed: i64
    crew: List[i64]
ships := [Ship(1, 10, [7, 8]), Ship(2, 20, [9])]
first := ships[0]
ships[0].speed = 99
print(first.fuel)
ships[0].crew[1] = 5
print(first.crew[0])
ships[1].fuel = 3
print(first.fuel, first.crew[0])
ships[0].fuel = 4
again := ships[0]
print(again)
live := mut ships[0]
ships[0].fuel = 6
print(live.fuel)
own := ships[0].copy()
ships[0].fuel = 7
print(own.fuel)
n := again.crew[0]
ships[0].crew[0] = 3
print(n)
for round in 0 ..< 2 do
    each := ships[0]
    print(each.fuel)
    ships[0].fuel += 1
)";
    const ProgramRun run = buildAndRun("plainNameKeeps", source);
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "1\n7\n1 7\nShip(fuel = 4, speed = 99, crew = [7, 5])\n6\n6\n7\n7\n8\n");
}
