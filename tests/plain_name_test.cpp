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
    // A line before the name's.
    std::string before = "";
};

const std::vector<Named> names = {
    {.ball = "w.ball", .named = "w.ball", .read = "s"},
    {.ball = "w.balls[1]", .named = "w.balls[1]", .read = "s"},
    {.ball = "w.rows[1][0]", .named = "w.rows[1]", .read = "s[0]"},
    {.ball = "w.boxes[1].ball", .named = "w.boxes[1]", .read = "s.ball"},
    {.ball = "w.pair[0]", .named = "w.pair", .read = "s[0]"},
    {.ball = "m.ball", .named = "m.ball", .read = "s", .before = "m := if p == 0 then mut w.boxes[0] else mut w.box"},
    {.ball = "m[0]", .named = "m[0]", .read = "s", .before = "m := if p == 0 then mut w.rows[0] else mut w.rows[q]"},
};

// The same where only the running program knows whether the two places are one.
const std::vector<Named> namesByRun = {
    {.ball = "w.balls[q]", .named = "w.balls[p]", .read = "s"},
    {.ball = "w.balls[1]", .named = "w.balls[p]", .read = "s"},
    {.ball = "w.rows[q][0]", .named = "w.rows[p]", .read = "s[0]"},
    {.ball = "w.rows[q][p]", .named = "w.rows[p][q]", .read = "s"},
    {.ball = "w.boxes[q].ball", .named = "w.boxes[p]", .read = "s.ball"},
};

// The name is a loop's, over the list holding the ball.
const std::vector<Named> namesOfLoops = {
    {.ball = "w.balls[q]", .named = "w.balls", .read = "s"},
    {.ball = "w.balls[1]", .named = "w.balls", .read = "s"},
    {.ball = "w.rows[q][0]", .named = "w.rows", .read = "s[0]"},
    {.ball = "w.rows[q][p]", .named = "w.rows[p]", .read = "s"},
    {.ball = "w.boxes[q].ball", .named = "w.boxes", .read = "s.ball"},
    {.ball = "w.balls[q]", .named = "w.balls[0 .. 1]", .read = "s"},
    {.ball = "w.rows[q][0]", .named = "w.rows[p ..]", .read = "s[0]"},
    {.ball = "w.balls[q]", .named = "ballsFrom(w.balls, p)", .read = "s"},
};

// The name is a window holding the ball, or the ball is reached through one.
const std::vector<Named> namesOfWindows = {
    {.ball = "w.balls[1]", .named = "w.balls[0 .. 1]", .read = "s[1]"},
    {.ball = "w.rows[1][0]", .named = "w.rows[0 .. 1]", .read = "s[1][0]"},
    {.ball = "w.rows[1][0]", .named = "w.rows[1][0 ..< 1]", .read = "s[0]"},
    {.ball = "w.boxes[1].ball", .named = "w.boxes[0 <.. 1]", .read = "s[0].ball"},
    {.ball = "m[1]", .named = "w.balls[1]", .read = "s", .before = "m := mut w.balls[0 .. 1]"},
    {.ball = "m[0]", .named = "w.balls[0 .. 1]", .read = "s[1]", .before = "m := mut w.balls[1 .. 1]"},
    {.ball = "w.balls[1]", .named = "w.balls[0 .. 1][1 .. 1]", .read = "s[0]"},
    {.ball = "w.rows[1][0]", .named = "m[1]", .read = "s[0]", .before = "m := w.rows[0 .. 1]"},
};
const std::vector<Named> namesOfWindowsByRun = {
    {.ball = "w.balls[q]", .named = "w.balls[0 .. 1]", .read = "s[1]"},
    {.ball = "w.balls[1]", .named = "w.balls[p ..]", .read = "s[0]"},
    {.ball = "w.rows[q][0]", .named = "w.rows[p .. q]", .read = "s[0][0]"},
    {.ball = "w.rows[q][p]", .named = "w.rows[p][.. q]", .read = "s[0]"},
    {.ball = "w.boxes[q].ball", .named = "w.boxes[p ..]", .read = "s[0].ball"},
    {.ball = "m[0]", .named = "w.balls[p]", .read = "s", .before = "m := mut w.balls[q ..]"},
    {.ball = "m[q]", .named = "w.balls[p ..]", .read = "s[0]", .before = "m := mut w.balls[0 ..]"},
    {.ball = "w.balls[1]", .named = "w.balls[p ..][0 ..]", .read = "s[0]"},
    {.ball = "w.rows[q][0]", .named = "m[0]", .read = "s[0]", .before = "m := w.rows[p ..]"},
};

// The name is one an `if` picked.
const std::vector<Named> namesPicked = {
    {.ball = "w.ball", .named = "if p == 0 then w.ball else w.box.ball", .read = "s"},
    {.ball = "w.balls[q]", .named = "if p == 0 then w.ball else w.balls[p]", .read = "s"},
    {.ball = "w.balls[1]", .named = "if p == 0 then w.balls[0] else w.balls[1]", .read = "s"},
    {.ball = "w.rows[q][0]", .named = "if p == 0 then w.rows[0] else w.rows[p]", .read = "s[0]"},
    {.ball = "w.boxes[q].ball", .named = "if p == 0 then w.box else w.boxes[1]", .read = "s.ball"},
    {.ball = "w.balls[q]", .named = "if p == 0 then w.balls[0 .. 0] else w.balls[p ..]", .read = "s[0]"},
};

// Functions giving back what they were given, for the names below.
const std::string givers = R"(ballAt(balls: List[Ball], at: i64) := balls[at]
boxAt(boxes: List[Box], at: i64) := boxes[at]
rowAt(rows: List[List[Ball]], at: i64) := rows[at]
ballOfBoxes(boxes: List[Box], at: i64) := boxes[at].ball
oneOf(one: Ball, two: Ball, at: i64) := if at == 0 then one else two
ownBall(whole: World) := whole.ball
ballOfBox(box: Box) := box.ball
ballsFrom(balls: List[Ball], start: i64) := balls[start ..]
liveFrom(mut balls: List[Ball], start: i64) := balls[start ..]
rowsFrom(rows: List[List[Ball]], start: i64) := rows[start ..]
boxesFrom(boxes: List[Box], start: i64) := boxes[start ..]
startOfRow(rows: List[List[Ball]], at: i64) := rows[at][0 .. 0]
startOfOne(one: List[Ball], two: List[Ball], at: i64) := if at == 0 then one[0 .. 0] else two[0 .. 0]
liveOfOne(mut one: List[Ball], mut two: List[Ball], at: i64) := if at == 0 then one[0 .. 0] else two[0 .. 0]
)";

// The name is for what a function gave back, always the same part of what it was given.
const std::vector<Named> namesGiven = {
    {.ball = "w.ball", .named = "ownBall(w)", .read = "s"},
    {.ball = "w.boxes[1].ball", .named = "ballOfBox(w.boxes[1])", .read = "s"},
};

// The same where only the function knows which part it gave back.
const std::vector<Named> namesGivenByRun = {
    {.ball = "w.balls[q]", .named = "ballAt(w.balls, p)", .read = "s"},
    {.ball = "w.balls[1]", .named = "ballAt(w.balls, p)", .read = "s"},
    {.ball = "w.rows[q][0]", .named = "rowAt(w.rows, p)", .read = "s[0]"},
    {.ball = "w.rows[q][p]", .named = "ballAt(w.rows[p], q)", .read = "s"},
    {.ball = "w.boxes[q].ball", .named = "boxAt(w.boxes, p)", .read = "s.ball"},
    {.ball = "w.boxes[q].ball", .named = "ballOfBoxes(w.boxes, p)", .read = "s"},
    {.ball = "w.ball", .named = "oneOf(w.ball, w.box.ball, p)", .read = "s"},
    {.ball = "w.balls[q]", .named = "if p == 0 then w.ball else ballAt(w.balls, p)", .read = "s"},
    {.ball = "w.boxes[q].ball", .named = "boxAt(w.boxes, p).ball", .read = "s"},
};

// The same, the ball reached through a window, named as one written out can't be exchanged.
const std::vector<Named> namesGivenThroughWindows = {
    {.ball = "m[q]", .named = "ballAt(w.balls, p)", .read = "s", .before = "m := mut w.balls[0 ..]"},
    {.ball = "m[0]", .named = "ballAt(w.balls, p)", .read = "s", .before = "m := mut w.balls[p ..]"},
    {.ball = "m[0]", .named = "ballAt(w.balls, p)", .read = "s", .before = "m := mut w.balls[0 ..][p ..]"},
    {.ball = "m[q][0]", .named = "rowAt(w.rows, p)", .read = "s[0]", .before = "m := mut w.rows[0 ..]"},
    {.ball = "m[p]", .named = "ballAt(w.rows[p], q)", .read = "s", .before = "m := mut w.rows[q][0 ..]"},
    {.ball = "m[q].ball", .named = "boxAt(w.boxes, p)", .read = "s.ball", .before = "m := mut w.boxes[0 ..]"},
    {.ball = "m[q].ball", .named = "ballOfBoxes(w.boxes, p)", .read = "s", .before = "m := mut w.boxes[0 ..]"},
    {.ball = "m[q][p]", .named = "startOfRow(w.rows, q)", .read = "s[0]", .before = "m := mut w.rows[0 ..]"},
    {.ball = "m[q]",
     .named = "if p == 0 then w.ball else ballAt(w.balls, p)",
     .read = "s",
     .before = "m := mut w.balls[0 ..]"},
};

// The name is for a window a function gave back, or lies in one: only the function knows where it begins and ends.
const std::vector<Named> namesOfWindowsGiven = {
    {.ball = "w.balls[q]", .named = "ballsFrom(w.balls, p)", .read = "s[0]"},
    {.ball = "w.balls[1]", .named = "liveFrom(w.balls, p)", .read = "s[0]"},
    {.ball = "w.rows[q][0]", .named = "rowsFrom(w.rows, p)", .read = "s[0][0]"},
    {.ball = "w.rows[1][0]", .named = "rowsFrom(w.rows, p)[0]", .read = "s[0]"},
    {.ball = "w.rows[q][p]", .named = "startOfRow(w.rows, q)", .read = "s[0]"},
    {.ball = "w.boxes[q].ball", .named = "boxesFrom(w.boxes, p)", .read = "s[0].ball"},
    {.ball = "w.boxes[q].ball", .named = "boxesFrom(w.boxes, p)[0]", .read = "s.ball"},
    {.ball = "w.balls[1]", .named = "ballsFrom(w.balls, p)[0 .. 0]", .read = "s[0]"},
    {.ball = "w.balls[1]", .named = "ballsFrom(w.balls[0 ..], p)", .read = "s[0]"},
    {.ball = "w.balls[1]", .named = "ballsFrom(ballsFrom(w.balls, p), 0)", .read = "s[0]"},
    {.ball = "w.balls[1]", .named = "ballAt(ballsFrom(w.balls, p), 0)", .read = "s"},
    {.ball = "w.boxes[1].ball", .named = "ballOfBox(boxesFrom(w.boxes, p)[0])", .read = "s"},
    {.ball = "w.balls[q]", .named = "startOfOne(w.balls, w.rows[0], p)", .read = "s[0]"},
    {.ball = "w.balls[q]", .named = "liveOfOne(w.balls, w.rows[0], p)", .read = "s[0]"},
    {.ball = "m[0]", .named = "ballsFrom(w.balls, p)", .read = "s[0]", .before = "m := mut w.balls[q ..]"},
    {.ball = "w.balls[q]", .named = "if p == 0 then w.balls[0 .. 0] else ballsFrom(w.balls, p)", .read = "s[0]"},
};

// The ball is changed through a name an `if` picked, under a plain name for a place that may be the one.
const std::string picksBall = "m := if p == 0 then mut w.ball else mut w.balls[q]";
const std::string picksBox = "m := if p == 0 then mut w.box else mut w.boxes[q]";
const std::string picksRow = "m := if p == 0 then mut w.rows[0] else mut w.rows[q]";
const std::vector<Named> changedThroughPicked = {
    {.ball = "m", .named = "w.ball", .read = "s", .before = picksBall},
    {.ball = "m", .named = "w.balls[p]", .read = "s", .before = picksBall},
    {.ball = "m.ball", .named = "w.boxes[1]", .read = "s.ball", .before = picksBox},
    {.ball = "m[0]", .named = "w.rows[1]", .read = "s[0]", .before = picksRow},
    {.ball = "m", .named = "if p == 1 then w.ball else w.balls[1]", .read = "s", .before = picksBall},
};

// Changed through a window an `if` picked: only the running program knows whether it was the ball's.
bool isPickedWindow(const std::string& change) {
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

// `a` is read on the last line, after the fleet's: the program stops at the line before that, nothing changed yet, so
// `told` has printed nothing.
void stopsAtChange(const std::string& name, const std::string& lines, const std::string& message) {
    const std::string source = fleet + lines;
    const ProgramRun run = buildAndRun(name, source);
    CHECK_EQUAL(run.output, "");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    const auto last = std::ranges::count(source, '\n');
    CHECK_EQUAL(run.errors.substr(0, run.errors.find('\n')),
                std::format("error at run time: {} can't change here; `a` is used on line {}", message, last));
    CHECK(run.errors.contains(std::format("program.car:{}:", last - 1)));
}

// `a` named, a change made elsewhere, `a` read.
void stopsBefore(const std::string& name, const std::string& looked, const std::string& change, const std::string& read,
                 const std::string& message) {
    stopsAtChange(name, std::format("a := {}\n{}\nprint({}, k)\n", looked, change, read), message);
}

// The same in a loop's first round, `a` its name.
void stopsInLoop(const std::string& name, const std::string& over, const std::string& change, const std::string& read,
                 const std::string& message) {
    stopsAtChange(name, std::format("for a in {} do\n    {}\n    print({}, k)\n", over, change, read), message);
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

// A whole variable's part replaced, `w.ball = ...`, while what a call gave back may be it: refused already, whichever
// it was, as the look may lie in it.
bool isCutOff(const Named& name, const std::string& change) {
    return name.named.starts_with("oneOf(w.ball") && change.starts_with("@ = ");
}

std::string notAsExpected(const std::string& how, const std::vector<std::string>& found,
                          const std::vector<std::string>& expected) {
    std::string wrong;
    for (const std::string& code : expected) {
        if (!std::ranges::contains(found, code)) {
            wrong += "not " + how + ":\n" + code;
        }
    }
    for (const std::string& code : found) {
        if (!std::ranges::contains(expected, code)) {
            wrong += how + ", but not to be:\n" + code;
        }
    }
    return wrong;
}

// Each change in a function of its own, the ball read by its plain name afterwards; and again never read, which is
// fine: told while compiling, or checked while running. In a loop the name is the loop's.
void everyChangeUnder(const std::vector<Named>& names, bool byRun, bool inLoop = false) {
    std::vector<std::string> all = changes;
    all.append_range(exchanges);
    std::string program = declarations + givers;
    // By the line: the function it is in, if the change there is to be told.
    std::vector<std::string> functionOfLine(static_cast<std::size_t>(std::ranges::count(program, '\n')));
    std::vector<std::string> expected;
    std::vector<std::string> expectedByRun;
    int number = 0;
    for (const Named& name : names) {
        for (const std::string& change : all) {
            for (const bool isRead : {true, false}) {
                const std::string changed = replaced(replaced(change, '@', name.ball), '#', "");
                const std::string read = isRead ? std::format("print({0}.n, {0}.points)\n", name.read) : "";
                const std::string start =
                    "i, k, other := 1, 7, [8, 9]\n" + (name.before.empty() ? "" : name.before + "\n");
                const std::string rest = std::format("{}\n{}print(k)\n", changed, read);
                const std::string lines = inLoop ? std::format("for s in {} do\n{}", name.named, indented(start + rest))
                                                 : std::format("{}s := {}\n{}", start, name.named, rest);
                const std::string code =
                    std::format("case{}(mut w: World, r: i64, p: i64, q: i64) :=\n{}", number++, indented(lines));
                program += code;
                functionOfLine.resize(functionOfLine.size() + static_cast<std::size_t>(std::ranges::count(code, '\n')),
                                      code);
                if (isRead) {
                    const bool isChecked = (byRun || isPickedWindow(change)) && !isCutOff(name, change);
                    (isChecked ? expectedByRun : expected).push_back(code);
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
        told.push_back(functionOfLine[static_cast<std::size_t>(lineAt(*front, one.span->start))]);
        if (!toldAt.insert(one.span->start.value).second) {
            wrong += "told twice at one place:\n" + told.back();
        }
    }
    std::vector<std::string> checked;
    for (const int line : linesChecked(*front)) {
        checked.push_back(functionOfLine[static_cast<std::size_t>(line)]);
    }
    wrong += notAsExpected("told while compiling", told, expected);
    wrong += notAsExpected("checked while running", checked, expectedByRun);
    CHECK_EQUAL(wrong, "");
}

} // namespace

TEST(everyChangeUnderAPlainNameIsTold) {
    everyChangeUnder(names, false);
}

TEST(everyChangeAtAnotherPositionThanAPlainNamesIsChecked) {
    everyChangeUnder(namesByRun, true);
}

TEST(everyChangeUnderALoopsNameIsChecked) {
    everyChangeUnder(namesOfLoops, true, true);
}

TEST(everyChangeUnderAPlainWindowIsTold) {
    everyChangeUnder(namesOfWindows, false);
}

TEST(everyChangeUnderAPlainWindowElsewhereIsChecked) {
    everyChangeUnder(namesOfWindowsByRun, true);
}

TEST(everyChangeUnderAPlainNameAnIfPickedIsChecked) {
    everyChangeUnder(namesPicked, true);
}

TEST(everyChangeThroughANameAnIfPickedIsChecked) {
    everyChangeUnder(changedThroughPicked, true);
}

TEST(everyChangeUnderANameAlwaysGivenBackIsTold) {
    everyChangeUnder(namesGiven, false);
}

TEST(everyChangeUnderANameAFunctionGaveBackIsChecked) {
    everyChangeUnder(namesGivenByRun, true);
}

TEST(everyChangeUnderAWindowAFunctionGaveBackIsChecked) {
    everyChangeUnder(namesOfWindowsGiven, true);
}

TEST(everyChangeThroughAWindowToWhatAFunctionGaveBackIsChecked) {
    everyChangeUnder(namesGivenThroughWindows, true);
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

// A loop's name looks at the element its round is on, which only the running program knows.
TEST(aLoopsPlainNameChangedElsewhereStops) {
    const std::string fuel = "`a` still looks at `ships[0]`, so its `fuel`";
    const std::string all = "`a` still looks at `ships[0]`, so it";
    stopsInLoop("loopSet", "ships", "ships[0].fuel = 99", "a.fuel", fuel);
    stopsInLoop("loopAdded", "ships", "ships[k].fuel += 90", "a", fuel);
    stopsInLoop("loopMethod", "ships", "ships[k].burn()", "a.fuel", all);
    stopsInLoop("loopGiven", "ships", "refuel(ships[k])", "a.fuel", all);
    stopsInLoop("loopAppend", "ships", "ships[k].crew.append(5)", "a.crew",
                "`a` still looks at `ships[0]`, so its `crew`");
    stopsInLoop("loopOther", "ships", "for b in mut ships do b.fuel += 90", "a.fuel", fuel);
    stopsInLoop("loopNested", "fleets[i].ships", "fleets[j].ships[k].fuel = 99", "a.fuel",
                "`a` still looks at `fleets[i].ships[0]`, so its `fuel`");
    stopsInLoop("loopAround", "fleets", "fleets[k].ships[0].fuel = 99", "a.ships[0]",
                "`a` still looks at `fleets[0]`, so its `ships[0].fuel`");
}

// Beside a list's brackets no position is told; and a list inside the round's element, named in the round.
TEST(aLoopsPlainNameToldInOtherWordsStops) {
    stopsInLoop("loopBrackets", "(ships)", "ships[k].fuel = 99", "a.fuel",
                "`a` still looks into `(ships)`, so its `fuel`");
    stopsAtChange("loopPart", "for ship in ships do\n    a := ship.crew\n    ships[k].crew[0] = 5\n    print(a)\n",
                  "`a` still looks at `ship.crew`, so it");
}

// Rounds before the one it stops in are run, and `continue` counts as a round.
TEST(aLoopsPlainNameChangedInALaterRoundStopsThere) {
    const ProgramRun run = buildAndRun("loopLater", R"(Ship := struct
    fuel: i64
    crew: List[i64]
ships := [Ship(1, [7]), Ship(2, [8]), Ship(3, [9])]
for ship in ships do
    if ship.fuel == 1 then continue
    ships[2].fuel += 10
    print(ship.fuel)
)");
    CHECK_EQUAL(run.output, "2\n");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    const std::string message = "`ship` still looks at `ships[2]`, so its `fuel` can't change here; `ship` is used ";
    CHECK(run.errors.starts_with(runtimeError(message + "on line 8", 7, 5)));
}

// Another part, another ship, a name not read again in its round, the old value read first, a live name, small ones.
TEST(aLoopsPlainNameBesideAChangeRunsOn) {
    const ProgramRun run = buildAndRun("loopBeside", R"(Ship := struct
    fuel: i64
    speed: i64
    crew: List[i64]
Dot := struct
    x: i64
ships := [Ship(1, 0, [7]), Ship(2, 0, [8]), Ship(3, 0, [9])]
for ship in ships do
    for other in mut ships do
        other.speed += ship.fuel
print(ships[0].speed, ships[1].speed, ships[2].speed)
i := 0
for ship in ships do
    i += 1
    if i < 3 then
        ships[i].fuel += ship.fuel
print(ships[0].fuel, ships[1].fuel, ships[2].fuel)
for ship in ships do
    print(ship.fuel)
    ships[0].fuel += 1
for ship in ships do
    fuel := ship.fuel
    for other in mut ships do
        other.fuel += fuel
print(ships[0].fuel, ships[1].fuel, ships[2].fuel)
for ship in mut ships do
    ships[0].fuel = 50
    print(ship.fuel)
dots := [Dot(1), Dot(2)]
for dot in dots do
    dots[0].x = 9
    print(dot.x)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "6 6 6\n1 3 6\n1\n3\n6\n32 31 34\n50\n31\n34\n1\n2\n");
}

// A changed position against the window's two ends, each end the last to stop there; a window changed; and a change
// through another window or a window of one. `u[i]` is told with the number it is.
TEST(aPlainWindowChangedElsewhereStops) {
    const std::string numbers = "u := [10, 11, 12, 13, 14, 15]\nlow, high := 2, 4\n";
    const auto stops = [&](const std::string& name, const std::string& window, const std::string& change,
                           const std::string& changed) {
        stopsAtChange(name, std::format("{}a := {}\n{}\nprint(a)\n", numbers, window, change),
                      std::format("`a` still looks at `{}`, so `{}`", window, changed));
    };
    stops("windowFirst", "u[low .. high]", "u[i + 1] = 99", "u[2]");
    stops("windowLast", "u[low .. high]", "u[i + 3] = 99", "u[4]");
    stops("windowWritten", "u[low .. high]", "u[3] += 1", "u[3]");
    stops("windowOpenStart", "u[i <.. high]", "u[i + 1] = 99", "u[2]");
    stops("windowOpenEnd", "u[low ..< high]", "u[high - 1] = 99", "u[3]");
    stops("windowToLast", "u[low ..]", "u[last] = 99", "u[5]");
    stops("windowFromFirst", "u[.. low]", "u[k] = 99", "u[0]");
    stops("windowGiven", "u[low .. high]", "fill(u[high])", "u[4]");
    stops("windowFilled", "u[low .. high]", "u[high ..] = 0", "u[high ..]");
    stops("windowOverwritten", "u[low .. high]", "u[.. low] = [1, 2, 3]", "u[.. low]");
    stops("windowThroughWindow", "u[low .. high]", "b := mut u[i ..]\nb[i] = 99", "b[1]");
    stops("windowThroughTwo", "u[low .. high]", "b := mut u[i ..]\nc := mut b[i ..]\nc[k] = 99", "c[0]");
    stops("windowThroughName", "u[low .. high]", "b := mut u[high]\nb = 99", "b");
    stops("windowStruct", "ships[k .. j]", "ships[j].fuel = 99", "ships[j].fuel");
    stops("windowOfWindow", "u[i ..][i .. high]", "u[low] = 99", "u[2]");
    stopsAtChange("windowPicked",
                  numbers + "a := if i == 0 then u[.. low] else u[low .. high]\nu[high] = 99\nprint(a)\n",
                  "`a` still looks at `u[low .. high]`, so `u[4]`");
    stops("windowInRow", "ships[i].crew[k .. j]", "ships[j].crew[k] = 99", "ships[j].crew[k]");
}

// An element named, its list changed through a window.
TEST(aPlainNamesElementChangedThroughAWindowStops) {
    stopsBefore("throughWindow", "ships[i]", "b := mut ships[k ..]\nb[j].fuel = 99", "a.fuel",
                "`a` still looks at `ships[1]`, so its `fuel`");
    stopsBefore("throughStart", "ships[1]", "b := mut ships[i ..]\nb[k].fuel = 99", "a.fuel",
                "`a` still looks at `ships[1]`, so its `fuel`");
    stopsBefore("throughUnnamed", "ships[i]", "ships[j ..][k].fuel = 99", "a.fuel",
                "`a` still looks at `ships[1]`, so its `fuel`");
}

// Beside the window at every start and end, empty ones too; another element of it than the one read; a name not read
// again, a copy and a live one. A position outside its own window is told as that.
TEST(aPlainWindowBesideAChangeRunsOn) {
    const std::string source = R"(u := [0, 0, 0, 0, 0]
same := 0
for low in 0 .. 5 do
    for high in low - 1 .. 4 do
        part := u[low .. high]
        for i in 0 .. 4 do
            if i < low or i > high then u[i] += 1
        for x in part do same += x
        later := u[low .. high]
        for i in 0 .. 4 do u[i] = 0
        if high < 4 then
            rest := u[high + 1 ..]
            u[low .. high] = 7
            for x in rest do same += x
        u[0 ..] = 0
print(same)
v := [1, 2, 3, 4]
part := v[1 .. 3]
v[0] = 9
v[3] = 8
print(part[0], part[1])
k := 0
v[k] = 7
print(part[1])
own := v[1 .. 2].copy()
live := mut v[1 .. 2]
v[1] = 5
print(own, live)
again := v[0 .. 1]
v[1 .. 2] = again
print(v)
)";
    const ProgramRun run = buildAndRun("windowBeside", source);
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "0\n2 3\n3\n[2, 3] [5, 3]\n[7, 7, 5, 8]\n");
    const std::string outside = "u := [1, 2, 3, 4]\na := u[k .. 1]\nb := mut u[2 .. 3]\nb[k - 1] = 9\nprint(a)\n";
    const ProgramRun stopped = buildAndRun("windowOutside", fleet + outside);
    CHECK_EQUAL(stopped.exitCode, runtimeErrorExitCode);
    CHECK(stopped.errors.contains("index -1 is out of range for a list of length 2"));
    CHECK(!stopped.errors.contains("still looks"));
}

const std::string twoFleets = "one := Fleet([Ship(7, 0, [1])])\ntwo := Fleet([Ship(8, 0, [2])])\n";

// A name an `if` picked looks where the side that ran did, told by that side's place.
TEST(aPlainNameAnIfPickedChangedElsewhereStops) {
    const std::string fuel = "`a` still looks at `ships[1]`, so its `fuel`";
    const std::string picked = "if k == 1 then ships[0] else ships[i]";
    stopsBefore("pickedSet", picked, "ships[1].fuel = 99", "a.fuel", fuel);
    stopsBefore("pickedGiven", picked, "refuel(ships[j])", "a.fuel", "`a` still looks at `ships[1]`, so it");
    stopsBefore("pickedLoop", picked, "for b in mut ships do b.fuel += 1", "a.fuel", fuel);
    stopsBefore("pickedFirst", "if k == 0 then ships[i] else ships[0]", "ships[1].fuel = 99", "a.fuel", fuel);
    stopsBefore("pickedOtherList", "if k == 1 then ships[0] else fleets[i].ships[j]", "fleets[1].ships[1].fuel = 99",
                "a.fuel", "`a` still looks at `fleets[i].ships[1]`, so its `fuel`");
    stopsBefore("pickedNested", "if k == 1 then ships[0] else if j == 0 then ships[0] else ships[i]",
                "ships[1].fuel = 99", "a.fuel", fuel);
    stopsAtChange("pickedLines", R"(if k == 1 then
    a := ships[0]
else
    n := i
    a := ships[n]
ships[1].fuel = 99
print(a.fuel)
)",
                  fuel);
    stopsAtChange("pickedPart", R"(best := if k == 1 then ships[0] else ships[i]
a := best.crew
ships[1].crew[0] = 5
print(a)
)",
                  "`a` still looks at `best.crew`, so it");
    stopsAtChange("pickedField",
                  twoFleets + "a := if k == 1 then one.ships else two.ships\n" +
                      "two.ships[0].fuel = 9\nprint(a[0].fuel)\n",
                  "`a` still looks at `two.ships`, so it");
}

// The change goes through a name an `if` picked, or both names do.
TEST(aPlainNameChangedThroughOneAnIfPickedStops) {
    const std::string fuel = "`a` still looks at `ships[1]`, so its `fuel`";
    const std::string best = "best := if k == 1 then mut ships[0] else mut ships[i]\n";
    stopsAtChange("throughPicked", best + "a := ships[1]\nbest.fuel = 99\nprint(a.fuel)\n", fuel);
    stopsAtChange("throughPickedMethod", best + "a := ships[1]\nbest.burn()\nprint(a.fuel)\n",
                  "`a` still looks at `ships[1]`, so it");
    stopsAtChange("bothPicked", best + "a := if j == 0 then ships[0] else ships[j]\nbest.fuel = 99\nprint(a.fuel)\n",
                  fuel);
    stopsAtChange("pickedFromPicked",
                  best + "a := if j == 0 then ships[0].crew else best.crew\nships[1].crew[0] = 5\nprint(a)\n",
                  "`a` still looks at `best.crew`, so it");
    stopsAtChange("throughPickedField",
                  twoFleets + "best := if k == 1 then mut one.ships else mut two.ships\n" +
                      "a := two.ships\nbest[0].fuel = 9\nprint(a[0].fuel)\n",
                  "`a` still looks at `two.ships`, so it");
}

// The side that didn't run, another part, a side with a value of its own or a `mut`, and a name not read again. In a
// loop each round asks which side was its own.
TEST(aPlainNameAnIfPickedBesideAChangeRunsOn) {
    const ProgramRun run = buildAndRun("pickedBeside", R"(Ship := struct
    fuel: i64
    speed: i64
    crew: List[i64]
ships := [Ship(1, 10, [7, 8]), Ship(2, 20, [9]), Ship(3, 30, [4])]
i := 1
best := if ships[0].fuel > ships[i].fuel then ships[0] else ships[i]
ships[0].fuel = 50
ships[2].fuel += best.fuel
ships[1].speed = 5
print(best.fuel, ships[2].fuel)
ships[1].fuel = 6
for turn in 0 ..< 4 do
    each := if turn % 2 == 0 then ships[turn % 3] else Ship(turn, 0, [turn])
    if turn % 2 == 1 then
        ships[0].fuel = 0
        ships[2].fuel = 0
    print(each.fuel)
for at in 0 ..< 3 do
    if at == 0 then
        one := ships[at]
    else
        n := 3 - at
        one := ships[n]
    ships[at].speed += 1
    ships[(4 - at) % 3].fuel += 1
    print(one.fuel)
live := if i == 1 then mut ships[1] else mut ships[2]
other := ships[2]
live.fuel = 70
print(live.fuel, other.fuel)
some := if i == 1 then mut ships[0] else ships[2]
ships[0].fuel = 80
print(some.fuel)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "2 5\n50\n1\n0\n3\n0\n0\n7\n70 1\n80\n");
}

const std::string pickers = R"(longest(one: List[i64], two: List[i64]) := if len(one) > len(two) then one else two
pick(some: List[Ship], at: i64) := some[at]
fleetOf(some: List[Fleet], at: i64) := some[at]
deep(some: List[Fleet], at: i64, inside: i64) := some[at].ships[inside]
crewOf(some: List[Ship], at: i64) := some[at].crew
either(one: Ship, two: Ship, at: i64) := if at == 0 then one else two
row(mut some: List[List[i64]], at: i64) := some[at]
burnAll(mut some: List[Ship]) := some[0].fuel = 9
)";

// What a function gave back lies where only the function knew, so the program compares where the two lie.
TEST(aPlainNameAFunctionGaveBackChangedElsewhereStops) {
    const auto stops = [](const std::string& name, const std::string& given, const std::string& change,
                          const std::string& read, const std::string& gave, const std::string& part) {
        stopsAtChange(name, pickers + std::format("a := {}\n{}\nprint({}, k)\n", given, change, read),
                      std::format("`{}` gave back {}, and `a` still looks at it, so {}", given, gave, part));
    };
    const std::string pick = "pick(ships, i)";
    stops("givenSet", pick, "ships[j].fuel = 99", "a.fuel", "`ships[1]`", "its `fuel`");
    stops("givenWritten", pick, "ships[1].fuel = 99", "a.fuel", "`ships[1]`", "its `fuel`");
    stops("givenReplaced", pick, "ships[j] = Ship(9, 0, [])", "a.speed", "`ships[1]`", "it");
    stops("givenMethod", pick, "ships[j].burn()", "a.fuel", "`ships[1]`", "it");
    stops("givenPassed", pick, "refuel(ships[j])", "a.fuel", "`ships[1]`", "it");
    stops("givenAppend", pick, "ships[j].crew.append(5)", "a.crew", "`ships[1]`", "its `crew`");
    stops("givenLoop", pick, "for b in mut ships do b.fuel += 1", "a.fuel", "`ships[1]`", "its `fuel`");
    stops("givenList", "crewOf(ships, i)", "ships[j].crew[k] = 5", "a", "`ships[1].crew`", "it");
    stops("givenAround", "fleetOf(fleets, i)", "fleets[j].ships[k].fuel = 99", "a.ships[0]", "`fleets[1]`",
          "its `ships`");
    stops("givenDeep", "deep(fleets, i, j)", "fleets[j].ships[k + 1].fuel = 99", "a.fuel", "a part of `fleets`",
          "its `fuel`");
    stops("givenArgument", "either(ships[0], ships[i], 1)", "ships[j].fuel = 99", "a.fuel", "`ships[i]`", "its `fuel`");
    stops("givenTwice", "pick(fleetOf(fleets, i).ships, j)", "fleets[j].ships[i].fuel = 99", "a.fuel",
          "a part of `fleetOf(fleets, i).ships`", "its `fuel`");
}

// Named in other words: whole lists, on a side of an `if`, a part of what was given back, and a loop over it.
TEST(aPlainNameForPartOfWhatAFunctionGaveBackStops) {
    const std::string side = "a := if k == 1 then ships[0] else pick(ships, i)\n";
    stopsAtChange("givenWhole", pickers + "one, two := [1, 2, 3], [4]\na := longest(one, two)\none[0] = 99\nprint(a)\n",
                  "`longest(one, two)` gave back `one`, and `a` still looks at it, so it");
    stopsAtChange("givenByMut", pickers + "grid := [[1], [2]]\na := row(grid, i)\ngrid[j][0] = 99\nprint(a)\n",
                  "`row(grid, i)` gave back `grid[1]`, and `a` still looks at it, so it");
    stopsAtChange("givenOnSide", pickers + side + "ships[j].fuel = 99\nprint(a.fuel)\n",
                  "`pick(ships, i)` gave back `ships[1]`, and `a` still looks at it, so its `fuel`");
    stopsAtChange("givenPart", pickers + "a := pick(ships, i).crew\nships[j].crew[0] = 5\nprint(a)\n",
                  "`a` still looks at `pick(ships, i).crew`, so it");
    stopsAtChange("givenRow",
                  pickers + "a := fleetOf(fleets, i).ships[j]\nfleets[j].ships[i].fuel = 5\nprint(a.fuel)\n",
                  "`a` still looks at `fleetOf(fleets, i).ships[j]`, so its `fuel`");
    stopsAtChange("givenLooped",
                  pickers + "for a in fleetOf(fleets, i).ships do\n    fleets[j].ships[0].fuel = 99\n" +
                      "    print(a.fuel)\n",
                  "`a` still looks into `fleetOf(fleets, i).ships`, so its `fuel`");
}

// The one not given back, a new one, another part, a name not read again, a copy, and two empty lists, which lie
// nowhere. A position outside its list is told as that, before anything is compared.
TEST(aPlainNameAFunctionGaveBackBesideAChangeRunsOn) {
    const std::string source = R"(Ship := struct
    fuel: i64
    speed: i64
    crew: List[i64]
Fleet := struct
    ships: List[Ship]
)" + pickers + R"(ownOr(xs: List[i64], own: bool) := if own then [5, 6] else xs
bare() -> List[i64] := []
ships := [Ship(1, 10, [7, 8]), Ship(2, 20, [9]), Ship(3, 30, [4])]
a, b := [1, 2, 3], [4]
best := longest(a, b)
b[0] = 99
print(best)
a[0] = 5
own := ownOr(a, true)
a[0] = 6
print(own, a)
for i in 0 ..< 3 do
    ship := pick(ships, i)
    ships[(i + 1) % 3].fuel += ship.fuel
    ships[i].speed = 0
    print(ship.fuel, ship.crew)
kept := pick(ships, 1).copy()
ships[1].fuel = 50
print(kept.fuel, ships[1].fuel)
fleets := [Fleet([Ship(3, 30, [1]), Ship(6, 6, [6])]), Fleet([Ship(4, 40, [2])])]
one := deep(fleets, 0, 1)
fleets[1].ships[0].fuel = 0
fleets[0].ships[0].fuel = 0
print(one.fuel)
none, other := bare(), bare()
empty := longest(none, other)
none[0 ..] = 5
print(empty)
)";
    const ProgramRun run = buildAndRun("givenBeside", source);
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "[1, 2, 3]\n[5, 6] [6, 2, 3]\n1 [7, 8]\n3 [9]\n6 [4]\n3 50\n6\n[]\n");
    const std::string outside = "a := deep(fleets, 0, 0)\nfleets[i + 8].ships[0].fuel = 5\nprint(a.fuel)\n";
    const ProgramRun stopped = buildAndRun("givenOutside", fleet + pickers + outside);
    CHECK_EQUAL(stopped.exitCode, runtimeErrorExitCode);
    CHECK(stopped.errors.contains("index 9 is out of range for a list of length 2"));
    CHECK(!stopped.errors.contains("still looks"));
}

// Reached through a window: one element of it, or all of it at once, what was given back at either end.
TEST(aPlainNameAFunctionGaveBackChangedThroughAWindowStops) {
    const auto stops = [](const std::string& name, const std::string& given, const std::string& change,
                          const std::string& read, const std::string& list, const std::string& part) {
        stopsAtChange(
            name, pickers + std::format("a := {}\n{}\nprint({}, k)\n", given, change, read),
            std::format("`{}` gave back a part of `{}`, and `a` still looks at it, so {}", given, list, part));
    };
    const std::string pick = "pick(ships, i)";
    stops("givenByWindow", pick, "ships[0 .. 1][j].fuel = 99", "a.fuel", "ships", "its `fuel`");
    stops("givenByWindowLater", pick, "ships[j ..][k].fuel = 99", "a.fuel", "ships", "its `fuel`");
    stops("givenByWindowTwice", pick, "ships[0 ..][j ..][k].fuel = 99", "a.fuel", "ships", "its `fuel`");
    stops("givenByWindowNamed", pick, "b := mut ships[j ..]\nb[k].fuel = 99", "a.fuel", "ships", "its `fuel`");
    stops("givenByWindowLoop", pick, "for b in mut ships[j ..] do b.fuel += 1", "a.fuel", "ships", "its `fuel`");
    stops("givenByWindowRow", "crewOf(ships, i)", "ships[j ..][k].crew[0] = 5", "a", "ships", "it");
    stops("givenByWindowDeep", "deep(fleets, i, j)", "fleets[j ..][k].ships[j ..][k].fuel = 99", "a.fuel", "fleets",
          "its `fuel`");
    stops("givenWholeFirst", pick, "ships[j ..] = [Ship(9, 0, [])]", "a.fuel", "ships", "it");
    stops("givenWholeLast", pick, "ships[0 .. j] = [Ship(8, 0, []), Ship(9, 0, [])]", "a.fuel", "ships", "it");
    stops("givenWholeTraded", pick, "ships[k .. k], ships[j .. j] = ships[j .. j], ships[k .. k]", "a.fuel", "ships",
          "it");
    stops("givenWholePassed", pick, "burnAll(ships[j ..])", "a.fuel", "ships", "it");
    // The number of the list the function was given is known there, so it is told.
    stopsAtChange("givenInWindowDeep",
                  pickers + "a := fleetOf(fleets, i)\nfleets[j].ships[k ..][j].fuel = 99\nprint(a.ships[0].fuel)\n",
                  "`fleetOf(fleets, i)` gave back `fleets[1]`, and `a` still looks at it, so its `ships`");
}

// Every element given back, beside every window, empty ones too: each change through one that misses the element. A
// position outside the window is told as that.
TEST(aPlainNameAFunctionGaveBackBesideAWindowRunsOn) {
    const std::string source = R"(Low := struct
    x: i64
Point := struct
    top: i64
    low: Low
lowOf(some: List[Point], at: i64) := some[at].low
points := [Point(0, Low(0)), Point(1, Low(1)), Point(2, Low(2)), Point(3, Low(3))]
seen, changed := 0, 0
for at in 0 .. 3 do
    for low in 0 .. 3 do
        for high in low - 1 .. 3 do
            kept := lowOf(points, at)
            for n in 0 .. high - low do
                if low + n != at then
                    points[low .. high][n].low.x += 100
                    points[low .. high][n].low.x -= 100
                    changed += 1
            if at < low or at > high then
                points[low .. high] = points[low .. high].copy()
                changed += 1
            seen += kept.x
print(seen, changed)
)";
    int seen = 0;
    int changed = 0;
    for (int at = 0; at <= 3; ++at) {
        for (int first = 0; first <= 3; ++first) {
            for (int last = first - 1; last <= 3; ++last) {
                const bool isIn = first <= at && at <= last;
                changed += last - first + 1 + (isIn ? -1 : 1);
                seen += at;
            }
        }
    }
    const ProgramRun run = buildAndRun("givenBesideWindow", source);
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, std::format("{} {}\n", seen, changed));
    const std::string outside = "a := pick(ships, i)\nships[0 .. 0][j].fuel = 5\nprint(a.fuel)\n";
    const ProgramRun stopped = buildAndRun("givenOutsideWindow", fleet + pickers + outside);
    CHECK_EQUAL(stopped.exitCode, runtimeErrorExitCode);
    CHECK(stopped.errors.contains("index 1 is out of range for a list of length 1"));
    CHECK(!stopped.errors.contains("still looks"));
}

const std::string windowGivers = R"(between(u: List[i64], low: i64, high: i64) := u[low .. high]
live(mut u: List[i64], low: i64, high: i64) := u[low .. high]
oneOf(mut one: List[i64], mut two: List[i64], first: bool) := if first then one[1 .. 2] else two[1 .. 2]
shipsFrom(some: List[Ship], low: i64) := some[low ..]
partOfCrew(some: List[Ship], at: i64) := some[at].crew[0 .. 0]
u, v := [10, 11, 12, 13, 14, 15], [20, 21, 22]
)";

// Only the function knows the window's ends, so where the changed element lies is compared with where the window does:
// each end the last to stop there.
TEST(aPlainWindowAFunctionGaveBackChangedElsewhereStops) {
    const auto stops = [](const std::string& name, const std::string& given, const std::string& change,
                          const std::string& read, const std::string& part) {
        stopsAtChange(name, windowGivers + std::format("a := {}\n{}\nprint({}, k)\n", given, change, read),
                      std::format("`a` still looks at `{}`, so {}", given, part));
    };
    const std::string window = "between(u, 2, 4)";
    stops("givenWindowFirst", window, "u[2] = 99", "a", "`u[2]`");
    stops("givenWindowLast", window, "u[i + 3] = 99", "a", "`u[4]`");
    stops("givenWindowPassed", window, "fill(u[i + 2])", "a", "`u[3]`");
    stops("givenWindowFilled", window, "u[4 ..] = 0", "a", "`u[4 ..]`");
    stops("givenWindowOverwritten", window, "u[.. 2] = [1, 2, 3]", "a", "`u[.. 2]`");
    stops("givenWindowThrough", window, "b := mut u[1 ..]\nb[i] = 99", "a", "`b[1]`");
    stops("givenWindowByMut", "live(u, 2, 4)", "u[3] = 99", "a", "`u[3]`");
    stops("givenWindowOfTwo", "oneOf(u, v, i == 1)", "u[2] = 99", "a", "`u[2]`");
    stops("givenWindowOfOther", "oneOf(u, v, i == 0)", "v[1] = 99", "a", "`v[1]`");
    stops("givenWindowOfWindow", "between(u[1 ..], 1, 3)", "u[4] = 99", "a", "`u[4]`");
    stops("givenWindowTwice", "between(between(u, 1, 5), 1, 3)", "u[2] = 99", "a", "`u[2]`");
    stops("givenWindowsWindow", "between(u, 1, 5)[1 .. 3]", "u[4] = 99", "a", "`u[4]`");
    stops("givenWindowInList", "partOfCrew(ships, i)", "ships[j].crew[0] = 99", "a", "`ships[j].crew[0]`");
    stops("givenWindowStruct", "shipsFrom(ships, i)", "ships[j].fuel = 99", "a[0].fuel", "`ships[j].fuel`");
    stops("givenWindowElement", "shipsFrom(ships, i)[k]", "ships[j].fuel = 99", "a.fuel", "its `fuel`");
    stopsAtChange("givenWindowPicked",
                  pickers + windowGivers + "a := pick(shipsFrom(ships, i), k)\nships[j].fuel = 99\nprint(a.fuel)\n",
                  "`pick(shipsFrom(ships, i), k)` gave back a part of `shipsFrom(ships, i)`, and `a` still looks at " +
                      std::string("it, so its `fuel`"));
    // `b[0]` is `ships[1]`: its number in the list would be the wrong one in the window.
    stopsAtChange("givenFromWindow", pickers + "b := ships[i ..]\na := pick(b, k)\nships[j].fuel = 99\nprint(a.fuel)\n",
                  "`pick(b, k)` gave back a part of `b`, and `a` still looks at it, so its `fuel`");
    stopsAtChange("givenWindowOnSide",
                  windowGivers + "a := if i == 0 then u[.. 1] else between(u, 2, 4)\nu[4] = 99\nprint(a)\n",
                  "`a` still looks at `between(u, 2, 4)`, so `u[4]`");
    stopsAtChange("givenWindowLooped",
                  windowGivers + "for a in shipsFrom(ships, i) do\n    ships[j].fuel = 99\n    print(a.fuel)\n",
                  "`a` still looks into `shipsFrom(ships, i)`, so its `fuel`");
}

// Beside the window at every start and end, empty ones too; another list than the one it lies in; a copy; another
// element of it than the one named. A position outside the list is told as that.
TEST(aPlainNameForAWindowAFunctionGaveBackRunsOn) {
    const std::string source = R"(Ship := struct
    fuel: i64
    crew: List[i64]
)" + windowGivers + R"(front(u: List[i64]) := u[0 .. 1]
frontAgain(u: List[i64]) := front(u)
same(u: List[i64]) := u
w := [0, 0, 0, 0, 0]
seen := 0
for low in 0 .. 5 do
    for high in low - 1 .. 4 do
        part := between(w, low, high)
        for i in 0 .. 4 do
            if i < low or i > high then w[i] += 1
        for x in part do seen += x
        for i in 0 .. 4 do w[i] = 0
        if high < 4 then
            rest := between(w, high + 1, 4)
            w[low .. high] = 7
            for x in rest do seen += x
        w[0 ..] = 0
print(seen)
part := front(u)
u[2] = 9
print(part)
again := frontAgain(u)
u[2] = 8
print(again)
whole := same(u[0 .. 1])
u[2] = 7
print(whole, u)
one := oneOf(u, v, false)
u[1] = 6
print(one)
own := between(v, 0, 1).copy()
v[0] = 5
print(own, v)
ships := [Ship(1, [1]), Ship(2, [2]), Ship(3, [3])]
second := shipsFrom(ships, 1)[0]
ships[0].fuel = 9
ships[2].fuel = 9
print(second.fuel)
)";
    const ProgramRun run = buildAndRun("givenWindow", source);
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output,
                "0\n[10, 11]\n[10, 11]\n[10, 11] [10, 11, 7, 13, 14, 15]\n[21, 22]\n[20, 21] [5, 21, 22]\n2\n");
    const auto isOutside = [](const std::string& name, const std::string& change, const std::string& said) {
        const std::string lines = std::format("a := between(u, 1, 2)\n{} = 5\nprint(a)\n", change);
        const ProgramRun stopped = buildAndRun(name, fleet + windowGivers + lines);
        CHECK_EQUAL(stopped.exitCode, runtimeErrorExitCode);
        CHECK(stopped.errors.contains(said));
        CHECK(!stopped.errors.contains("still looks"));
    };
    isOutside("givenWindowOutside", "u[i + 8]", "index 9 is out of range for a list of length 6");
    isOutside("givenWindowOutsideWindow", "b := mut u[3 .. 4]\nb[k - 1]",
              "index -1 is out of range for a list of length 2");
}
