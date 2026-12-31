#include "test.h"

#include "case_text.h"
#include "table_cases.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <functional>
#include <optional>
#include <string>
#include <vector>

/*
 * Every two kinds of parameter beside a `T`, each given in every way: by position, by name, or left out
 * (docs/architecture/every-call.md). What a call prints, or that it is refused, comes from the rules in docs/design/,
 * never from the compiler.
 */
namespace {

enum class Sort { whole, decimal, ship, list };

// A ship's number is its first point, a list's its only element; `grown` counts the 1.0s appended after it.
struct Value {
    Sort sort = Sort::whole;
    double number = 0;
    int grown = 0;
};

std::string decimalText(double number) {
    const std::string text = std::format("{}", number);
    return text.contains('.') ? text : text + ".0";
}

std::string textOf(const Value& value) {
    if (value.sort == Sort::whole) {
        return std::format("{}", value.number);
    }
    if (value.sort == Sort::decimal) {
        return decimalText(value.number);
    }
    std::string points = decimalText(value.number);
    for (int index = 0; index < value.grown; ++index) {
        points += ", 1.0";
    }
    return value.sort == Sort::list ? std::format("[{}]", points) : std::format("Ship(points = [{}])", points);
}

// What an argument has to be, whatever type is asked of it.
enum class Takes { number, state, variable, list, several, numberFunction, stateFunction, changer, maker };

// The type asked of a value, or of what a function gives.
enum class Asks { anything, decimal, decimals, stateType };

// How an argument is written, and the value it is, or gives for what it is called with.
struct Way {
    std::string code;
    std::function<Value(Value)> gives;
};

// In its first line and its body, `@` is the parameter's name.
struct Kind {
    std::string name;
    std::string line;
    Takes takes;
    Asks asks = Asks::anything;
    std::optional<Way> leftOut = std::nullopt;
};

Way valueWay(const std::string& code, Value value) {
    return {.code = code, .gives = [value](Value) { return value; }};
}

Way added(const std::string& code, double more, bool staysWhole = false) {
    return {.code = code, .gives = [more, staysWhole](Value to) {
                return Value{.sort = staysWhole ? to.sort : Sort::decimal, .number = to.number + more};
            }};
}

const Way seven = valueWay("a => 7", {.sort = Sort::whole, .number = 7});

const std::vector<Kind> kinds = {
    {.name = "Any", .line = "@", .takes = Takes::number},
    {.name = "Decimal", .line = "@: f64", .takes = Takes::number, .asks = Asks::decimal},
    {.name = "State", .line = "@: T", .takes = Takes::state, .asks = Asks::stateType},
    {.name = "Adds", .line = "@: Adds", .takes = Takes::number},
    {.name = "Changed", .line = "mut @: f64", .takes = Takes::variable},
    {.name = "List", .line = "@: List[f64]", .takes = Takes::list},
    {.name = "Several", .line = "@: f64*", .takes = Takes::several, .asks = Asks::decimals},
    {.name = "Kept", .line = "keep @: List[f64]", .takes = Takes::list},
    {.name = "Function", .line = "@", .takes = Takes::stateFunction},
    {.name = "NumberFunction", .line = "@: f64 -> f64", .takes = Takes::numberFunction, .asks = Asks::decimal},
    {.name = "StateFunction", .line = "@: T -> T", .takes = Takes::stateFunction, .asks = Asks::stateType},
    {.name = "Measure", .line = "@: T -> f64", .takes = Takes::stateFunction, .asks = Asks::decimal},
    {.name = "Measures", .line = "@: T -> f64*", .takes = Takes::stateFunction, .asks = Asks::decimals},
    {.name = "Changer", .line = "@: mut T -> nothing", .takes = Takes::changer},
    {.name = "Maker", .line = "@: () -> f64", .takes = Takes::maker, .asks = Asks::decimal},
    {.name = "AnyOr4",
     .line = "@",
     .takes = Takes::number,
     .leftOut = valueWay("4", {.sort = Sort::whole, .number = 4})},
    {.name = "DecimalOr4",
     .line = "@: f64",
     .takes = Takes::number,
     .asks = Asks::decimal,
     .leftOut = valueWay("4", {.sort = Sort::whole, .number = 4})},
    {.name = "StateOrX",
     .line = "@: T",
     .takes = Takes::state,
     .asks = Asks::stateType,
     .leftOut = Way{.code = "x", .gives = [](Value x) { return x; }}},
    {.name = "ListOr4",
     .line = "@: List[f64]",
     .takes = Takes::list,
     .leftOut = valueWay("[4]", {.sort = Sort::list, .number = 4})},
    {.name = "FunctionOr7", .line = "@", .takes = Takes::stateFunction, .leftOut = seven},
    {.name = "NumberFunctionOr",
     .line = "@: f64 -> f64",
     .takes = Takes::numberFunction,
     .asks = Asks::decimal,
     .leftOut = added("a => a + 7", 7)},
    {.name = "MeasureOr7",
     .line = "@: T -> f64",
     .takes = Takes::stateFunction,
     .asks = Asks::decimal,
     .leftOut = seven},
    {.name = "MakerOr7",
     .line = "@: () -> f64",
     .takes = Takes::maker,
     .asks = Asks::decimal,
     .leftOut = valueWay("() => 7", {.sort = Sort::whole, .number = 7})},
};

const std::string named = R"(Adds := interface
    (a: ThisType) + (b: ThisType) -> ThisType

Ship := struct
    points: List[f64]

double(a) := 2 * a
half(a: f64) := a / 2
bump(mut a) := a += 1
adder(more: f64) := a => a + more
five() := 5.0
load(s: Ship) := s.points[0]
length(s) := s.points.len()
grow(mut s) := s.points.append(1)
loader(more: f64) := s => load(s) + more
shipOf(a: f64) := Ship([a])
)";

// Written after the functions tried, as only the script's own lines use them.
const std::string variables = R"(i := 2
d := 2.5
s := Ship([1.5])
n := 4.5
m := 4.5
k := 10.0
other := Ship([9.5])
plusK := a => a + k
loadPlusK := a => load(a) + k
)";

const std::vector<Way> numbers = {
    valueWay("3", {.sort = Sort::whole, .number = 3}),
    valueWay("n", {.sort = Sort::decimal, .number = 4.5}),
    valueWay("double(n)", {.sort = Sort::decimal, .number = 9}),
};
const std::vector<Way> ships = {
    valueWay("other", {.sort = Sort::ship, .number = 9.5}),
    valueWay("Ship([3])", {.sort = Sort::ship, .number = 3}),
    valueWay("shipOf(n)", {.sort = Sort::ship, .number = 4.5}),
};
const std::vector<Way> variable = {valueWay("m", {.sort = Sort::decimal, .number = 4.5})};
const std::vector<Way> lists = {
    valueWay("[3]", {.sort = Sort::list, .number = 3}),
    valueWay("[n].copy()", {.sort = Sort::list, .number = 4.5}),
};
const std::vector<Way> oneOrMany = {numbers[0], numbers[1], numbers[2], lists[0], lists[1]};
const std::vector<Way> numberFunctions = {
    {.code = "double", .gives = [](Value a) { return Value{.sort = a.sort, .number = 2 * a.number}; }},
    {.code = "half", .gives = [](Value a) { return Value{.sort = Sort::decimal, .number = a.number / 2}; }},
    {.code = "sqrt", .gives = [](Value a) { return Value{.sort = Sort::decimal, .number = std::sqrt(a.number)}; }},
    added("a => a + 1", 1, true),
    added("a => a + k", 10),
    added("plusK", 10),
    added("adder(k)", 10),
};
const std::vector<Way> shipFunctions = {
    added("load", 0),
    {.code = "length", .gives = [](Value a) { return Value{.sort = Sort::whole, .number = 1.0 + a.grown}; }},
    added("a => load(a)", 0),
    added("a => load(a) + k", 10),
    added("loadPlusK", 10),
    added("loader(k)", 10),
    {.code = "a => a.copy()", .gives = [](Value a) { return a; }},
};
const std::vector<Way> numberChangers = {added("bump", 1, true), added("a => bump(a)", 1, true)};
const auto grown = [](Value a) { return Value{.sort = a.sort, .number = a.number, .grown = a.grown + 1}; };
const std::vector<Way> shipChangers = {{.code = "grow", .gives = grown}, {.code = "a => grow(a)", .gives = grown}};
const std::vector<Way> makers = {
    valueWay("five", {.sort = Sort::decimal, .number = 5}),
    valueWay("() => 7", {.sort = Sort::whole, .number = 7}),
    valueWay("() => k", {.sort = Sort::decimal, .number = 10}),
};

const std::vector<Way>& waysFor(Takes takes, Sort state) {
    const bool isShip = state == Sort::ship;
    switch (takes) {
    case Takes::number:
        return numbers;
    case Takes::state:
        return isShip ? ships : numbers;
    case Takes::variable:
        return variable;
    case Takes::list:
        return lists;
    case Takes::several:
        return oneOrMany;
    case Takes::numberFunction:
        return numberFunctions;
    case Takes::stateFunction:
        return isShip ? shipFunctions : numberFunctions;
    case Takes::changer:
        return isShip ? shipChangers : numberChangers;
    case Takes::maker:
        return makers;
    }
    return numbers;
}

// One of each sort of argument, given where another belongs.
const std::vector<std::string> oneOfEach = {"n", "other", "[n].copy()", "adder(k)", "a => bump(a)", "() => k"};

// `x` a plain parameter, one the function may change, or a method's.
enum class Form { plain, changing, method };

const std::vector<Sort> states = {Sort::whole, Sort::decimal, Sort::ship};

Value startOf(Sort state) {
    return state == Sort::whole     ? Value{.sort = Sort::whole, .number = 2}
           : state == Sort::decimal ? Value{.sort = Sort::decimal, .number = 2.5}
                                    : Value{.sort = Sort::ship, .number = 1.5};
}

// An argument as a case gives it: a way of its kind, one of another's, or none.
struct Given {
    const Kind* kind;
    const Way* way = nullptr;
    std::string wrong = {};

    [[nodiscard]] std::string code() const {
        return way ? way->code : wrong;
    }
    [[nodiscard]] bool isLeftOut() const {
        return code().empty();
    }
};

// A value as what is asked: a whole number becomes a decimal where one is asked, and one a list of it where several
// may be; nothing else changes its type.
std::optional<Value> asAsked(Value value, Asks asks, Sort stateType) {
    if (asks == Asks::anything) {
        return value;
    }
    if (asks == Asks::decimals) {
        if (value.sort == Sort::ship) {
            return std::nullopt;
        }
        value.sort = Sort::list;
        return value;
    }
    const Sort wanted = asks == Asks::decimal ? Sort::decimal : stateType;
    if (value.sort == Sort::whole && wanted == Sort::decimal) {
        value.sort = Sort::decimal;
    }
    return value.sort == wanted ? std::optional(value) : std::nullopt;
}

// What the body prints for an argument of another kind, where the rules take it all the same.
std::optional<Value> takenAnyway(const Given& given, const Value& x) {
    if (given.kind->line == "@" && given.kind->takes == Takes::number) {
        return given.wrong == "[n].copy()" ? std::optional(Value{.sort = Sort::list, .number = 4.5})
               : given.wrong == "other"    ? std::optional(Value{.sort = Sort::ship, .number = 9.5})
                                           : std::nullopt;
    }
    // "A function that gives an answer may be given where `nothing` is asked", and one that only looks where `mut` is.
    const bool isDropped = given.kind->takes == Takes::changer && given.wrong == "adder(k)" && x.sort != Sort::ship;
    return isDropped ? std::optional(x) : std::nullopt;
}

// What the body prints for one parameter, `x` changed where the function may; none where the rules refuse it.
std::optional<Value> printedFor(const Given& given, const Value& atStart, Value& x, Sort stateType, Form form) {
    const Kind& kind = *given.kind;
    if (!given.wrong.empty()) {
        return takenAnyway(given, x);
    }
    if (given.isLeftOut() && !kind.leftOut) {
        return std::nullopt;
    }
    const Way& way = given.way ? *given.way : *kind.leftOut;
    switch (kind.takes) {
    case Takes::state:
        // A left-out `x` that holds a list would be taken from the caller.
        if (given.isLeftOut() && atStart.sort == Sort::ship) {
            return std::nullopt;
        }
        return asAsked(way.gives(atStart), kind.asks, stateType);
    case Takes::number:
    case Takes::list:
    case Takes::several:
    case Takes::maker:
        return asAsked(way.gives({}), kind.asks, stateType);
    case Takes::variable:
        return Value{.sort = Sort::decimal, .number = 5.5};
    case Takes::numberFunction:
        return asAsked(way.gives({.sort = Sort::decimal, .number = 3}), kind.asks, stateType);
    case Takes::stateFunction:
        return asAsked(way.gives(x), kind.asks, stateType);
    case Takes::changer:
        const Value changed = way.gives(x);
        if (form == Form::changing) {
            x = changed;
        }
        return changed;
    }
    return std::nullopt;
}

// Whether a whole `T` meets a decimal given as another `T`: they join as in a sum, but a changed `x` keeps its type.
bool joinsADecimal(const Given& given) {
    return given.kind->takes == Takes::state && (given.code() == "n" || given.code() == "double(n)");
}

std::string functionName(const Kind& first, const Kind& second) {
    return std::format("try{}And{}", first.name, second.name);
}

Case caseOf(const Given& first, const Given& second, Sort state, bool byName, Form form) {
    const std::string x = state == Sort::whole ? "i" : state == Sort::decimal ? "d" : "s";
    std::string arguments = x;
    if (byName) {
        arguments += std::format(", q = {}, p = {}", second.code(), first.code());
    } else {
        arguments += first.isLeftOut() ? "" : ", " + first.code();
        arguments += second.isLeftOut() ? "" : (first.isLeftOut() ? ", q = " : ", ") + second.code();
    }
    const bool usesVariable = first.code() == "m" || second.code() == "m";
    const bool changesX = form == Form::changing;
    const Value given = startOf(state);
    std::string code = usesVariable ? "m = 4.5\n" : "";
    code += !changesX ? "" : state == Sort::ship ? "s = Ship([1.5])\n" : std::format("{} = {}\n", x, given.number);
    code += std::format("{}{}({})\n", form == Form::method ? "box." : "", functionName(*first.kind, *second.kind),
                        arguments);
    code += (changesX ? std::format("print({})\n", x) : "") + (usesVariable ? "print(m)\n" : "");

    const bool joins = state == Sort::whole && (joinsADecimal(first) || joinsADecimal(second));
    // One variable changed through two parameters.
    const bool changesTwice = first.code() == "m" && second.code() == "m";
    if (changesTwice || (joins && changesX)) {
        return {.code = code, .answer = std::nullopt};
    }
    Value now = given;
    now.sort = joins ? Sort::decimal : given.sort;
    const Value atStart = now;
    const std::optional<Value> p = printedFor(first, atStart, now, atStart.sort, form);
    const std::optional<Value> q = printedFor(second, atStart, now, atStart.sort, form);
    if (!p || !q) {
        return {.code = code, .answer = std::nullopt};
    }
    return {.code = code,
            .answer =
                textOf(*p) + "\n" + textOf(*q) + (changesX ? "\n" + textOf(now) : "") + (usesVariable ? "\n5.5" : "")};
}

std::string bodyFor(const Kind& kind, const std::string& name, Form form) {
    std::string body;
    switch (kind.takes) {
    case Takes::number:
    case Takes::state:
    case Takes::list:
    case Takes::several:
        body = "print(@)";
        break;
    case Takes::variable:
        body = "@ += 1\nprint(@)";
        break;
    case Takes::numberFunction:
        body = "print(@(3))";
        break;
    case Takes::stateFunction:
        body = "print(@(x))";
        break;
    case Takes::changer:
        body = form == Form::changing ? "@(x)\nprint(x)" : "@Copy := x.copy()\n@(@Copy)\nprint(@Copy)";
        break;
    case Takes::maker:
        body = "print(@())";
        break;
    }
    return replaced(body, '@', name);
}

std::string functionOf(const Kind& first, const Kind& second, Form form) {
    const auto parameter = [](const Kind& kind, const std::string& name) {
        return replaced(kind.line, '@', name) + (kind.leftOut ? " = " + kind.leftOut->code : "");
    };
    const std::string before = form == Form::method ? "self, " : form == Form::changing ? "mut " : "";
    return std::format("{}[T]({}x: T, {}, {}) :=\n", functionName(first, second), before, parameter(first, "p"),
                       parameter(second, "q")) +
           indented(bodyFor(first, "p", form) + "\n" + bodyFor(second, "q", form));
}

// Every two kinds a function may have: none without a default follows one with it.
void forEachTwoKinds(const std::function<void(std::size_t, const Kind&, const Kind&)>& use) {
    for (std::size_t first = 0; first < kinds.size(); ++first) {
        for (const Kind& second : kinds) {
            if (!kinds[first].leftOut || second.leftOut) {
                use(first, kinds[first], second);
            }
        }
    }
}

// The ways of a kind, then leaving it out.
std::vector<Given> givensOf(const Kind& kind, Sort state) {
    std::vector<Given> givens;
    for (const Way& way : waysFor(kind.takes, state)) {
        givens.push_back({.kind = &kind, .way = &way});
    }
    givens.push_back({.kind = &kind});
    return givens;
}

std::vector<Given> wrongOnesOf(const Kind& kind, Sort state) {
    std::vector<Given> givens;
    for (const std::string& each : oneOfEach) {
        // `n` is a variable, so one that may be changed is right there; what a call gives is not.
        const std::string code = kind.takes == Takes::variable && each == "n" ? "double(n)" : each;
        if (!std::ranges::contains(waysFor(kind.takes, state), code, &Way::code)) {
            givens.push_back({.kind = &kind, .wrong = code});
        }
    }
    return givens;
}

std::string setupFor(const std::string& functions, Form form) {
    const std::string tried =
        form == Form::method ? "Box := struct\n    size: f64\n\n" + indented(functions) + "box := Box(1)\n" : functions;
    return named + tried + variables;
}

// So many tests check the whole table together, each taking every so many-th first kind, so each stays short.
constexpr std::size_t callParts = 6;

void checkWhole(std::size_t part) {
    std::string functions;
    std::vector<Case> cases;
    forEachTwoKinds([&](std::size_t index, const Kind& first, const Kind& second) {
        if (index % callParts != part) {
            return;
        }
        functions += functionOf(first, second, Form::plain);
        for (const Sort state : states) {
            for (const Given& p : givensOf(first, state)) {
                for (const Given& q : givensOf(second, state)) {
                    cases.push_back(caseOf(p, q, state, false, Form::plain));
                    if (!p.isLeftOut() && !q.isLeftOut()) {
                        cases.push_back(caseOf(p, q, state, true, Form::plain));
                    }
                }
            }
        }
    });
    checkEveryCase(std::format("every_call_{}", part), setupFor(functions, Form::plain), cases, {0});
}

// Every two kinds, each way of both given at least once, what stands beside it, the state and the names taking turns.
// With `half`, every other pair.
void checkThinned(const std::string& name, Form form, std::optional<std::size_t> half = std::nullopt) {
    std::string functions;
    std::vector<Case> cases;
    std::size_t pair = 0;
    forEachTwoKinds([&](std::size_t, const Kind& first, const Kind& second) {
        if (half && pair % 2 != *half) {
            ++pair;
            return;
        }
        functions += functionOf(first, second, form);
        for (std::size_t turn = 0; turn < numberFunctions.size() + 1; ++turn) {
            const Sort state = states[(pair + turn) % states.size()];
            const std::vector<Given> ps = givensOf(first, state);
            const std::vector<Given> qs = givensOf(second, state);
            if (turn < std::max(ps.size(), qs.size())) {
                const Given& p = ps[turn % ps.size()];
                const Given& q = qs[(turn + pair) % qs.size()];
                cases.push_back(caseOf(p, q, state, turn % 2 == 0 && !p.isLeftOut() && !q.isLeftOut(), form));
            }
        }
        ++pair;
    });
    checkEveryCase(name, setupFor(functions, form), cases);
}

// One argument of another kind beside one that is right: told, or taken where the rules take it, never a crash. Each
// state for a plain function; for the other forms they take turns.
void checkWrongKinds(const std::string& name, Form form) {
    std::string functions;
    std::vector<Case> cases;
    std::size_t pair = 0;
    forEachTwoKinds([&](std::size_t, const Kind& first, const Kind& second) {
        functions += functionOf(first, second, form);
        ++pair;
        const std::vector<Sort> tried = form == Form::plain ? states : std::vector{states[pair % states.size()]};
        for (const Sort state : tried) {
            for (const Given& p : wrongOnesOf(first, state)) {
                cases.push_back(caseOf(p, givensOf(second, state).front(), state, false, form));
            }
            for (const Given& q : wrongOnesOf(second, state)) {
                cases.push_back(caseOf(givensOf(first, state).front(), q, state, false, form));
            }
        }
    });
    checkEveryCase(name, setupFor(functions, form), cases, {0});
}

} // namespace

static_assert(callParts == 6, "one TEST a part below");
TEST(everyCallGivesTwoKindsOfParameterPart1) {
    checkWhole(0);
}
TEST(everyCallGivesTwoKindsOfParameterPart2) {
    checkWhole(1);
}
TEST(everyCallGivesTwoKindsOfParameterPart3) {
    checkWhole(2);
}
TEST(everyCallGivesTwoKindsOfParameterPart4) {
    checkWhole(3);
}
TEST(everyCallGivesTwoKindsOfParameterPart5) {
    checkWhole(4);
}
TEST(everyCallGivesTwoKindsOfParameterPart6) {
    checkWhole(5);
}

TEST(everyCallOptimised) {
    checkThinned("every_call_optimised", Form::plain);
}

TEST(everyCallChangingItsStatePart1) {
    checkThinned("every_call_changing_1", Form::changing, 0);
}

TEST(everyCallChangingItsStatePart2) {
    checkThinned("every_call_changing_2", Form::changing, 1);
}

TEST(everyCallOfAMethod) {
    checkThinned("every_call_method", Form::method);
}

TEST(everyCallGivenAWrongKind) {
    checkWrongKinds("every_call_wrong", Form::plain);
}

TEST(everyCallGivenAWrongKindChangingItsState) {
    checkWrongKinds("every_call_wrong_changing", Form::changing);
}

TEST(everyCallOfAMethodGivenAWrongKind) {
    checkWrongKinds("every_call_wrong_method", Form::method);
}
