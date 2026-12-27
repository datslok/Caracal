#include "test.h"

#include "table_cases.h"

#include <algorithm>
#include <array>
#include <format>
#include <map>
#include <optional>
#include <string>
#include <vector>

/*
 * Every two uses of a list on one line (docs/architecture/every-use.md): each pair of places, a variable, a field, an
 * element, a window, a look at one or a part of a value with no name, used in every kind of line, is either refused
 * with a message or gives the right answer.
 * What is right comes from the rules below, written from docs/design/parameters.md, memory.md and intervals.md, not
 * from the compiler.
 */
namespace {

// What a line does with a place: reads it, takes it over, or changes it. A change appends, but a window's writes in
// place, `a[0] += 1.0`, as it can't grow (the user's choice A, Dec 18 2026); `write` names those functions only.
enum class Use { look, keep, change, write };
const std::array<Use, 3> everyUse = {Use::look, Use::keep, Use::change};

// The types: a struct of two lists, a list, a list of lists, and a number, an element of a list.
enum class Sort { ship, list, grid, number };
const std::array<Sort, 4> everySort = {Sort::ship, Sort::list, Sort::grid, Sort::number};

struct Place {
    std::string code;
    Sort sort;
    // Where it lies: the variable, then the field or the element.
    std::vector<std::string> path;
    // The line naming it before, for a look.
    std::string named = "";
    // A variable or its field can be moved out; an element or a look can't (memory.md).
    bool mayMove = true;
    // A look changes what it looks at only if it says `mut` (memory.md).
    bool mayChange = true;
    bool isLook = false;
    // The size of a part of a value with no name, made anew each time it is written.
    std::optional<int> madeSize = std::nullopt;
    // A window's first and last positions: it never changes size (intervals.md).
    std::optional<std::pair<int, int>> window = std::nullopt;
    // Only the run tells it from another part of its list: its position is a variable, `grid[i]` (parameters.md), or
    // it is a named window, whose ends the line doesn't show (intervals.md); `path` holds the position it has.
    bool toldByRun = false;
};

// Named before any other look: its call may change `other`'s size by its first line (parameters.md).
const std::string tailNamed = "tail := mut tailOf(other)";

const std::vector<Place> places = {
    {.code = "ship", .sort = Sort::ship, .path = {"ship"}},
    {.code = "ship.points", .sort = Sort::list, .path = {"ship", "points"}},
    {.code = "ship.extra", .sort = Sort::list, .path = {"ship", "extra"}},
    {.code = "seen",
     .sort = Sort::list,
     .path = {"ship", "points"},
     .named = "seen := ship.points",
     .mayMove = false,
     .mayChange = false,
     .isLook = true},
    {.code = "other", .sort = Sort::list, .path = {"other"}},
    {.code = "grid", .sort = Sort::grid, .path = {"grid"}},
    {.code = "grid[0]", .sort = Sort::list, .path = {"grid", "0"}, .mayMove = false},
    {.code = "grid[1]", .sort = Sort::list, .path = {"grid", "1"}, .mayMove = false},
    {.code = "row",
     .sort = Sort::list,
     .path = {"grid", "0"},
     .named = "row := grid[0]",
     .mayMove = false,
     .mayChange = false,
     .isLook = true},
    {.code = "open",
     .sort = Sort::list,
     .path = {"grid", "0"},
     .named = "open := mut grid[0]",
     .mayMove = false,
     .isLook = true},
    {.code = "madeShip().points",
     .sort = Sort::list,
     .path = {"madeShip()", "points"},
     .mayChange = false,
     .madeSize = 6},
    {.code = "made()[0]",
     .sort = Sort::list,
     .path = {"made()", "0"},
     .mayMove = false,
     .mayChange = false,
     .madeSize = 7},
    // Windows: each part of its list, so never moved, and changed by writing in place (`calledFor`).
    {.code = "other[0 .. 1]",
     .sort = Sort::list,
     .path = {"other", "0 .. 1"},
     .mayMove = false,
     .window = std::pair{0, 1}},
    {.code = "grid[0][3 .. 4]",
     .sort = Sort::list,
     .path = {"grid", "0", "3 .. 4"},
     .mayMove = false,
     .window = std::pair{3, 4}},
    {.code = "part",
     .sort = Sort::list,
     .path = {"other", "2 .."},
     .named = "part := mut other[2 ..]",
     .mayMove = false,
     .isLook = true,
     .window = std::pair{2, 2},
     .toldByRun = true},
    // A window a function gave back (returned-lists.md) is one as any other.
    {.code = "tail",
     .sort = Sort::list,
     .path = {"other", "2 .."},
     .named = tailNamed,
     .mayMove = false,
     .isLook = true,
     .window = std::pair{2, 2},
     .toldByRun = true},
    // Elements read by position (the user's fix at 6, Dec 18 2026): a row and a number at a variable position, a
    // window of rows, and a number at a written position. A number is copied when kept, so it may move.
    {.code = "grid[i]",
     .sort = Sort::list,
     .path = {"grid", "1"},
     .named = "i := 1",
     .mayMove = false,
     .toldByRun = true},
    {.code = "grid[0 .. 1]",
     .sort = Sort::grid,
     .path = {"grid", "0 .. 1"},
     .mayMove = false,
     .window = std::pair{0, 1}},
    {.code = "other[1]", .sort = Sort::number, .path = {"other", "1"}},
    {.code = "other[j]", .sort = Sort::number, .path = {"other", "2"}, .named = "j := 2", .toldByRun = true},
};

// The position a step of a path names, or the window it is: `1`, `0 .. 1`, `2 ..` to the end.
std::pair<int, int> stepRange(const std::string& step) {
    const std::size_t dots = step.find(" ..");
    if (dots == std::string::npos) {
        const int position = std::stoi(step);
        return {position, position};
    }
    const std::string last = step.substr(dots + 3);
    return {std::stoi(step.substr(0, dots)), last.empty() ? 1000 : std::stoi(last)};
}

bool isPosition(const std::string& step) {
    return !step.empty() && std::isdigit(static_cast<unsigned char>(step.front()));
}

// Two steps of paths meet when they name the same field, or positions or windows sharing a position (intervals.md).
bool stepsMeet(const std::string& a, const std::string& b) {
    if (!isPosition(a) || !isPosition(b)) {
        return a == b;
    }
    const auto [aFirst, aLast] = stepRange(a);
    const auto [bFirst, bLast] = stepRange(b);
    return aFirst <= bLast && bFirst <= aLast;
}

// Two places overlap when one holds the other, or each step down their paths meets: `other[1]` lies in `other[0 .. 1]`.
bool overlap(const Place& a, const Place& b) {
    // A part of a value with no name is made anew each time it is written.
    if (a.madeSize || b.madeSize) {
        return false;
    }
    const std::size_t common = std::min(a.path.size(), b.path.size());
    for (std::size_t step = 0; step < common; ++step) {
        if (!stepsMeet(a.path[step], b.path[step])) {
            return false;
        }
    }
    return true;
}

// Whether two places meet at a position only the run knows, `grid[i]` beside `grid[0 .. 1]`: such a case stops while
// running, and one stop ends the file, so it is left out (the user's choice B, Dec 18 2026; every-use.md). A place
// holding the whole list, `grid` beside `grid[i]`, the compiler sees.
bool meetOnlyByRun(const Place& a, const Place& b) {
    return (a.toldByRun || b.toldByRun) && std::min(a.path.size(), b.path.size()) > 1 && overlap(a, b);
}

// The path of the list a change of `place` grows: a ship's points, a grid itself, or the list.
std::vector<std::string> grownBy(const Place& place) {
    if (place.sort == Sort::ship) {
        return {place.path.front(), "points"};
    }
    return place.path;
}

// A named look stops being usable when the list it lies in grows: `row` in `grid`, `part` in `other` (memory.md). A
// look at the grown list itself, `seen` at `ship.points`, still is. A window changed can't grow (intervals.md), but by
// its first line, one of rows may grow each row in it (parameters.md): `grid[0][3 .. 4]` beside `grid[0 .. 1]`.
bool liesInGrown(const Place& place, const Place& changed) {
    if (changed.window) {
        return changed.sort == Sort::grid && place.path.size() > changed.path.size() &&
               place.path.front() == changed.path.front() && stepsMeet(place.path[1], changed.path[1]);
    }
    const std::vector<std::string> grown = grownBy(changed);
    return grown.size() < place.path.size() && std::equal(grown.begin(), grown.end(), place.path.begin());
}

bool brokenBy(const Place& look, const Place& changed) {
    return look.isLook && liesInGrown(look, changed);
}

bool allowed(const Place& place, Use use) {
    return use == Use::look || (use == Use::keep ? place.mayMove : place.mayChange);
}

// The variables' sizes, each list's different, so a wrong one shows.
struct Sizes {
    int points = 2;
    int extra = 4;
    // `other`'s numbers, each as `floor` gives it: `[1.5, 2.5, 3.5]`.
    std::vector<int> others = {1, 2, 3};
    std::vector<int> rows = {5, 1};

    int of(const Place& place) const {
        if (place.madeSize) {
            return *place.madeSize;
        }
        if (place.sort == Sort::number) {
            return others[std::stoi(place.path.back())];
        }
        if (place.window) {
            const int length = place.window->second - place.window->first + 1;
            return place.sort == Sort::grid ? length * 100 + rows[0] * 10 + rows[1] : length;
        }
        switch (place.sort) {
        case Sort::ship:
            return points * 10 + extra;
        case Sort::grid:
            return static_cast<int>(rows.size()) * 100 + rows[0] * 10 + rows[1];
        case Sort::list:
        case Sort::number:
            break;
        }
        if (place.path.front() == "other") {
            return static_cast<int>(others.size());
        }
        return place.path.back() == "points"  ? points
               : place.path.back() == "extra" ? extra
                                              : rows[std::stoi(place.path.back())];
    }

    // Every change adds one: to a number, a ship's points, a list, or a row to a grid. A window's adds 1.0 to its first
    // number in place, which shows only in `other`'s, as the rows' numbers aren't followed.
    void change(const Place& place) {
        if (place.window) {
            if (place.path.size() == 2 && place.path.front() == "other") {
                ++others[place.window->first];
            }
        } else if (place.sort == Sort::number) {
            ++others[std::stoi(place.path.back())];
        } else if (place.sort == Sort::grid) {
            rows.push_back(1);
        } else if (place.sort == Sort::ship || place.path.back() == "points") {
            ++points;
        } else if (place.path.back() == "extra") {
            ++extra;
        } else if (place.path.front() == "other") {
            others.push_back(0);
        } else {
            ++rows[std::stoi(place.path.back())];
        }
    }

    // `list.remove(last)`: the last number, as `floor` gives it; each list's are 1.5, 2.5 and on, but the second row's.
    int removeLast(const Place& place) {
        if (place.path.front() == "other") {
            const int taken = others.back();
            others.pop_back();
            return taken;
        }
        int& length = place.path.back() == "points"  ? points
                      : place.path.back() == "extra" ? extra
                                                     : rows[std::stoi(place.path.back())];
        const bool isSecondRow = place.path.front() == "grid" && place.path.back() == "1";
        return isSecondRow ? 5 + length-- : length--;
    }

    // `place = newValue(sort, length)`: a number `length.5`, a list of that length, a ship of that many points and one
    // extra, a grid of two rows, the first that long.
    void replace(const Place& place, int length) {
        if (place.window && place.sort == Sort::list) {
            // The rows' numbers aren't followed.
            for (int at = place.window->first; place.path.front() == "other" && at <= place.window->second; ++at) {
                others[at] = 0;
            }
        } else if (place.sort == Sort::number) {
            others[std::stoi(place.path.back())] = length;
        } else if (place.sort == Sort::ship) {
            points = length;
            extra = 1;
        } else if (place.sort == Sort::grid) {
            rows = {length, 1};
        } else if (place.path.front() == "other") {
            others.assign(length, 0);
        } else if (place.path.back() == "points") {
            points = length;
        } else if (place.path.back() == "extra") {
            extra = length;
        } else {
            rows[std::stoi(place.path.back())] = length;
        }
    }
};

// How long a list given to the place is: a window of numbers takes as many as it holds (intervals.md).
int newLength(const Place& place, int otherwise) {
    return place.window && place.sort == Sort::list ? place.window->second - place.window->first + 1 : otherwise;
}

// Whether a window in a row may lie in the row replaced, `grid[0][3 .. 4]` beside `grid[i]`: only the run knows, and it
// would be written into a freed list.
bool mayLieInReplacedRow(const Place& window, const Place& row) {
    return window.window && window.path.size() == 3 && row.toldByRun && row.sort == Sort::list && !row.window &&
           row.path.front() == window.path.front();
}

// A new value for a place of this sort, as `replace` sees it.
std::string newValue(Sort sort, int length) {
    if (sort == Sort::number) {
        return std::format("{}.5", length);
    }
    std::string list = "[";
    for (int element = 0; element < length; ++element) {
        list += element == 0 ? "0.5" : ", 0.5";
    }
    list += "]";
    return sort == Sort::ship   ? std::format("Ship({}, [0.5])", list)
           : sort == Sort::grid ? std::format("[{}, [0.5]]", list)
                                : list;
}

std::string typeName(Sort sort) {
    return sort == Sort::ship   ? "Ship"
           : sort == Sort::list ? "List[f64]"
           : sort == Sort::grid ? "List[List[f64]]"
                                : "f64";
}

std::string shortName(Sort sort) {
    return sort == Sort::ship ? "Ship" : sort == Sort::list ? "List" : sort == Sort::grid ? "Grid" : "Num";
}

std::string sizeCode(Sort sort, const std::string& code) {
    return std::format("size{}({})", shortName(sort), code);
}

std::string useName(Use use) {
    return use == Use::look ? "Look" : use == Use::keep ? "Keep" : use == Use::change ? "Change" : "Write";
}

// The function a line calls for a place: a window changed is written in place.
Use calledFor(const Place& place, Use use) {
    return use == Use::change && place.window ? Use::write : use;
}

// The functions a sort has: writes only for lists and grids, the sorts of windows, so their cost grows with those.
std::vector<Use> usesOf(Sort sort) {
    std::vector<Use> uses(everyUse.begin(), everyUse.end());
    if (sort == Sort::list || sort == Sort::grid) {
        uses.push_back(Use::write);
    }
    return uses;
}

std::string parameter(Use use, const std::string& name, Sort sort) {
    const std::string word = use == Use::look ? "" : use == Use::keep ? "keep " : "mut ";
    return std::format("{}{}: {}{}", word, name, use == Use::write ? "slice " : "", typeName(sort));
}

// The line changing a parameter, one per parameter that is `mut`.
std::string changeCode(Use use, const std::string& name, Sort sort) {
    if (use == Use::write) {
        return std::format("    {}[0]{} += 1.0\n", name, sort == Sort::grid ? "[0]" : "");
    }
    if (use != Use::change) {
        return "";
    }
    if (sort == Sort::number) {
        return std::format("    {} += 1.0\n", name);
    }
    return std::format("    {}{}.append({})\n", name, sort == Sort::ship ? ".points" : "",
                       sort == Sort::grid ? "[0.5]" : "0.5");
}

// `takeLookKeepShipList`, a function of two parameters, or an interface's or a struct's method of that name.
std::string twoName(Use first, Use second, Sort a, Sort b) {
    return std::format("take{}{}{}{}", useName(first), useName(second), shortName(a), shortName(b));
}

// The function of two a line calls for these places, a window changed written in place.
std::string calledName(const Place& a, Use first, const Place& b, Use second) {
    return twoName(calledFor(a, first), calledFor(b, second), a.sort, b.sort);
}

std::string twoBody(Use first, Use second, Sort a, Sort b) {
    return std::format("{}{}    return {} * 1000 + {}\n", changeCode(first, "a", a), changeCode(second, "b", b),
                       sizeCode(a, "a"), sizeCode(b, "b"));
}

std::string oneName(Use use, Sort sort) {
    return std::format("one{}{}", useName(use), shortName(sort));
}

std::string indented(const std::string& text) {
    std::string moved;
    for (std::size_t start = 0; start < text.size();) {
        const std::size_t end = text.find('\n', start) + 1;
        moved += "    " + text.substr(start, end - start);
        start = end;
    }
    return moved;
}

template <typename Add>
void forEachTwoSorts(Add add) {
    for (const Sort a : everySort) {
        for (const Sort b : everySort) {
            add(a, b);
        }
    }
}

// What a table's cases call: functions of two places, an interface's methods, a ship's, functions of one place,
// functions giving back either of two, or operators by hand.
enum class Calls { two, interface, methods, one, either, operators, nothing };

std::string shipMethods() {
    std::string text;
    for (const Use self : {Use::look, Use::change}) {
        for (const Sort sort : everySort) {
            for (const Use use : usesOf(sort)) {
                text += std::format("    with{}{}{}({}self, {}) -> i64 :=\n", useName(self), useName(use),
                                    shortName(sort), self == Use::change ? "mut " : "", parameter(use, "b", sort));
                text += self == Use::change ? "        self.points.append(0.5)\n" : "";
                text += indented(changeCode(use, "b", sort));
                text += std::format("        return sizeShip(self) * 1000 + {}\n", sizeCode(sort, "b"));
            }
        }
    }
    return text;
}

// `oneKeepList(keep a)`, and `outerKeepList(keep a, n)` for a call inside the line.
std::string functionsOfOne() {
    std::string text;
    for (const Sort a : everySort) {
        for (const Use use : usesOf(a)) {
            const std::string given = parameter(use, "a", a);
            const std::string change = changeCode(use, "a", a);
            text +=
                std::format("{}({}) -> i64 :=\n{}    return {}\n", oneName(use, a), given, change, sizeCode(a, "a"));
            text += std::format("outer{}{}({}, n: i64) -> i64 :=\n{}    return {} * 1000 + n\n", useName(use),
                                shortName(a), given, change, sizeCode(a, "a"));
        }
    }
    return text;
}

// Functions, or an interface of their first lines with a struct keeping what it hands over and one only looking at it.
std::string functionsOfTwo(bool asInterface) {
    std::string functions;
    std::string asked = "Takes := interface\n";
    std::string keeper = "Keeper := struct\n    implements Takes\n    n: i64\n";
    std::string looker = "Looker := struct\n    implements Takes\n    n: i64\n";
    const auto onlyLooks = [](Use use) { return use == Use::keep ? Use::look : use; };
    forEachTwoSorts([&](Sort a, Sort b) {
        for (const Use first : usesOf(a)) {
            for (const Use second : usesOf(b)) {
                const std::string name = twoName(first, second, a, b);
                const std::string body = twoBody(first, second, a, b);
                const std::string given = std::format("{}, {}", parameter(first, "a", a), parameter(second, "b", b));
                const std::string looks =
                    std::format("{}, {}", parameter(onlyLooks(first), "a", a), parameter(onlyLooks(second), "b", b));
                functions += std::format("{}({}) -> i64 :=\n{}", name, given, body);
                asked += std::format("    {}(self, {}) -> i64\n", name, given);
                keeper += std::format("    {}(self, {}) -> i64 :=\n{}", name, given, indented(body));
                looker += std::format("    {}(self, {}) -> i64 :=\n{}", name, looks, indented(body));
            }
        }
    });
    return asInterface ? asked + keeper + looker : functions;
}

// `eitherList(first, a, b)`, giving back a look at `a` or `b`; a number is given back copied.
std::string functionsGivingBack() {
    std::string text;
    for (const Sort sort : everySort) {
        const std::string type = typeName(sort);
        text += std::format("either{}(first: bool, a: {}, b: {}) -> {}{} :=\n", shortName(sort), type, type,
                            sort == Sort::number ? "" : "look ", type);
        text += "    if first then return a\n    return b\n";
    }
    return text;
}

// The ship's operators by hand, each going by the sizes of its sides, `+` also between a ship and any other sort; and
// `shipChangeList(mut a, n)`, a ship of size `n` from a function that changes, keeps or reads `a`, for the other side.
std::string operatorsByHand() {
    std::string text = R"(halves(n: i64) -> List[f64] :=
    xs: List[f64] = []
    for i in 1 .. n do xs.append(0.5)
    return xs
shipOf(n: i64) := Ship(halves(n // 10), halves(n % 10))
(a: Ship) == (b: Ship) := sizeShip(a) == sizeShip(b)
(a: Ship) < (b: Ship) := sizeShip(a) < sizeShip(b)
(a: Ship) - (b: Ship) := shipOf(sizeShip(a) - sizeShip(b))
(a: f64) - (b: Ship) -> f64 := a - sizeShip(b)
)";
    const auto addPlus = [&](Sort a, Sort b) {
        text += std::format("(a: {}) + (b: {}) := {} * 1000 + {}\n", typeName(a), typeName(b), sizeCode(a, "a"),
                            sizeCode(b, "b"));
    };
    for (const Sort sort : everySort) {
        addPlus(sort, Sort::ship);
        if (sort != Sort::ship) {
            addPlus(Sort::ship, sort);
        }
        for (const Use use : usesOf(sort)) {
            text += std::format("ship{}{}({}, n: i64) -> Ship :=\n{}    return shipOf(n)\n", useName(use),
                                shortName(sort), parameter(use, "a", sort), changeCode(use, "a", sort));
        }
    }
    return text;
}

std::string setup(Calls calls) {
    std::string text = "Ship := struct\n    points: List[f64]\n    extra: List[f64]\n";
    text += calls == Calls::methods ? shipMethods() : "";
    text += R"(sizeShip(x: Ship) -> i64 := x.points.len() * 10 + x.extra.len()
sizeList(x: List[f64]) -> i64 := x.len()
sizeGrid(x: List[List[f64]]) -> i64 := x.len() * 100 + x[0].len() * 10 + x[1].len()
sizeNum(x: f64) -> i64 := floor(x)
made() -> List[List[f64]] := [[1.5, 2.5, 3.5, 4.5, 5.5, 6.5, 7.5], [8.5]]
madeShip() -> Ship := Ship([1.5, 2.5, 3.5, 4.5, 5.5, 6.5], [7.5])
tailOf(mut xs: List[f64]) := xs[2 ..]
)";
    switch (calls) {
    case Calls::two:
    case Calls::interface:
        return text + functionsOfTwo(calls == Calls::interface);
    case Calls::one:
        return text + functionsOfOne();
    case Calls::either:
        return text + functionsGivingBack();
    case Calls::operators:
        return text + operatorsByHand();
    case Calls::methods:
        return text;
    case Calls::nothing:
        break;
    }
    forEachTwoSorts([&](Sort a, Sort b) {
        text += std::format("Both{}{} := struct\n    a: {}\n    b: {}\n", shortName(a), shortName(b), typeName(a),
                            typeName(b));
    });
    return text;
}

// The case: a function making the variables, then the line, then giving back `result` beside what the variables hold
// after it, those not moved. `given` is what it takes, and it is called once with each of `calls`.
Case cell(std::size_t id, const Place& a, const Place& b, const std::string& line, const std::string& result,
          std::optional<int> answer, const Sizes& after, const std::vector<std::string>& moved,
          const std::string& given = "", const std::vector<std::string>& calls = {""}) {
    const auto uses = [&](const std::string& variable) {
        return a.path.front() == variable || b.path.front() == variable;
    };
    std::string code = std::format("cell{}({}) :=\n", id, given);
    std::string parts = result;
    std::string shown = answer ? std::to_string(*answer) : "";
    const auto add = [&](const Place& whole, const std::string& value) {
        if (!uses(whole.code)) {
            return;
        }
        code += std::format("    {} := {}\n", whole.code, value);
        if (!std::ranges::contains(moved, whole.code)) {
            parts += ", " + sizeCode(whole.sort, whole.code);
            shown += ", " + std::to_string(after.of(whole));
        }
    };
    add(places[0], "Ship([1.5, 2.5], [1.5, 2.5, 3.5, 4.5])");
    add(places[4], "[1.5, 2.5, 3.5]");
    add(places[5], "[[1.5, 2.5, 3.5, 4.5, 5.5], [6.5]]");
    // A number changed shows in no size, so the caller's own is given back too.
    for (const Place* place : {&a, &b}) {
        if (place->sort == Sort::number && !std::ranges::contains(moved, place->path.front())) {
            parts += ", " + sizeCode(Sort::number, place->code);
            shown += ", " + std::to_string(after.of(*place));
        }
    }
    const auto name = [&](const Place& place) { code += place.named.empty() ? "" : "    " + place.named + "\n"; };
    const bool secondFirst = b.named == tailNamed;
    name(secondFirst ? b : a);
    if (a.code != b.code) {
        name(secondFirst ? a : b);
    }
    code += line.empty() ? "" : "    " + line + "\n";
    // Always a tuple, so each call prints alike.
    code += std::format("    return ({}, 0)\n", parts);
    std::string called;
    std::string printed;
    for (const std::string& call : calls) {
        called += std::format("{}cell{}({})", called.empty() ? "" : ", ", id, call);
        printed += std::format("{}({}, 0)", printed.empty() ? "" : " ", shown);
    }
    code += std::format("print({})\n", called);
    return {.code = code, .answer = answer ? Answer(printed) : std::nullopt};
}

// A number only read or kept is copied first, so it meets anything (parameters.md, memory.md).
bool copied(const Place& place, Use use) {
    return place.sort == Sort::number && use != Use::change;
}

// The variables moved, whole or in part; a number kept is copied.
std::vector<std::string> movedBy(const Place& a, Use first, const Place& b, Use second) {
    std::vector<std::string> moved;
    if (first == Use::keep && !copied(a, first)) {
        moved.push_back(a.path.front());
    }
    if (second == Use::keep && !copied(b, second)) {
        moved.push_back(b.path.front());
    }
    return moved;
}

// Two arguments of one call: a place changed or handed over meets no other use of it (parameters.md), unless one is a
// number copied first.
bool mayMeet(const Place& a, Use first, const Place& b, Use second) {
    return allowed(a, first) && allowed(b, second) &&
           (!overlap(a, b) || (first == Use::look && second == Use::look) || copied(a, first) || copied(b, second));
}

struct Called {
    std::optional<int> answer;
    Sizes after;
};

Called calledWith(const Place& a, Use first, const Place& b, Use second) {
    Called called;
    if (!mayMeet(a, first, b, second)) {
        return called;
    }
    const Sizes before = called.after;
    if (first == Use::change) {
        called.after.change(a);
    }
    if (second == Use::change) {
        called.after.change(b);
    }
    // What the function sees: a copied number as it was before the call.
    const auto seen = [&](const Place& place, Use use) {
        return copied(place, use) ? before.of(place) : called.after.of(place);
    };
    called.answer = seen(a, first) * 1000 + seen(b, second);
    return called;
}

// A table too slow for one test is checked in parts, each taking every `tableParts`-th first place, so each part stays
// under the runner's 10 s (docs/architecture/every-use.md) and all grow alike as places are added.
constexpr int tableParts = 4;

struct Part {
    int index = 0;
    int count = 1;
    // Only `other`'s places, its numbers large structs of numbers instead (`withStructs`).
    bool structs = false;
};

const Part whole = {};
const Part ofStructs = {.structs = true};

std::string partName(const std::string& table, Part part) {
    return part.structs ? table + "_structs" : part.count == 1 ? table : std::format("{}_{}", table, part.index + 1);
}

/*
 * The same program with each number in a list a struct of six (the user's fix at 10, Dec 19 2026): copied as a number
 * is, so the same answers, but read where it lies until something changes there (docs/architecture/large-structs.md),
 * which `add(ps[1], change(part))` once missed. `+= 1.0` is the struct's own `+`.
 */
std::string withStructs(const std::string& program) {
    const auto isInWord = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '.'; };
    std::string made;
    for (auto at = program.begin(); at != program.end();) {
        const auto end = std::find_if_not(at, program.end(), isInWord);
        const std::string word(at, end);
        if (word == "f64") {
            made += "Six";
        } else if (isPosition(word) && word.ends_with(".5")) {
            made += std::format("six({})", word);
        } else if (word == "floor") {
            // `sizeNum`, the one to call it.
            made += "wholeOf";
        } else {
            made += word;
        }
        at = end;
        if (at != program.end()) {
            made += *at++;
        }
    }
    return made;
}

const std::string sixes = R"(Six := struct
    a: f64
    b: f64
    c: f64
    d: f64
    e: f64
    f: f64
six(n: f64) := Six(n, n, n, n, n, n)
(s: Six) + (n: f64) := six(s.f + n)
(s: Six) - (n: f64) := six(s.f - n)
wholeOf(s: Six) := floor(s.f)
)";

void checkTable(const std::string& table, Part part, const std::string& setUp, std::vector<Case> cases) {
    if (!part.structs) {
        checkEveryCase(partName(table, part), setUp, cases);
        return;
    }
    for (Case& one : cases) {
        one.code = withStructs(one.code);
    }
    checkEveryCase(partName(table, part), sixes + withStructs(setUp), cases);
}

// Every pair of places, but those meeting where only the run sees it in a line that may stop (`meetOnlyByRun`): by
// default any, as a line putting both in one value moves them.
template <typename Add, typename MayStop>
void forEachPair(Add add, Part part, MayStop mayStop) {
    for (std::size_t first = 0; first < places.size(); ++first) {
        if (static_cast<int>(first % part.count) != part.index) {
            continue;
        }
        const auto isOther = [](const Place& place) { return place.path.front() == "other"; };
        for (const Place& b : places) {
            if (part.structs && !(isOther(places[first]) && isOther(b))) {
                continue;
            }
            if (!meetOnlyByRun(places[first], b) || !mayStop(places[first], b)) {
                add(places[first], b);
            }
        }
    }
}

template <typename Add>
void forEachPair(Add add, Part part = whole) {
    forEachPair(add, part, [](const Place&, const Place&) { return true; });
}

// Two uses meeting stop only where one changes or hands over what the other uses: both only read, or a number copied,
// run through, `firstOf(grid[0 .. 1], grid[i])`.
template <typename Add>
void forEachTwoUses(Add add, Part part = whole) {
    for (const Use first : everyUse) {
        for (const Use second : everyUse) {
            const auto mayStop = [&](const Place& a, const Place& b) {
                return !(first == Use::look && second == Use::look) && !copied(a, first) && !copied(b, second);
            };
            forEachPair([&](const Place& a, const Place& b) { add(a, first, b, second); }, part, mayStop);
        }
    }
}

// `outer(a, one(b))`: `a` is named first, then `b` used, then `a` (parameters.md). What was only to be read or kept may
// not change in between; a list to change may, `xs.append(grow(xs))`, unless where it lies does.
// A number only read or kept is copied where it is named, so it sees nothing after.
bool mayFollowNamed(const Place& a, Use first, const Place& b, Use second) {
    if (!allowed(a, first) || !allowed(b, second)) {
        return false;
    }
    if (second == Use::look || !overlap(a, b) || copied(a, first) || copied(b, second)) {
        return true;
    }
    // Both changed, unless `a` lies inside the list `b` grows, a row or a number, whose place may move.
    return second == Use::change && first == Use::change && !liesInGrown(a, b);
}

// `one(b)` then `a`, on one line: read left to right, so `a` is what `b` left, unless it was handed over, or `a` is a
// look at a row of a list whose size changed, or a look without `mut` at what changed (plain-names.md). A number `b`
// only read or kept is copied, so it changes nothing.
bool mayFollowUsed(const Place& a, Use first, const Place& b, Use second) {
    if (!allowed(a, first) || !allowed(b, second)) {
        return false;
    }
    if (second == Use::look || !overlap(a, b) || copied(b, second)) {
        return true;
    }
    const bool isKept = a.isLook && !a.mayChange;
    return second == Use::change && !isKept && !brokenBy(a, b);
}

// An interface's method, called on one struct that keeps what it is handed and one that only looks.
void checkInterface(Use first, const std::string& name, Part part = whole) {
    std::vector<Case> cases;
    for (const Use second : everyUse) {
        forEachPair(
            [&](const Place& a, const Place& b) {
                const Called called = calledWith(a, first, b, second);
                const std::string call =
                    std::format("r := t.{}({}, {})", calledName(a, first, b, second), a.code, b.code);
                cases.push_back(cell(cases.size(), a, b, call, "r", called.answer, called.after,
                                     movedBy(a, first, b, second), "t: Takes", {"Keeper(1)", "Looker(1)"}));
            },
            part);
    }
    checkTable(name, part, setup(Calls::interface), cases);
}

void checkCalls(Part part) {
    std::vector<Case> cases;
    forEachTwoUses(
        [&](const Place& a, Use first, const Place& b, Use second) {
            const Called called = calledWith(a, first, b, second);
            const std::string call = std::format("r := {}({}, {})", calledName(a, first, b, second), a.code, b.code);
            cases.push_back(
                cell(cases.size(), a, b, call, "r", called.answer, called.after, movedBy(a, first, b, second)));
        },
        part);
    checkTable("every_use_call", part, setup(Calls::two), cases);
}

void checkLooksInAnInterface(Part part) {
    checkInterface(Use::look, "every_use_interface_look", part);
}

void checkChangesInAnInterface(Part part) {
    checkInterface(Use::change, "every_use_interface_change", part);
}

void checkKeepsInAnInterface(Part part) {
    checkInterface(Use::keep, "every_use_interface_keep", part);
}

// A function's type says look or keep; `mut` isn't decided yet (parameters.md).
void checkFunctionTypes(Part part) {
    std::vector<Case> cases;
    forEachTwoUses(
        [&](const Place& a, Use first, const Place& b, Use second) {
            if (first == Use::change || second == Use::change) {
                return;
            }
            const Called called = calledWith(a, first, b, second);
            const auto input = [](Use use, Sort sort) { return (use == Use::keep ? "keep " : "") + typeName(sort); };
            const std::string given = std::format("f: ({}, {}) -> i64", input(first, a.sort), input(second, b.sort));
            const std::string call = std::format("r := f({}, {})", a.code, b.code);
            cases.push_back(
                cell(cases.size(), a, b, call, "r", called.answer, called.after, movedBy(a, first, b, second), given,
                     {twoName(first, second, a.sort, b.sort), twoName(Use::look, Use::look, a.sort, b.sort)}));
        },
        part);
    checkTable("every_use_function_type", part, setup(Calls::two), cases);
}

// `outer(a, one(b))`.
void checkCallsInside(Part part) {
    std::vector<Case> cases;
    forEachTwoUses(
        [&](const Place& a, Use first, const Place& b, Use second) {
            Called called;
            if (mayFollowNamed(a, first, b, second)) {
                const int named = called.after.of(a);
                if (second == Use::change) {
                    called.after.change(b);
                }
                const int inner = called.after.of(b);
                if (first == Use::change) {
                    called.after.change(a);
                }
                called.answer = (copied(a, first) ? named : called.after.of(a)) * 1000 + inner;
            }
            const std::string call =
                std::format("r := outer{}{}({}, {}({}))", useName(calledFor(a, first)), shortName(a.sort), a.code,
                            oneName(calledFor(b, second), b.sort), b.code);
            cases.push_back(
                cell(cases.size(), a, b, call, "r", called.answer, called.after, movedBy(a, first, b, second)));
        },
        part);
    checkTable("every_use_nested", part, setup(Calls::one), cases);
}

// `outer(a, sizeNum(b.remove(last)))`: taking an element out changes `b` as a function growing it does
// (taking-out.md). A grid loses a row only where the line is refused, as what is left has no second row to measure.
void checkRemovesInside(Part part) {
    std::vector<Case> cases;
    for (const Use first : everyUse) {
        const auto mayStop = [&](const Place& a, const Place&) { return !copied(a, first); };
        forEachPair(
            [&](const Place& a, const Place& b) {
                if (b.sort != Sort::list && b.sort != Sort::grid) {
                    return;
                }
                Called called;
                if (!b.window && mayFollowNamed(a, first, b, Use::change)) {
                    // `other[j]` is the number gone, read once more at the end.
                    if (b.sort == Sort::grid || (a.sort == Sort::number && a.toldByRun && overlap(a, b))) {
                        return;
                    }
                    const int named = called.after.of(a);
                    const int taken = called.after.removeLast(b);
                    if (first == Use::change) {
                        called.after.change(a);
                    }
                    called.answer = (copied(a, first) ? named : called.after.of(a)) * 1000 + taken;
                }
                const std::string size = b.sort == Sort::grid ? "sizeList" : "sizeNum";
                const std::string call =
                    std::format("r := outer{}{}({}, {}({}.remove(last)))", useName(calledFor(a, first)),
                                shortName(a.sort), a.code, size, b.code);
                cases.push_back(cell(cases.size(), a, b, call, "r", called.answer, called.after,
                                     movedBy(a, first, b, Use::change)));
            },
            part, mayStop);
    }
    checkTable("every_use_remove", part, setup(Calls::one), cases);
}

// `one(b) * 1000 + one(a)`.
void checkCallsAfter(Part part) {
    std::vector<Case> cases;
    forEachTwoUses(
        [&](const Place& a, Use first, const Place& b, Use second) {
            Called called;
            if (mayFollowUsed(a, first, b, second)) {
                if (second == Use::change) {
                    called.after.change(b);
                }
                const int before = called.after.of(b);
                if (first == Use::change) {
                    called.after.change(a);
                }
                called.answer = before * 1000 + called.after.of(a);
            }
            const std::string call = std::format("r := {}({}) * 1000 + {}({})", oneName(calledFor(b, second), b.sort),
                                                 b.code, oneName(calledFor(a, first), a.sort), a.code);
            cases.push_back(
                cell(cases.size(), a, b, call, "r", called.answer, called.after, movedBy(a, first, b, second)));
        },
        part);
    checkTable("every_use_after", part, setup(Calls::one), cases);
}

// `either(true, a, b)` gives back a look at one of them, used on the line or named: both last as long as it does, with
// a name or without (returned-lists.md).
void checkGivenBack(Part part) {
    std::vector<Case> cases;
    forEachPair(
        [&](const Place& a, const Place& b) {
            if (a.sort != b.sort) {
                return;
            }
            for (const bool first : {true, false}) {
                const Sizes sizes;
                const std::string call = std::format("either{}({}, {}, {})", shortName(a.sort), first, a.code, b.code);
                const auto add = [&](const std::string& line, const std::string& result) {
                    cases.push_back(cell(cases.size(), a, b, line, result, sizes.of(first ? a : b), sizes, {}));
                };
                add("r := " + sizeCode(a.sort, call), "r");
                add("x := " + call, sizeCode(a.sort, "x"));
            }
        },
        part);
    checkTable("every_use_given_back", part, setup(Calls::either), cases);
}

// Written in a tuple, a list, a struct or an assignment, both are moved (memory.md).
void checkPutTogether(Part part) {
    std::vector<Case> cases;
    forEachPair(
        [&](const Place& a, const Place& b) {
            const Called called = calledWith(a, Use::keep, b, Use::keep);
            const std::vector<std::string> moved = movedBy(a, Use::keep, b, Use::keep);
            const auto add = [&](const std::string& line, const std::string& first, const std::string& second) {
                cases.push_back(cell(cases.size(), a, b, line,
                                     std::format("{} * 1000 + {}", sizeCode(a.sort, first), sizeCode(b.sort, second)),
                                     called.answer, called.after, moved));
            };
            add(std::format("t := ({}, {})", a.code, b.code), "t[0]", "t[1]");
            add(std::format("t := Both{}{}({}, {})", shortName(a.sort), shortName(b.sort), a.code, b.code), "t.a",
                "t.b");
            if (a.sort == b.sort) {
                add(std::format("t := [{}, {}]", a.code, b.code), "t[0]", "t[1]");
            }
            const auto empty = [](Sort sort) {
                return sort == Sort::ship ? "Ship([], [])" : sort == Sort::number ? "0.5" : "[]";
            };
            add(std::format("x: {} = {}\n    y: {} = {}\n    x, y = {}, {}", typeName(a.sort), empty(a.sort),
                            typeName(b.sort), empty(b.sort), a.code, b.code),
                "x", "y");
        },
        part);
    checkTable("every_use_put", part, setup(Calls::nothing), cases);
}

// `a, b = x, y` with the places on the left (tuples.md): each changes at most once a line, so two that hold one another
// are refused, and a look only reading or a part of a value with no name can't change; else each gets its new value.
// A window written holds as many numbers as before. A row given another list beside a window in a row only the run
// tells apart is refused, as the window may lie in the list that goes.
void checkChangedOnOneLine(Part part) {
    std::vector<Case> cases;
    forEachPair(
        [&](const Place& a, const Place& b) {
            const int firstLength = newLength(a, 6);
            const int secondLength = newLength(b, 8);
            Sizes after;
            std::optional<int> answer;
            if (allowed(a, Use::change) && allowed(b, Use::change) && !overlap(a, b) && !mayLieInReplacedRow(a, b) &&
                !mayLieInReplacedRow(b, a)) {
                after.replace(a, firstLength);
                after.replace(b, secondLength);
                answer = 0;
            }
            const std::string line = std::format("{}, {} = {}, {}", a.code, b.code, newValue(a.sort, firstLength),
                                                 newValue(b.sort, secondLength));
            cases.push_back(cell(cases.size(), a, b, line, "0", answer, after, {}));
        },
        part);
    checkTable("every_use_changed", part, setup(Calls::nothing), cases);
}

// `x, y := a, b`: a whole variable moves, and naming a field or an element looks at it; a look can't be named again
// (memory.md).
void checkNamedOnOneLine(Part part) {
    std::vector<Case> cases;
    forEachPair(
        [&](const Place& a, const Place& b) {
            const auto use = [](const Place& place) {
                return place.path.size() == 1 || place.isLook ? Use::keep : Use::look;
            };
            const Called called = calledWith(a, use(a), b, use(b));
            cases.push_back(cell(cases.size(), a, b, std::format("x, y := {}, {}", a.code, b.code),
                                 std::format("{} * 1000 + {}", sizeCode(a.sort, "x"), sizeCode(b.sort, "y")),
                                 called.answer, called.after, movedBy(a, use(a), b, use(b))));
        },
        part);
    checkTable("every_use_named", part, setup(Calls::nothing), cases);
}

// `one(if yes then a else b)`: only one is used, so they may meet, but kept, both count as moved (memory.md).
void checkPicked(Part part) {
    std::vector<Case> cases;
    for (const Use use : {Use::look, Use::keep}) {
        forEachPair(
            [&](const Place& a, const Place& b) {
                if (a.sort != b.sort) {
                    return;
                }
                for (const bool first : {true, false}) {
                    const Sizes sizes;
                    const bool fine = allowed(a, use) && allowed(b, use);
                    const std::string call =
                        std::format("r := {}(if {} then {} else {})", oneName(use, a.sort), first, a.code, b.code);
                    cases.push_back(cell(cases.size(), a, b, call, "r",
                                         fine ? std::optional(sizes.of(first ? a : b)) : std::nullopt, sizes,
                                         movedBy(a, use, b, use)));
                }
            },
            part);
    }
    checkTable("every_use_picked", part, setup(Calls::one), cases);
}

// The first number of a list as `cell` makes it, `.5` left out: each list counts up from it.
int firstNumber(const Place& place) {
    if (place.window) {
        return place.window->first + 1;
    }
    return place.path.front() == "grid" && place.path.back() == "1" ? 6 : 1;
}

// `a == b`: both only looked at, so any two of a kind may meet, lists, grids, or a ship and itself (comparisons.md).
void checkCompared(Part part) {
    std::vector<Case> cases;
    forEachPair(
        [&](const Place& a, const Place& b) {
            if (a.sort != b.sort || a.sort == Sort::number) {
                return;
            }
            const Sizes sizes;
            const bool same = sizes.of(a) == sizes.of(b) && firstNumber(a) == firstNumber(b);
            cases.push_back(cell(cases.size(), a, b, std::format("r := if {} == {} then 1 else 0", a.code, b.code), "r",
                                 same ? 1 : 0, sizes, {}));
        },
        part, [](const Place&, const Place&) { return false; });
    checkTable("every_use_compared", part, setup(Calls::nothing), cases);
}

// `a + shipChangeList(b, n)` or `shipChangeList(b, n) + a`, `+` by hand: `a` is only looked at, `b` used by the call.
std::string besideCall(const std::string& symbol, bool callFirst, const Place& a, const Place& b, Use second, int n) {
    const std::string call =
        std::format("ship{}{}({}, {})", useName(calledFor(b, second)), shortName(b.sort), b.code, n);
    return callFirst ? std::format("{} {} {}", call, symbol, a.code) : std::format("{} {} {}", a.code, symbol, call);
}

// Each use of `b` in a call on one side of an operator by hand, `a` alone on the other: read left to right, as `a` in
// `outer(a, one(b))` before the call, and as in `one(b) * 1000 + one(a)` after it. `add` gets the size `a` is seen
// with.
template <typename Add>
void forEachBesideCall(Add add, Part part) {
    forEachTwoUses(
        [&](const Place& a, Use first, const Place& b, Use second) {
            if (first != Use::look) {
                return;
            }
            for (const bool callFirst : {false, true}) {
                Called called;
                if (callFirst ? mayFollowUsed(a, first, b, second) : mayFollowNamed(a, first, b, second)) {
                    const int before = called.after.of(a);
                    if (second == Use::change) {
                        called.after.change(b);
                    }
                    called.answer = callFirst ? called.after.of(a) : before;
                }
                add(a, b, second, callFirst, called);
            }
        },
        part);
}

void checkPlusByHand(Part part) {
    std::vector<Case> cases;
    forEachBesideCall(
        [&](const Place& a, const Place& b, Use second, bool callFirst, const Called& called) {
            constexpr int given = 37;
            std::optional<int> answer;
            if (called.answer) {
                answer = callFirst ? given * 1000 + *called.answer : *called.answer * 1000 + given;
            }
            cases.push_back(cell(cases.size(), a, b, "r := " + besideCall("+", callFirst, a, b, second, given), "r",
                                 answer, called.after, movedBy(a, Use::look, b, second)));
        },
        part);
    checkTable("every_use_plus", part, setup(Calls::operators), cases);
}

// `a -= shipChangeList(b, n)`, `-` by hand: always `a = a - shipChangeList(b, n)` (structs.md), so `a` is read before
// the call and changed after it. Only a ship and the numbers have a `-` giving their own type.
void checkMinusEqualByHand(Part part) {
    std::vector<Case> cases;
    forEachTwoUses(
        [&](const Place& a, Use first, const Place& b, Use second) {
            if (first != Use::change || (a.sort != Sort::ship && a.sort != Sort::number)) {
                return;
            }
            constexpr int given = 3;
            Called called;
            if (mayFollowNamed(a, Use::look, b, second) && mayFollowNamed(a, Use::change, b, second)) {
                const int before = called.after.of(a);
                if (second == Use::change) {
                    called.after.change(b);
                }
                // A ship of 24 becomes one of 21: 2 points and, as `replace` has it, 1 extra.
                called.after.replace(a, a.sort == Sort::ship ? (before - given) / 10 : before - given);
                called.answer = 0;
            }
            cases.push_back(cell(cases.size(), a, b, besideCall("-=", false, a, b, second, given), "0", called.answer,
                                 called.after, movedBy(a, first, b, second)));
        },
        part);
    checkTable("every_use_minus_equal", part, setup(Calls::operators), cases);
}

struct Comparison {
    std::string symbol;
    // How much bigger the right side is than the left.
    int rightBigger;
    bool answer;
};

// Comparisons by hand, the ship `a` beside a call giving a ship just as big, or 1 bigger or smaller, so that a ship
// seen with a wrong size gives another answer. One ship leads every case, so its parts are by operator, not by place.
void checkComparedByHand(const std::string& table, const std::vector<Comparison>& comparisons) {
    std::vector<Case> cases;
    forEachBesideCall(
        [&](const Place& a, const Place& b, Use second, bool callFirst, const Called& called) {
            if (a.sort != Sort::ship) {
                return;
            }
            for (const Comparison& one : comparisons) {
                const int given = called.answer.value_or(24) + (callFirst ? -one.rightBigger : one.rightBigger);
                const std::string line =
                    std::format("r := if {} then 1 else 0", besideCall(one.symbol, callFirst, a, b, second, given));
                cases.push_back(cell(cases.size(), a, b, line, "r",
                                     called.answer ? std::optional(one.answer ? 1 : 0) : std::nullopt, called.after,
                                     movedBy(a, Use::look, b, second)));
            }
        },
        whole);
    checkTable(table, whole, setup(Calls::operators), cases);
}

} // namespace

// One test a part of a table (`tableParts`), so the runner checks the parts beside each other.
static_assert(tableParts == 4, "one TEST a part below");
#define TESTS_IN_PARTS(name, check)                                                                                    \
    TEST(name##Part1) {                                                                                                \
        check({.index = 0, .count = tableParts});                                                                      \
    }                                                                                                                  \
    TEST(name##Part2) {                                                                                                \
        check({.index = 1, .count = tableParts});                                                                      \
    }                                                                                                                  \
    TEST(name##Part3) {                                                                                                \
        check({.index = 2, .count = tableParts});                                                                      \
    }                                                                                                                  \
    TEST(name##Part4) {                                                                                                \
        check({.index = 3, .count = tableParts});                                                                      \
    }

TESTS_IN_PARTS(everyUseBesideAnotherInACall, checkCalls)
TESTS_IN_PARTS(everyLookBesideAnotherUseInAnInterfacesMethod, checkLooksInAnInterface)
TESTS_IN_PARTS(everyChangeBesideAnotherUseInAnInterfacesMethod, checkChangesInAnInterface)
TESTS_IN_PARTS(everyKeepBesideAnotherUseInAnInterfacesMethod, checkKeepsInAnInterface)
TESTS_IN_PARTS(everyUseBesideAnotherThroughAFunctionsType, checkFunctionTypes)
TESTS_IN_PARTS(everyUseBeforeACallInsideTheLine, checkCallsInside)
TESTS_IN_PARTS(everyUseAfterACallOnTheLine, checkCallsAfter)
TESTS_IN_PARTS(everyUseBeforeARemoveInsideTheLine, checkRemovesInside)
TESTS_IN_PARTS(everyTwoPlacesGivenToAFunctionGivingOneBack, checkGivenBack)
TESTS_IN_PARTS(everyUseBesideAPlusByHand, checkPlusByHand)

TEST(everyUseBesideItsMethodsOwn) {
    std::vector<Case> cases;
    forEachTwoUses([&](const Place& a, Use first, const Place& b, Use second) {
        if (a.sort != Sort::ship || first == Use::keep) {
            return;
        }
        const Called called = calledWith(a, first, b, second);
        const std::string call = std::format("r := {}.with{}{}{}({})", a.code, useName(first),
                                             useName(calledFor(b, second)), shortName(b.sort), b.code);
        cases.push_back(cell(cases.size(), a, b, call, "r", called.answer, called.after, movedBy(a, first, b, second)));
    });
    checkEveryCase("every_use_method", setup(Calls::methods), cases);
}

TEST(everyTwoPlacesPutIntoOneValue) {
    checkPutTogether(whole);
}

TEST(everyTwoPlacesChangedOnOneLine) {
    checkChangedOnOneLine(whole);
}

TEST(everyTwoPlacesNamedOnOneLine) {
    checkNamedOnOneLine(whole);
}

TEST(everyTwoPlacesPickedByAnIf) {
    checkPicked(whole);
}

TEST(everyTwoOfAKindCompared) {
    checkCompared(whole);
}

TEST(everyUseBesideAnEqualityByHand) {
    checkComparedByHand("every_use_equality_by_hand", {{.symbol = "==", .rightBigger = 0, .answer = true},
                                                       {.symbol = "!=", .rightBigger = 0, .answer = false}});
}

TEST(everyUseBesideAnOrderByHand) {
    checkComparedByHand("every_use_order_by_hand", {{.symbol = "<", .rightBigger = 1, .answer = true},
                                                    {.symbol = ">", .rightBigger = -1, .answer = true}});
}

TEST(everyUseBesideAMinusEqualByHand) {
    checkMinusEqualByHand(whole);
}

// Made from the `<` and the `==`.
TEST(everyUseBesideAnOrderOrEqualByHand) {
    checkComparedByHand("every_use_order_or_equal_by_hand", {{.symbol = "<=", .rightBigger = 0, .answer = true},
                                                             {.symbol = ">=", .rightBigger = 0, .answer = true}});
}

// Each kind of line again, a list's elements large structs of numbers (`withStructs`).
TEST(everyUseOfStructsBesideAnotherInACall) {
    checkCalls(ofStructs);
}

TEST(everyLookAtStructsBesideAnotherUseInAnInterfacesMethod) {
    checkLooksInAnInterface(ofStructs);
}

TEST(everyChangeOfStructsBesideAnotherUseInAnInterfacesMethod) {
    checkChangesInAnInterface(ofStructs);
}

TEST(everyKeepOfStructsBesideAnotherUseInAnInterfacesMethod) {
    checkKeepsInAnInterface(ofStructs);
}

TEST(everyUseOfStructsBesideAnotherThroughAFunctionsType) {
    checkFunctionTypes(ofStructs);
}

TEST(everyUseOfStructsBeforeACallInsideTheLine) {
    checkCallsInside(ofStructs);
}

TEST(everyUseOfStructsBeforeARemoveInsideTheLine) {
    checkRemovesInside(ofStructs);
}

TEST(everyUseOfStructsAfterACallOnTheLine) {
    checkCallsAfter(ofStructs);
}

TEST(everyTwoPlacesOfStructsGivenToAFunctionGivingOneBack) {
    checkGivenBack(ofStructs);
}

TEST(everyUseOfStructsBesideAPlusByHand) {
    checkPlusByHand(ofStructs);
}

TEST(everyUseOfStructsBesideAMinusEqualByHand) {
    checkMinusEqualByHand(ofStructs);
}

TEST(everyTwoPlacesOfStructsPutIntoOneValue) {
    checkPutTogether(ofStructs);
}

TEST(everyTwoPlacesOfStructsChangedOnOneLine) {
    checkChangedOnOneLine(ofStructs);
}

TEST(everyTwoPlacesOfStructsNamedOnOneLine) {
    checkNamedOnOneLine(ofStructs);
}

TEST(everyTwoPlacesOfStructsPickedByAnIf) {
    checkPicked(ofStructs);
}
