#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"
#include "every_change_table.h"

#include <algorithm>
#include <cstdint>
#include <format>
#include <set>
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

// The same where only the running program knows whether the two places are one.
const std::vector<Named> namesByRun = {
    {.ball = "w.balls[q]", .named = "w.balls[p]", .read = "s"},
    {.ball = "w.balls[1]", .named = "w.balls[p]", .read = "s"},
    {.ball = "w.rows[q][0]", .named = "w.rows[p]", .read = "s[0]"},
    {.ball = "w.rows[q][p]", .named = "w.rows[p][q]", .read = "s"},
    {.ball = "w.boxes[q].ball", .named = "w.boxes[p]", .read = "s.ball"},
};

// Changed through a window an `if` picked: which place that is, is not asked yet (ROADMAP.md).
bool isToldLater(const std::string& change) {
    return change.contains("then mut @.points[");
}

const std::string fleet = R"(told(fuel: i64) -> bool :=
    print(fuel)
    return true
Ship := struct
    fuel: i64
    speed: i64
    crew: List[i64]
    check fuel < 50 or told(fuel)
    burn(mut self) := self.fuel += 50
Fleet := struct
    ships: List[Ship]
refuel(mut ship: Ship) := ship.fuel = 60
fill(mut fuel: i64) := fuel = 70
ships := [Ship(1, 10, [7, 8]), Ship(2, 20, [9, 10])]
fleets := [Fleet([Ship(3, 30, [1])]), Fleet([Ship(4, 40, [2]), Ship(5, 50, [3])])]
k := 0
i, j := 1, 1
)";

// `a` named, a change made elsewhere, `a` read on the last line: the program stops at the line before that, nothing
// changed yet, so `told` has printed nothing.
void stopsBefore(const std::string& name, const std::string& looked, const std::string& change, const std::string& read,
                 const std::string& message) {
    const std::string source = std::format("{}a := {}\n{}\nprint({}, k)\n", fleet, looked, change, read);
    const ProgramRun run = buildAndRun(name, source);
    CHECK_EQUAL(run.output, "");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    const auto last = std::ranges::count(source, '\n');
    CHECK_EQUAL(run.errors.substr(0, run.errors.find('\n')),
                std::format("error at run time: {} can't change here; `a` is used on line {}", message, last));
    CHECK(run.errors.contains(std::format("program.car:{}:", last - 1)));
}

int lineAt(const FrontEnd& front, base::Position at) {
    const std::string_view text = front.files.text(front.file);
    return static_cast<int>(std::ranges::count(text.substr(0, at.value), '\n'));
}

// The lines a check while running stands on, those not needed left out.
std::vector<int> linesChecked(const FrontEnd& front) {
    std::vector<int> lines;
    for (const program::Function& function : front.program.functions) {
        for (const program::Instruction& instruction : function.instructions) {
            if (instruction.op == program::Op::checkNameKept && front.program.nameChecks[instruction.first].isNeeded) {
                lines.push_back(lineAt(front, instruction.at));
            }
        }
    }
    return lines;
}

// Each change in a function of its own, the ball read by its plain name afterwards; and again never read, which is
// fine: told while compiling, or checked while running.
void everyChangeUnder(const std::vector<Named>& names, bool byRun) {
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
                const std::string code = std::format(
                    "case{}(mut w: World, r: i64, p: i64, q: i64) :=\n    i, k, other := 1, 7, [8, 9]\n{}", number++,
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
    std::string wrong;
    std::vector<std::string> told;
    std::set<std::uint32_t> toldAt;
    for (const diagnostics::Diagnostic& one : front->collector.sorted()) {
        if (diagnostics::severity(one.kind) == diagnostics::Severity::warning) {
            continue;
        }
        if (one.kind != diagnostics::Kind::lookedInto) {
            CHECK_EQUAL(one.message, "a program with no other mistake");
            continue;
        }
        const std::string& code = functionOfLine[static_cast<std::size_t>(lineAt(*front, one.span->start))];
        told.push_back(code);
        if (!toldAt.insert(one.span->start.value).second || byRun) {
            wrong += (byRun ? "told while compiling:\n" : "told twice at one place:\n") + code;
        }
    }
    for (const int line : linesChecked(*front)) {
        const std::string& code = functionOfLine[static_cast<std::size_t>(line)];
        told.push_back(code);
        if (!byRun) {
            wrong += "checked while running:\n" + code;
        }
    }
    for (const std::string& code : expected) {
        if (!std::ranges::contains(told, code)) {
            wrong += "not told:\n" + code;
        }
    }
    for (const std::string& code : told) {
        if (!std::ranges::contains(expected, code)) {
            wrong += "told, but fine:\n" + code;
        }
    }
    CHECK_EQUAL(wrong, "");
}

} // namespace

TEST(everyChangeUnderAPlainNameIsTold) {
    everyChangeUnder(names, false);
}

TEST(everyChangeAtAnotherPositionThanAPlainNamesIsChecked) {
    everyChangeUnder(namesByRun, true);
}

// By part, and only what is read afterwards; a list's room is no part of its value.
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
kept := ships[0]
ships[0].crew.reserve(9)
ships[0].crew.shrinkToFit()
print(kept.crew)
for turn in 0 ..< 2 do
    each := ships[0]
    print(each.fuel)
    ships[0].fuel += 1
)";
    const ProgramRun run = buildAndRun("plainNameKeeps", source);
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "1\n7\n1 7\nShip(fuel = 4, speed = 99, crew = [7, 5])\n6\n6\n7\n[3, 5]\n7\n8\n");
}

// `ships[i]` beside `ships[j]`: only the running program knows whether they are one ship, so it stops there, before the
// change.
TEST(aPlainNamesElementChangedAtAnotherPositionStops) {
    const std::string fuel = "`a` still looks at `ships[1]`, so its `fuel`";
    const std::string all = "`a` still looks at `ships[1]`, so it";
    stopsBefore("nameSet", "ships[i]", "ships[j].fuel = 99", "a.fuel", fuel);
    stopsBefore("nameAdded", "ships[i]", "ships[j].fuel += 90", "a", fuel);
    stopsBefore("nameSeveral", "ships[i]", "k, ships[j].fuel = 5, 99", "a.fuel", fuel);
    stopsBefore("nameReplaced", "ships[i]", "ships[j] = Ship(9, 0, [])", "a.speed", all);
    stopsBefore("nameMethod", "ships[i]", "ships[j].burn()", "a.fuel", all);
    stopsBefore("nameGiven", "ships[i]", "refuel(ships[j])", "a.fuel", all);
    stopsBefore("nameNumberGiven", "ships[i]", "fill(ships[j].fuel)", "a.fuel", fuel);
    stopsBefore("nameTwice", "ships[i]", "ships[i].fuel = 99", "a.fuel", fuel);
}

// A list inside the element, and a ship in a list of its own, where both positions are compared.
TEST(aPlainNamesListChangedAtAnotherPositionStops) {
    const std::string crew = "`a` still looks at `ships[1]`, so its `crew`";
    stopsBefore("nameAppend", "ships[i]", "ships[j].crew.append(5)", "a.crew", crew);
    stopsBefore("nameClear", "ships[i]", "ships[j].crew.clear()", "a.crew", crew);
    stopsBefore("nameNumber", "ships[i]", "ships[j].crew[k] = 5", "a.crew[0]", crew);
    stopsBefore("nameWindow", "ships[i]", "ships[j].crew[0 .. 1] = 5", "a.crew", crew);
    stopsBefore("nameList", "ships[i].crew", "ships[j].crew[0] = 5", "a", "`a` still looks at `ships[i].crew`, so it");
    stopsBefore("nameNested", "fleets[i].ships[j]", "fleets[j].ships[k + 1].fuel = 99", "a.fuel",
                "`a` still looks at `fleets[i].ships[1]`, so its `fuel`");
    stopsBefore("nameAround", "fleets[i]", "fleets[j].ships[k].fuel = 99", "a.ships[0]",
                "`a` still looks at `fleets[1]`, so its `ships`");
}

// Two ships, another part, or a name not read again. The name's position is the one it was given with, whatever `i` is
// since.
TEST(aPlainNamesElementBesideAnotherRunsOn) {
    const std::string source = R"(Ship := struct
    fuel: i64
    speed: i64
    crew: List[i64]
Fleet := struct
    ships: List[Ship]
ships := [Ship(1, 10, [7, 8]), Ship(2, 20, [9]), Ship(3, 30, [4])]
for i in 0 ..< len(ships) do
    a := ships[i]
    for j in i + 1 ..< len(ships) do
        ships[j].fuel += a.fuel
        ships[j].crew[0] = 0
        print(a.fuel, a.crew[0])
i, j := 1, 1
a := ships[i]
ships[j].speed = 5
print(a.fuel)
ships[j].fuel = 6
i = 2
b := ships[i]
i = 0
ships[i].fuel = 9
j = 0
ships[j].fuel += 1
print(b.fuel)
fleets := [Fleet([Ship(3, 30, [1]), Ship(6, 6, [6])]), Fleet([Ship(4, 40, [2]), Ship(5, 50, [3])])]
c := fleets[i].ships[j]
fleets[i].ships[j + 1].fuel = 0
fleets[i + 1].ships[j].fuel = 0
print(c.fuel)
for turn in 0 ..< 2 do
    each := ships[turn]
    print(each.fuel)
    ships[j].fuel += 1
)";
    const ProgramRun run = buildAndRun("plainNameBeside", source);
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "1 7\n1 7\n3 0\n3\n7\n3\n10\n6\n");
}

// Whether the name is read later is seen from the code, so a read in a loop's next round or in a branch not taken
// counts, as for the error.
TEST(aPlainNamePerhapsReadLaterStopsToo) {
    const std::string start = R"(Ship := struct
    fuel: i64
    crew: List[i64]
ships := [Ship(1, [7]), Ship(2, [9])]
lead := ships[0]
for i in 0 ..< 2 do
)";
    const std::string message = "`lead` still looks at `ships[0]`, so its `fuel` can't change here; `lead` is used ";
    const ProgramRun round = buildAndRun("nameNextRound", start + "    ships[i].fuel += lead.fuel\n");
    CHECK(round.errors.starts_with(runtimeError(message + "again on line 7, in the loop's next round", 7, 5)));
    const ProgramRun branch = buildAndRun("nameInBranch", start + R"(    if i == 0 then
        ships[i].fuel = 5
if len(ships) == 9 then
    print(lead.fuel)
)");
    CHECK(branch.errors.starts_with(runtimeError(message + "on line 10", 8, 9)));
}
