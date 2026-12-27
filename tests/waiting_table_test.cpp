#include "test.h"

#include "build_helpers.h"
#include "case_text.h"
#include "table_cases.h"

#include <algorithm>
#include <format>
#include <sstream>
#include <string>
#include <vector>

/*
 * A list waiting for its type, reached in every way and used in every way, then given a decimal elsewhere
 * (docs/architecture/waiting-table.md). Whether it still takes the decimal comes from the rules in
 * docs/design/lists.md, never from the compiler; what it then prints, from the same lines with its type written.
 */
namespace {

enum class Kind { list, slice, empty, tuple };

// In the code of a place or a use, `@` is what is reached, `#` its case's number, so that names differ.
struct Place {
    std::string code;
    Kind kind;
    std::string start;
    // The type it has once it holds decimals.
    std::string type;
    // The decimal given to the same list, never where a use has written.
    std::string later;
    // The rules don't say whether it waits at all.
    bool isUndecided = false;
};

const std::string grid = "[[0, 0], [0, 0]]";
const std::string gridType = "List[List[f64]]";

const std::vector<Place> places = {
    {.code = "v#", .kind = Kind::list, .start = "[0, 0]", .type = "List[f64]", .later = "v#[0] = 2.5"},
    {.code = "v#[0]", .kind = Kind::list, .start = grid, .type = gridType, .later = "v#[1][0] = 2.5"},
    {.code = "v#[i]", .kind = Kind::list, .start = grid, .type = gridType, .later = "v#[1][0] = 2.5"},
    {.code = "v#[0][0]",
     .kind = Kind::list,
     .start = "[[[0, 0]], [[0, 0]]]",
     .type = "List[List[List[f64]]]",
     .later = "v#[1][0][0] = 2.5"},
    {.code = "v#[0][1]",
     .kind = Kind::list,
     .start = "[(7, [0, 0]), (7, [0, 0])]",
     .type = "List[(i64, List[f64])]",
     .later = "v#[1][1][0] = 2.5"},
    {.code = "v#[0 ..][0]", .kind = Kind::list, .start = grid, .type = gridType, .later = "v#[1][0] = 2.5"},
    {.code = "v#[0 .. 1]", .kind = Kind::slice, .start = "[0, 0, 0]", .type = "List[f64]", .later = "v#[2] = 2.5"},
    {.code = "v#[0 ..][0 .. 1]",
     .kind = Kind::slice,
     .start = "[0, 0, 0]",
     .type = "List[f64]",
     .later = "v#[2] = 2.5"},
    {.code = "v#[0][0 ..]", .kind = Kind::slice, .start = grid, .type = gridType, .later = "v#[1][0] = 2.5"},
    {.code = "v#", .kind = Kind::empty, .start = "[]", .type = "List[f64]", .later = "v#.append(2.5)"},
    {.code = "v#[0]", .kind = Kind::empty, .start = "[[], []]", .type = gridType, .later = "v#[1].append(2.5)"},
    {.code = "v#[0]",
     .kind = Kind::tuple,
     .start = "[(0, 0), (0, 0)]",
     .type = "List[(i64, f64)]",
     .later = "v#[1][1] = 2.5"},
    {.code = "v#[0]",
     .kind = Kind::list,
     .start = "([0, 0], 7)",
     .type = "(List[f64], i64)",
     .later = "v#[0][0] = 2.5",
     .isUndecided = true},
};

// What the rules say of the list after a use: it waits on, so it takes the decimal; it has settled as whole numbers;
// or they don't say, so only a wrong number is a mistake.
enum class Says { waits, settles, nothing };

struct Use {
    std::string code;
    Says says;
    std::vector<Kind> on;
    // `y := v` on a whole variable moves it, so no line after it can use it.
    bool isNaming = false;
};

const std::vector<Kind> anywhere = {Kind::list, Kind::slice, Kind::empty, Kind::tuple};
const std::vector<Kind> numbers = {Kind::list, Kind::slice, Kind::tuple};
const std::vector<Kind> lists = {Kind::list, Kind::slice, Kind::empty};
const std::vector<Kind> filled = {Kind::list, Kind::slice};
const std::vector<Kind> growing = {Kind::list, Kind::empty};
const std::vector<Kind> tuples = {Kind::tuple};

const std::vector<Use> uses = {
    {.code = "", .says = Says::waits, .on = anywhere},
    // "So does asking a row its length, or printing it, at any depth."
    {.code = "print(@.len())", .says = Says::waits, .on = lists},
    {.code = "print(@)", .says = Says::waits, .on = lists},
    {.code = "print(@)", .says = Says::nothing, .on = tuples},
    // "Changing a number inside one leaves the list waiting too", "one rule at every depth".
    {.code = "@[1] = 3", .says = Says::waits, .on = numbers},
    {.code = "@[1] = 1.5", .says = Says::waits, .on = numbers},
    {.code = "@[0 .. 1] = 3", .says = Says::waits, .on = filled},
    {.code = "@ = [3, 4]", .says = Says::waits, .on = lists},
    {.code = "@ = [1.5, 4]", .says = Says::waits, .on = lists},
    {.code = "@ = (3, 4)", .says = Says::waits, .on = tuples},
    // "A written number waits."
    {.code = "@.append(3)", .says = Says::waits, .on = growing},
    {.code = "@.append(1.5)", .says = Says::waits, .on = growing},
    // "A use that needs no type works before it is known."
    {.code = "@.reserve(9)", .says = Says::waits, .on = growing},
    {.code = "@.clear()\n@.append(1)", .says = Says::waits, .on = growing},
    {.code = "@.shrinkToFit()", .says = Says::waits, .on = growing},
    // "A read settles it too"; "A typed `n`, an `i64`, settles it at once".
    {.code = "y# := @[1]\nprint(y#)", .says = Says::settles, .on = numbers},
    {.code = "print(@[1])", .says = Says::settles, .on = numbers},
    {.code = "print(@.remove(1))", .says = Says::settles, .on = {Kind::list}},
    {.code = "@[1] = n", .says = Says::settles, .on = numbers},
    // "A row given a name, `row := grid[0]` or `for row in grid`, still settles it."
    {.code = "y# := @\nprint(y#)", .says = Says::settles, .on = lists, .isNaming = true},
    {.code = "for x in @ do print(x)", .says = Says::settles, .on = lists},
    // The rules don't say.
    {.code = "@[1] += 3", .says = Says::nothing, .on = numbers},
    {.code = "@[0], @[1] = @[1], @[0]", .says = Says::nothing, .on = filled},
    {.code = "y# := mut @\ny#[1] = 3", .says = Says::nothing, .on = filled, .isNaming = true},
    {.code = "y# := mut @[1]\ny# = 3", .says = Says::nothing, .on = numbers},
    {.code = "for x in mut @ do x = 3", .says = Says::nothing, .on = filled},
    {.code = "print(@ == [0, 0])", .says = Says::nothing, .on = filled},
};

// Where the rules say the list waits and it doesn't yet, each on ROADMAP.md, in phase 5, the bugs. One that waits
// at last fails the table until it is taken out here.
struct Gap {
    // A part of the place's code; empty for every place.
    std::string place;
    std::vector<std::string> uses;
};

const std::vector<std::string> changes = {"@[1] = 3",       "@[1] = 1.5",    "@ = [3, 4]",   "@ = [1.5, 4]",
                                          "@.append(3)",    "@.append(1.5)", "@.reserve(9)", "@.clear()\n@.append(1)",
                                          "@.shrinkToFit()"};

const std::vector<Gap> gaps = {
    {.place = "..", .uses = changes},
    {.place = "", .uses = {"@[0 .. 1] = 3"}},
    {.place = "[0 ..][0", .uses = {"print(@.len())", "print(@)"}},
};

bool isGap(const Place& place, const Use& use) {
    return std::ranges::any_of(gaps, [&](const Gap& gap) {
        return place.code.contains(gap.place) && std::ranges::contains(gap.uses, use.code);
    });
}

struct Row {
    // What the case prints with its type written.
    std::string twin;
    std::string code;
    Says says;
};

// Every use of every place it can be made of.
std::vector<Row> everyRow() {
    std::vector<Row> rows;
    for (const Place& place : places) {
        for (const Use& use : uses) {
            if (!std::ranges::contains(use.on, place.kind) || (use.isNaming && place.code == "v#")) {
                continue;
            }
            const std::string used = use.code.empty() ? "" : replaced(use.code, '@', place.code) + "\n";
            const std::string lines = std::format("{}\n{}{}\nprint(v#)\n", place.start, used, place.later);
            const std::string number = std::to_string(rows.size());
            const Says says = place.isUndecided && use.says == Says::waits   ? Says::nothing
                              : use.says == Says::waits && isGap(place, use) ? Says::settles
                                                                             : use.says;
            rows.push_back({.twin = replaced(std::format("v#: {} = {}", place.type, lines), '#', number),
                            .code = replaced("v# := " + lines, '#', number),
                            .says = says});
        }
    }
    return rows;
}

const std::string setup = "i := 0\nn := 3\n";

// What each case prints with its type written, all in one program, a mark before each.
std::vector<std::string> twinAnswers(const std::vector<Row>& rows) {
    const std::string mark = "true true";
    std::string program = setup;
    for (const Row& row : rows) {
        program += "print(true, true)\n" + row.twin;
    }
    const ProgramRun run = buildAndRun("waitingTableTwins", program);
    CHECK_EQUAL(run.errors, "");
    std::vector<std::string> answers;
    std::istringstream lines(run.output);
    for (std::string line; std::getline(lines, line);) {
        if (line == mark) {
            answers.emplace_back();
        } else {
            answers.back() += (answers.back().empty() ? "" : "\n") + line;
        }
    }
    return answers;
}

} // namespace

TEST(aWaitingListReachedAndUsedInEveryWayFollowsItsRules) {
    const std::vector<Row> rows = everyRow();
    const std::vector<std::string> answers = twinAnswers(rows);
    REQUIRE_EQUAL(answers.size(), rows.size());
    std::vector<Case> cases;
    for (std::size_t index = 0; index < rows.size(); ++index) {
        cases.push_back({.code = rows[index].code, .answer = answers[index]});
    }
    const auto refused = refusedCases(setup, cases);
    REQUIRE(refused.has_value());
    for (std::size_t index = 0; index < rows.size(); ++index) {
        const bool settles = rows[index].says == Says::settles;
        if (settles || (rows[index].says == Says::nothing && (*refused)[index])) {
            cases[index].answer = std::nullopt;
        }
    }
    checkEveryCase("waitingTable", setup, cases);
}
