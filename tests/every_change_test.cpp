#include "test.h"

#include "build_helpers.h"
#include "every_change_table.h"

#include <array>
#include <format>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

/*
 * A struct with a `check` changed in every way there is, wherever it lies (docs/architecture/every-change.md): after
 * each change, its check and that of the struct around it must have seen it as it is now. A check that fails ends its
 * program, so these print what they see instead, and one program tries hundreds of changes.
 */
namespace {

// A made ball's numbers, as `told` prints them.
const std::string unchanged = "0 [0, 0]";

// In the code of a place or a change, `@` is the ball, and `#` its case's number, so that names differ in the script.
struct Place {
    std::string code;
    // The line naming it before, or a loop's, the change then its body.
    std::string before = "";
    bool inBox = false;

    bool isGivenBack() const {
        return (before + code).contains("(w#");
    }
};

const std::vector<Place> places = {
    {.code = "w#.ball"},
    {.code = "w#.box.ball", .inBox = true},
    {.code = "w#.balls[1]"},
    {.code = "w#.balls[i]"},
    {.code = "w#.boxes[i].ball", .inBox = true},
    {.code = "w#.rows[1][i]"},
    {.code = "w#.pair[0]"},
    {.code = "ballIn(w#.balls, i)"},
    {.code = "ballOf(w#, i)", .inBox = true},
    {.code = "ballAgain(w#, i)", .inBox = true},
    {.code = "boxIn(w#.boxes, i).ball", .inBox = true},
    {.code = "either(w#, i)", .inBox = true},
    {.code = "b#", .before = "b# := mut ballOf(w#, i)", .inBox = true},
    {.code = "b#.ball", .before = "b# := mut boxIn(w#.boxes, i)", .inBox = true},
    {.code = "b#", .before = "b# := if i == 0 then mut ballIn(w#.balls, 0) else mut ballOf(w#, i)", .inBox = true},
    {.code = "b#", .before = "b# := mut w#.box.ball", .inBox = true},
    {.code = "b#", .before = "b# := mut w#.boxes[i].ball", .inBox = true},
    {.code = "b#.ball", .before = "b# := mut w#.boxes[i]", .inBox = true},
    {.code = "b#[i]", .before = "b# := mut w#.rows[1]"},
    {.code = "b#", .before = "b# := if i == 1 then mut w#.box.ball else mut w#.balls[0]", .inBox = true},
    {.code = "b#", .before = "b# := if i == 0 then mut w#.ball else mut w#.boxes[i].ball", .inBox = true},
    {.code = "b#", .before = "b# := if i == 0 then mut w#.ball else mut w#.pair[0]"},
    {.code = "b#", .before = "for b# in mut w#.balls do"},
    {.code = "b#.ball", .before = "for b# in mut w#.boxes do", .inBox = true},
};

struct Case {
    Place place;
    std::string change;

    // A call naming its list twice on a line is refused, as the first may change the list's size before the second.
    bool isRefused() const {
        return place.code.contains('(') && change.find('@') != change.rfind('@');
    }

    bool isLoop() const {
        return place.before.starts_with("for ");
    }

    // The change, then the ball as it is now.
    std::string code(int number) const {
        const std::string change = this->change + "\nprint(3, @.id, @.n, @.points)\n";
        const std::string before = place.before.empty() ? "" : place.before + "\n";
        return replaced(replaced(before + (isLoop() ? indented(change) : change), '@', place.code), '#',
                        std::to_string(number));
    }
};

// Who changes it: the script's own lines, or a function given the world by another.
enum class Who { script, function };

std::string program(const std::vector<Case>& cases, Who who) {
    std::string functions = declarations;
    std::string script = "i := 1\nk := 0\nr := 0\nother := [0]\n";
    for (int number = 0; number < static_cast<int>(cases.size()); ++number) {
        const std::string code = cases[static_cast<std::size_t>(number)].code(number);
        std::string run = std::format("r = {}\nk = 7\nother = [8, 9]\n{}", 100 + number, code);
        if (who == Who::function) {
            functions += replaced("change#(mut w#: World, r: i64) :=\n    i, k, other := 1, 7, [8, 9]\n" +
                                      indented(code) + "handed#(mut w: World, r: i64) := change#(w, r)\n",
                                  '#', std::to_string(number));
            run = std::format("handed{0}(w{0}, {1})\n", number, 100 + number);
        }
        // Making a world runs its checks too: only what stands between a case's two marks is its own.
        script += std::format("w{0} := world()\nprint(0, {0})\n{1}print(0, -1)\n", number, run);
    }
    return functions + script;
}

// What a case's lines show, by the ball's id: what its own check and the one around it saw last, and how it is.
struct Shown {
    std::array<std::map<int, std::string>, 4> last;
};

std::vector<Shown> shownBy(const std::string& output, std::size_t cases) {
    std::vector<Shown> shown(cases);
    std::istringstream lines(output);
    int current = -1;
    for (std::string line; std::getline(lines, line);) {
        std::istringstream words(line);
        std::size_t kind = 0;
        int id = 0;
        words >> kind >> id;
        if (kind == 0) {
            current = id;
            continue;
        }
        std::string state;
        std::getline(words >> std::ws, state);
        if (current >= 0) {
            shown[static_cast<std::size_t>(current)].last.at(kind)[id] = state;
        }
    }
    return shown;
}

// How it is reached, a program each, as all in one take too long: written out, by a name, by one an `if`
// picked or a loop gives, or given back by a function.
enum class Reached { written, named, inTurn, givenBack };

Reached reachedHow(const Place& place) {
    if (place.isGivenBack()) {
        return Reached::givenBack;
    }
    if (place.before.empty()) {
        return Reached::written;
    }
    return place.before.contains(" if ") || place.before.starts_with("for ") ? Reached::inTurn : Reached::named;
}

void checkEveryChange(const std::string& name, Who who, Reached reached) {
    std::vector<Case> cases;
    for (const Place& place : places) {
        if (reachedHow(place) != reached) {
            continue;
        }
        for (const std::string& change : changes) {
            cases.push_back({.place = place, .change = change});
        }
        for (const std::string& change : exchanges) {
            if (!cases.back().isLoop()) {
                cases.push_back({.place = place, .change = change});
            }
        }
        std::erase_if(cases, [](const Case& one) { return one.isRefused(); });
    }
    const ProgramRun run = buildAndRun(name, program(cases, who));
    CHECK_EQUAL(run.errors, "");
    const std::vector<Shown> shown = shownBy(run.output, cases.size());
    std::string wrong;
    for (std::size_t number = 0; number < cases.size(); ++number) {
        const auto& [none, byBall, byBox, now] = shown[number].last;
        const auto tell = [&](const std::string& what) {
            wrong += std::format("{}:\n{}", what, cases[number].code(static_cast<int>(number)));
        };
        if (now.empty()) {
            tell("never reached");
        }
        for (const auto& [ball, state] : now) {
            if (state == unchanged) {
                tell("changed nothing");
            }
            if (!byBall.contains(ball) || byBall.at(ball) != state) {
                tell("the ball's check didn't see it");
            }
            if (cases[number].place.inBox && (!byBox.contains(ball) || byBox.at(ball) != state)) {
                tell("the box's check didn't see it");
            }
        }
    }
    CHECK_EQUAL(wrong, "");
}

} // namespace

TEST(everyChangeInTheScriptIsChecked) {
    checkEveryChange("everyChangeScript", Who::script, Reached::written);
}

TEST(everyChangeInTheScriptByANameIsChecked) {
    checkEveryChange("everyChangeScriptNamed", Who::script, Reached::named);
}

TEST(everyChangeInAFunctionIsChecked) {
    checkEveryChange("everyChangeFunction", Who::function, Reached::written);
}

TEST(everyChangeInAFunctionByANameIsChecked) {
    checkEveryChange("everyChangeFunctionNamed", Who::function, Reached::named);
}

TEST(everyChangeInTheScriptToWhatAFunctionGaveBackIsChecked) {
    checkEveryChange("everyChangeScriptGiven", Who::script, Reached::givenBack);
}

TEST(everyChangeInAFunctionToWhatAFunctionGaveBackIsChecked) {
    checkEveryChange("everyChangeFunctionGiven", Who::function, Reached::givenBack);
}

TEST(everyChangeInTheScriptToAPickOrInALoopIsChecked) {
    checkEveryChange("everyChangeScriptInTurn", Who::script, Reached::inTurn);
}

TEST(everyChangeInAFunctionToAPickOrInALoopIsChecked) {
    checkEveryChange("everyChangeFunctionInTurn", Who::function, Reached::inTurn);
}
