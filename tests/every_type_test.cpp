#include "test.h"

#include "compile_helpers.h"
#include "process_helpers.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <fstream>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <vector>

/*
 * Every operation on every type (docs/architecture/testing.md): each pair of values is either refused with a message or
 * gives the right answer, never a crash. What is right comes from the rules below, written from docs/design/, not from
 * the compiler. The numbers are 5 or -5 on the left and 3 on the right: 5 / 3 tells an f32 from an f64, and 5^3 fits
 * an i8.
 */
namespace {

enum class Sort { whole, decimal, boolean, interval, range, tuple, structure, notAValue };

struct Value {
    std::string code;
    Sort sort;
    // Its type as Caracal writes it, or none for a written value, which takes the type it meets.
    std::string type = "";
    double number = 0;
};

// What a line prints, or none when it must be refused.
using Answer = std::optional<std::string>;

struct Case {
    std::string code;
    Answer answer;
};

const std::vector<std::string> signedTypes = {"i8", "i16", "i32", "i64"};
const std::vector<std::string> unsignedTypes = {"u8", "u16", "u32", "u64"};
const std::vector<std::string> decimalTypes = {"f32", "f64"};

bool isUnsigned(const std::string& type) {
    return type.starts_with("u");
}

bool isDecimal(const std::string& type) {
    return type.starts_with("f");
}

bool isNumber(const Value& value) {
    return value.sort == Sort::whole || value.sort == Sort::decimal;
}

bool isWritten(const Value& value) {
    return value.type.empty();
}

// A written negative number fits no unsigned type (numbers.md).
bool fitsSign(const Value& value, const std::string& type) {
    return !(isWritten(value) && value.number < 0 && isUnsigned(type));
}

std::string shown(double number, const std::string& type) {
    char digits[64];
    const auto end = type == "f32"   ? std::to_chars(digits, std::end(digits), static_cast<float>(number))
                     : type == "f64" ? std::to_chars(digits, std::end(digits), number)
                                     : std::to_chars(digits, std::end(digits), static_cast<long long>(number));
    std::string text(digits, end.ptr);
    const bool needsPoint = isDecimal(type) && std::isfinite(number) && text.find('.') == std::string::npos;
    return std::isnan(number) ? "nan" : needsPoint ? text + ".0" : text;
}

Answer shownBool(bool value) {
    return value ? "true" : "false";
}

// The type two numbers are worked out in, or none when they can't mix (numbers.md): a whole number meeting a decimal
// becomes its type, a written number takes the other's, and two typed ones must agree.
std::optional<std::string> sumType(const Value& left, const Value& right) {
    if (!isNumber(left) || !isNumber(right)) {
        return std::nullopt;
    }
    const bool leftTypedDecimal = isDecimal(left.type);
    const bool rightTypedDecimal = isDecimal(right.type);
    if (leftTypedDecimal && rightTypedDecimal && left.type != right.type) {
        return std::nullopt;
    }
    if (leftTypedDecimal || rightTypedDecimal) {
        return leftTypedDecimal ? left.type : right.type;
    }
    if (left.sort == Sort::decimal || right.sort == Sort::decimal) {
        return "f64";
    }
    if (!isWritten(left) && !isWritten(right) && left.type != right.type) {
        return std::nullopt;
    }
    const std::string type = !isWritten(left) ? left.type : !isWritten(right) ? right.type : "i64";
    return fitsSign(left, type) && fitsSign(right, type) ? std::optional(type) : std::nullopt;
}

// The type of a power (powers.md): the base's, the exponent of any whole type; a decimal exponent mixes as a sum does.
std::optional<std::string> powerType(const Value& base, const Value& exponent) {
    if (exponent.sort == Sort::whole && isNumber(base)) {
        return !isWritten(base) ? base.type : base.sort == Sort::decimal ? "f64" : "i64";
    }
    return sumType(base, exponent);
}

// A number worked out in its type: an f32's rounded to one.
double workedOut(const std::string& op, double left, double right) {
    if (op == "+") {
        return left + right;
    }
    if (op == "-") {
        return left - right;
    }
    if (op == "*") {
        return left * right;
    }
    if (op == "/") {
        return left / right;
    }
    if (op == "//") {
        return std::floor(left / right);
    }
    if (op == "%") {
        return left - right * std::floor(left / right);
    }
    return std::pow(left, right);
}

struct Number {
    std::string type;
    double value;
};

std::optional<Number> arithmetic(const std::string& op, const Value& left, const Value& right) {
    const std::optional<std::string> type = op == "^" ? powerType(left, right) : sumType(left, right);
    if (!type) {
        return std::nullopt;
    }
    // `/` is always real division.
    const std::string result = op == "/" && !isDecimal(*type) ? "f64" : *type;
    return Number{.type = result, .value = workedOut(op, left.number, right.number)};
}

// `+` is defined for every kind of `Couple`, with a blank (structs.md); every couple here holds 1.0 and 2.5.
bool addsCouples(const std::string& op, const Value& left, const Value& right) {
    return op == "+" && left.type == "Couple[f64]" && right.type == "Couple[f64]";
}

const std::string coupleSum = "Couple(first = 2.0, second = 5.0)";

Answer arithmeticAnswer(const std::string& op, const Value& left, const Value& right) {
    if (addsCouples(op, left, right)) {
        return coupleSum;
    }
    const std::optional<Number> number = arithmetic(op, left, right);
    return number ? std::optional(shown(number->value, number->type)) : std::nullopt;
}

// A whole number gone round into its type.
std::string wrappedShown(double number, const std::string& type) {
    const auto whole = static_cast<long long>(number);
    const auto bits = static_cast<unsigned long long>(whole);
    return type == "i8"    ? std::to_string(static_cast<signed char>(whole))
           : type == "u8"  ? std::to_string(bits % (1ULL << 8))
           : type == "u16" ? std::to_string(bits % (1ULL << 16))
           : type == "u32" ? std::to_string(bits % (1ULL << 32))
           : type == "u64" ? std::to_string(bits)
                           : shown(number, type);
}

// `wrap(left op right)`: as without it, but a written negative number goes round into an unsigned type, except when
// dividing.
Answer wrapAnswer(const std::string& op, const Value& left, const Value& right) {
    const bool goesRound = op == "+" || op == "-" || op == "*";
    if (goesRound && left.sort == Sort::whole && right.sort == Sort::whole && !fitsSign(left, right.type)) {
        return wrappedShown(workedOut(op, left.number, right.number), right.type);
    }
    return arithmeticAnswer(op, left, right);
}

// `x := left` then `x += right`: x keeps its type, so the answer must have it.
Answer changeAnswer(const std::string& op, Value left, const Value& right) {
    if (addsCouples(op, left, right)) {
        return coupleSum;
    }
    if (isNumber(left) && isWritten(left)) {
        left.type = left.sort == Sort::decimal ? "f64" : "i64";
    }
    const std::optional<Number> number = arithmetic(op, left, right);
    return number && number->type == left.type ? std::optional(shown(number->value, number->type)) : std::nullopt;
}

// Every struct's value, by its type.
Answer shownStruct(const Value& value) {
    return value.type == "Spot" ? "Spot(x = 1, y = 2.5)" : "Couple(first = 1.0, second = 2.5)";
}

// Numbers of any two types compare by their true values (comparisons.md); bools, tuples and structs only as equal or
// not. Every bool here is true, and every tuple, and every struct of one type, the same.
Answer comparison(const std::string& op, const Value& left, const Value& right) {
    const bool equality = op == "==" || op == "!=";
    if (equality && left.sort == right.sort &&
        (left.sort == Sort::boolean || left.sort == Sort::tuple ||
         (left.sort == Sort::structure && left.type == right.type))) {
        return shownBool(op == "==");
    }
    if (!isNumber(left) || !isNumber(right)) {
        return std::nullopt;
    }
    const double a = left.number;
    const double b = right.number;
    return shownBool(op == "=="   ? a == b
                     : op == "!=" ? a != b
                     : op == "<"  ? a < b
                     : op == "<=" ? a <= b
                     : op == ">"  ? a > b
                                  : a >= b);
}

// Every interval here is 0 to 5, every range 0, 3, 6.
Answer membership(const Value& left, const Value& right) {
    if (!isNumber(left) || (right.sort != Sort::interval && right.sort != Sort::range)) {
        return std::nullopt;
    }
    const double x = left.number;
    return shownBool(right.sort == Sort::interval ? x >= 0 && x <= 5 : x == 0 || x == 3 || x == 6);
}

// `clamp(left, right)`, the number and the interval's ends mixing as a sum's sides do (maths.md).
Answer clampToInterval(const Value& left, const Value& right) {
    if (right.sort != Sort::interval) {
        return std::nullopt;
    }
    const bool decimals = right.type == "Interval[f64]";
    const Value end = {.code = "",
                       .sort = decimals ? Sort::decimal : Sort::whole,
                       .type = isWritten(right) ? ""
                               : decimals       ? "f64"
                                                : "i64",
                       .number = 5};
    const std::optional<std::string> type = sumType(left, end);
    return type ? std::optional(shown(std::clamp(left.number, 0.0, 5.0), *type)) : std::nullopt;
}

// `if c then left else right`: numbers share the type of their sum, whichever is chosen; other sides are of one type.
Answer choiceAnswer(const Value& left, const Value& right, bool first) {
    if (left.sort == right.sort && left.sort == Sort::boolean) {
        return "true";
    }
    if (left.sort == right.sort && left.sort == Sort::tuple) {
        return "(1, 2.5)";
    }
    if (left.sort == right.sort && left.sort == Sort::structure && left.type == right.type) {
        return shownStruct(left);
    }
    const std::optional<std::string> type = sumType(left, right);
    return type ? std::optional(shown(first ? left.number : right.number, *type)) : std::nullopt;
}

std::string changeLine(const std::string& op, const Value& left, const Value& right, std::size_t id) {
    return std::format("x{0} := {1}\nx{0} {2}= {3}\nprint(x{0})\n", id, left.code, op, right.code);
}

// Every operation on two values.
void addPair(std::vector<Case>& cases, const Value& left, const Value& right) {
    const auto add = [&](const std::string& code, const Answer& answer) {
        cases.push_back({.code = std::format("print({})\n", code), .answer = answer});
    };
    for (const std::string op : {"+", "-", "*", "/", "//", "%", "^"}) {
        add(std::format("{} {} {}", left.code, op, right.code), arithmeticAnswer(op, left, right));
        add(std::format("wrap({} {} {})", left.code, op, right.code), wrapAnswer(op, left, right));
        if (op != "^") {
            cases.push_back(
                {.code = changeLine(op, left, right, cases.size()), .answer = changeAnswer(op, left, right)});
        }
    }
    for (const std::string op : {"==", "!=", "<", "<=", ">", ">="}) {
        add(std::format("{} {} {}", left.code, op, right.code), comparison(op, left, right));
    }
    const bool bools = left.sort == Sort::boolean && right.sort == Sort::boolean;
    add(std::format("{} and {}", left.code, right.code), bools ? Answer("true") : std::nullopt);
    add(std::format("{} or {}", left.code, right.code), bools ? Answer("true") : std::nullopt);
    add(std::format("{} in {}", left.code, right.code), membership(left, right));

    for (const bool first : {true, false}) {
        add(std::format("if {} then {} else {}", first, left.code, right.code), choiceAnswer(left, right, first));
    }

    const std::optional<std::string> type = sumType(left, right);
    add(std::format("4 in {} .. {}", right.code, left.code), type ? shownBool(left.number >= 4) : std::nullopt);
    const bool wholes = left.sort == Sort::whole && right.sort == Sort::whole;
    add(std::format("3 in 0 .. {} by {}", left.code, right.code), wholes ? shownBool(left.number >= 3) : std::nullopt);

    add(std::format("fastPower({}, {})", left.code, right.code),
        right.sort == Sort::whole ? arithmeticAnswer("^", left, right) : std::nullopt);
    add(std::format("clamp({}, 0 .. {})", left.code, right.code),
        type ? std::optional(shown(std::clamp(left.number, 0.0, right.number), *type)) : std::nullopt);
    add(std::format("clamp({}, {})", left.code, right.code), clampToInterval(left, right));
}

// Whether `x: type = value` is allowed: its own type, a decimal for a whole number, or one a written value can take.
// take.
bool mayBecome(const Value& value, const std::string& type) {
    if (value.sort == Sort::notAValue) {
        return false;
    }
    if (!isWritten(value)) {
        return value.type == type || (value.sort == Sort::whole && isDecimal(type));
    }
    switch (value.sort) {
    case Sort::whole:
        return (isDecimal(type) || type.starts_with("i") || isUnsigned(type)) && fitsSign(value, type);
    case Sort::decimal:
        return isDecimal(type);
    default:
        return type.starts_with("Interval[");
    }
}

// Every operation on one value.
void addSingle(std::vector<Case>& cases, const Value& value) {
    const auto add = [&](const std::string& code, const Answer& answer) {
        cases.push_back({.code = code, .answer = answer});
    };
    const bool isBool = value.sort == Sort::boolean;
    const std::string ownType = !isWritten(value) ? value.type : value.sort == Sort::decimal ? "f64" : "i64";
    const Answer asNumber = isNumber(value) ? Answer(shown(value.number, ownType)) : std::nullopt;
    add(std::format("print({})\n", value.code), isBool                          ? Answer("true")
                                                : value.sort == Sort::tuple     ? Answer("(1, 2.5)")
                                                : value.sort == Sort::structure ? shownStruct(value)
                                                                                : asNumber);
    // Handed to a `mut` parameter by its address, read and written there.
    add(std::format("x{0} := {1}\nkept(x{0})\nprint(x{0})\n", cases.size(), value.code), cases.back().answer);
    add(std::format("print(-{})\n", value.code),
        isNumber(value) && !isUnsigned(value.type) ? Answer(shown(-value.number, ownType)) : std::nullopt);
    add(std::format("print(wrap({}))\n", value.code), cases[cases.size() - 3].answer);
    add(std::format("print(not {})\n", value.code), isBool ? Answer("false") : std::nullopt);
    add(std::format("if {} then print(1)\n", value.code), isBool ? Answer("1") : std::nullopt);
    add(std::format("print({}[0])\n", value.code), value.sort == Sort::tuple ? Answer("1") : std::nullopt);

    // Fitting an interface asking for an operator, exactly where the operator itself gives that type.
    const auto addFit = [&](const std::string& function, bool fits) {
        add(std::format("{}({})\n", function, value.code), fits ? Answer("1") : std::nullopt);
    };
    Value own = value;
    own.type = ownType;
    const auto gives = [&](const std::string& op, const std::string& type) {
        const std::optional<Number> number = arithmetic(op, own, own);
        return number && number->type == type;
    };
    addFit("adds", gives("+", ownType) || addsCouples("+", value, value));
    addFit("divides", gives("/", "f64"));
    addFit("powers", gives("^", ownType));
    addFit("meetsDecimal", isNumber(value) && ownType != "f32");
    addFit("negates", isNumber(value) && !isUnsigned(value.type));
    addFit("takesWhole", isNumber(value));
    addFit("takesDecimal", isNumber(value) && isDecimal(ownType));
    addFit("compares", comparison("==", own, own).has_value());
    addFit("ordered", comparison("<", own, own).has_value());
    addFit("atMost", comparison("<=", own, own).has_value());

    const bool loops = value.sort == Sort::range || (value.sort == Sort::interval && value.type != "Interval[f64]");
    const std::size_t id = cases.size();
    add(std::format("x{0} := 0\nfor _ in {1} do x{0} += 1\nprint(x{0})\n", id, value.code),
        loops ? Answer(value.sort == Sort::range ? "3" : "6") : std::nullopt);

    const std::string decimalType = value.type == "f32" ? "f32" : "f64";
    const auto addDecimal = [&](const std::string& name, double answer) {
        add(std::format("print({}({}))\n", name, value.code),
            isNumber(value) ? Answer(shown(answer, decimalType)) : std::nullopt);
    };
    addDecimal("sqrt", std::sqrt(value.number));
    addDecimal("sin", std::sin(value.number));
    addDecimal("cos", std::cos(value.number));
    for (const std::string name : {"floor", "round", "trunc"}) {
        add(std::format("print({}({}))\n", name, value.code),
            isNumber(value) ? Answer(shown(value.number, "i64")) : std::nullopt);
    }

    std::vector<std::string> types = signedTypes;
    types.insert(types.end(), unsignedTypes.begin(), unsignedTypes.end());
    types.insert(types.end(), decimalTypes.begin(), decimalTypes.end());
    for (const std::string& type : types) {
        add(std::format("print(wrap({} -> {}))\n", value.code, type),
            isDecimal(type) && isNumber(value) ? Answer(shown(value.number, type))
            : value.sort == Sort::whole        ? Answer(wrappedShown(value.number, type))
                                               : std::nullopt);
        // A typed negative number stops the program instead, which has tests of its own.
        if (value.number < 0 && !isWritten(value) && isUnsigned(type)) {
            continue;
        }
        const bool allowed = isDecimal(type) ? isNumber(value) : value.sort == Sort::whole && fitsSign(value, type);
        add(std::format("print({} -> {})\n", value.code, type),
            allowed ? Answer(shown(value.number, type)) : std::nullopt);
    }
    for (const std::string type :
         {"bool", "Interval[i64]", "Interval[f64]", "Range[i64]", "(i64, f64)", "Spot", "Couple[f64]"}) {
        add(std::format("{} -> {}\n", value.code, type), std::nullopt);
        types.push_back(type);
    }
    for (const std::string& type : types) {
        add(std::format("x{}: {} = {}\nprint(1)\n", cases.size(), type, value.code),
            mayBecome(value, type) ? Answer("1") : std::nullopt);
    }
}

// The values every line may use, defined first. Consts are worked out while compiling, variables as the program runs.
struct Values {
    std::string setup = R"(double(x: i64) := 2 * x
quiet() := print(0)
kept(x: mut) := x = x
Adds := interface
    (a: ThisType) + (b: ThisType) -> ThisType
Divides := interface
    (a: ThisType) / (b: ThisType) -> f64
Powers := interface
    (a: ThisType) ^ (b: ThisType) -> ThisType
MeetsDecimal := interface
    (k: f64) * (a: ThisType) -> f64
Negates := interface
    -(a: ThisType) -> ThisType
Compares := interface
    (a: ThisType) == (b: ThisType) -> bool
AtMost := interface
    (a: ThisType) <= (b: ThisType) -> bool
WrittenWhole := interface
    writtenWhole -> ThisType
WrittenDecimal := interface
    writtenDecimal -> ThisType
takesWhole(x: WrittenWhole) := print(1)
takesDecimal(x: WrittenDecimal) := print(1)
adds(x: Adds) := print(1)
divides(x: Divides) := print(1)
powers(x: Powers) := print(1)
meetsDecimal(x: MeetsDecimal) := print(1)
negates(x: Negates) := print(1)
compares(x: Compares) := print(1)
ordered(x: Ordered) := print(1)
atMost(x: AtMost) := print(1)
Spot := struct
    x: i64
    y: f64
Couple[T] := struct
    first: T
    second: T
[T: Adds](a: Couple[T]) + (b: Couple[T]) := Couple(a.first + b.first, a.second + b.second)
)";
    std::vector<Value> left;
    std::vector<Value> right;
};

Values valuesWith(const std::string& keyword) {
    Values values;
    const auto addNumber = [&](std::vector<Value>& side, const std::string& type, int number) {
        const std::string name = std::format("{}{}{}", number < 0 ? "minus" : "plus", std::abs(number), type);
        values.setup += std::format("{}{}: {} = {}\n", keyword, name, type, number);
        side.push_back({.code = name,
                        .sort = isDecimal(type) ? Sort::decimal : Sort::whole,
                        .type = type,
                        .number = static_cast<double>(number)});
    };
    for (const std::vector<std::string>& types : {signedTypes, unsignedTypes, decimalTypes}) {
        for (const std::string& type : types) {
            addNumber(values.left, type, 5);
            addNumber(values.right, type, 3);
            if (!isUnsigned(type)) {
                addNumber(values.left, type, -5);
            }
        }
    }
    values.left.insert(values.left.end(), {{.code = "5", .sort = Sort::whole, .number = 5},
                                           {.code = "(-5)", .sort = Sort::whole, .number = -5},
                                           {.code = "5.0", .sort = Sort::decimal, .number = 5},
                                           {.code = "(-5.0)", .sort = Sort::decimal, .number = -5}});
    values.right.insert(values.right.end(), {{.code = "3", .sort = Sort::whole, .number = 3},
                                             {.code = "3.0", .sort = Sort::decimal, .number = 3}});

    values.setup += keyword + "yes := true\nwholes := 0 .. 5\ndecimals := 0.0 .. 5.0\nthrees := 0 .. 6 by 3\n";
    values.setup += "pair := (1, 2.5)\nspot := Spot(1, 2.5)\ncouple := Couple(1, 2.5)\nsame := x => x\n";
    const std::vector<Value> others = {{.code = "yes", .sort = Sort::boolean, .type = "bool"},
                                       {.code = "true", .sort = Sort::boolean, .type = "bool"},
                                       {.code = "wholes", .sort = Sort::interval, .type = "Interval[i64]"},
                                       {.code = "decimals", .sort = Sort::interval, .type = "Interval[f64]"},
                                       {.code = "(0 .. 5)", .sort = Sort::interval},
                                       {.code = "threes", .sort = Sort::range, .type = "Range[i64]"},
                                       {.code = "(0 .. 6 by 3)", .sort = Sort::range, .type = "Range[i64]"},
                                       {.code = "pair", .sort = Sort::tuple, .type = "(i64, f64)"},
                                       {.code = "(1, 2.5)", .sort = Sort::tuple, .type = "(i64, f64)"},
                                       {.code = "spot", .sort = Sort::structure, .type = "Spot"},
                                       {.code = "Spot(1, 2.5)", .sort = Sort::structure, .type = "Spot"},
                                       {.code = "Spot", .sort = Sort::notAValue},
                                       {.code = "couple", .sort = Sort::structure, .type = "Couple[f64]"},
                                       {.code = "Couple[f64](1, 2.5)", .sort = Sort::structure, .type = "Couple[f64]"},
                                       {.code = "Couple(1, 2.5)", .sort = Sort::structure, .type = "Couple[f64]"},
                                       {.code = "Couple", .sort = Sort::notAValue},
                                       {.code = "double", .sort = Sort::notAValue},
                                       {.code = "quiet()", .sort = Sort::notAValue},
                                       {.code = "print", .sort = Sort::notAValue},
                                       {.code = "sqrt", .sort = Sort::notAValue},
                                       // A function as a value: nothing but a call takes it.
                                       {.code = "same", .sort = Sort::notAValue},
                                       {.code = "(x => 5)", .sort = Sort::notAValue},
                                       {.code = "i64", .sort = Sort::notAValue},
                                       {.code = "Interval", .sort = Sort::notAValue}};
    values.left.insert(values.left.end(), others.begin(), others.end());
    values.right.insert(values.right.end(), others.begin(), others.end());
    return values;
}

std::string joined(const std::string& setup, std::span<const Case> cases) {
    std::string text = setup;
    for (const Case& one : cases) {
        text += one.code;
    }
    return text;
}

// Whether the checker refuses each case, all checked as one file, as a message names its line; none if it crashes.
std::optional<std::vector<bool>> refusedCases(const std::string& setup, std::span<const Case> cases) try {
    std::vector<std::size_t> caseOfLine(static_cast<std::size_t>(std::ranges::count(setup, '\n')), cases.size());
    for (std::size_t index = 0; index < cases.size(); ++index) {
        caseOfLine.insert(caseOfLine.end(), static_cast<std::size_t>(std::ranges::count(cases[index].code, '\n')),
                          index);
    }
    // One more, for a mistake in the setup itself.
    std::vector<bool> refused(cases.size() + 1, false);
    const auto front = runFrontEnd(joined(setup, cases));
    for (const diagnostics::Diagnostic& message : front->collector.sorted()) {
        if (diagnostics::severity(message.kind) == diagnostics::Severity::error) {
            refused[caseOfLine[front->files.locate(message.span->start).line - 1]] = true;
        }
    }
    return refused;
} catch (const std::exception&) {
    return std::nullopt;
}

ProgramRun runCases(const std::filesystem::path& folder, const std::string& setup, std::span<const Case> cases,
                    int optimize) {
    std::ofstream(folder / "cases.car", std::ios::binary) << joined(setup, cases);
    return runCaracal(folder, std::format(L"run cases.car --set timeout=4 --set optimize={}", optimize));
}

// One case that fails by itself, found by halving, so a crash among thousands of lines names its line.
std::string oneFailing(std::span<const Case> cases, const std::function<bool(std::span<const Case>)>& fails) {
    while (cases.size() > 1) {
        const std::span<const Case> firstHalf = cases.first(cases.size() / 2);
        cases = fails(firstHalf) ? firstHalf : cases.subspan(cases.size() / 2);
    }
    return fails(cases) ? cases.front().code : "only all the lines together: ";
}

// A run's first error, past its warnings.
std::string firstError(const std::string& errors) {
    const std::size_t start = std::min(errors.find("error"), errors.size());
    return errors.substr(start, errors.find('\n', start) - start);
}

Lines linesOf(const std::string& text) {
    Lines lines;
    for (std::size_t start = 0; start < text.size();) {
        const std::size_t end = std::min(text.find('\n', start), text.size());
        lines.push_back(text.substr(start, end - start));
        start = end + 1;
    }
    return lines;
}

void checkEveryCase(const std::string& name, const std::string& setup, const std::vector<Case>& cases) {
    const std::optional<std::vector<bool>> refused = refusedCases(setup, cases);
    if (!refused) {
        const auto crashes = [&](std::span<const Case> some) { return !refusedCases(setup, some); };
        CHECK_EQUAL("the checker crashes on: " + oneFailing(cases, crashes), "");
        return;
    }
    REQUIRE(!refused->back());
    Lines wrong;
    std::vector<Case> accepted;
    for (std::size_t index = 0; index < cases.size(); ++index) {
        const Case& one = cases[index];
        if ((*refused)[index] == one.answer.has_value()) {
            wrong.push_back(((*refused)[index] ? "refused: " : "not refused: ") + one.code);
        } else if (one.answer) {
            accepted.push_back(one);
        }
    }
    const std::filesystem::path folder = freshFolder(name);
    for (const int optimize : {0, 2}) {
        const ProgramRun run = runCases(folder, setup, accepted, optimize);
        if (run.exitCode != 0) {
            const auto fails = [&](std::span<const Case> some) {
                return runCases(folder, setup, some, optimize).exitCode != 0;
            };
            wrong.push_back(std::format("exit code {} at -O{}: {}{}", run.exitCode, optimize,
                                        oneFailing(accepted, fails), firstError(run.errors)));
            continue;
        }
        const Lines printed = linesOf(run.output);
        REQUIRE_EQUAL(printed.size(), accepted.size());
        for (std::size_t index = 0; index < accepted.size(); ++index) {
            if (printed[index] != *accepted[index].answer) {
                wrong.push_back(std::format("{} at -O{}, not {}: {}", printed[index], optimize, *accepted[index].answer,
                                            accepted[index].code));
            }
        }
    }
    const std::size_t count = wrong.size();
    wrong.resize(std::min<std::size_t>(count, 60));
    CHECK_EQUAL(wrong, Lines{});
    CHECK_EQUAL(count, 0);
}

std::vector<Case> pairCases(const Values& values) {
    std::vector<Case> cases;
    for (const Value& left : values.left) {
        for (const Value& right : values.right) {
            addPair(cases, left, right);
        }
    }
    return cases;
}

std::vector<Case> singleCases(const Values& values) {
    std::vector<Case> cases;
    for (const Value& value : values.left) {
        addSingle(cases, value);
    }
    return cases;
}

} // namespace

TEST(everyOperationOnEveryTypeOfVariable) {
    const Values values = valuesWith("");
    checkEveryCase("every_type_variables", values.setup, pairCases(values));
}

TEST(everyOperationOnEveryTypeOfConst) {
    const Values values = valuesWith("const ");
    checkEveryCase("every_type_consts", values.setup, pairCases(values));
}

TEST(everyOperationOnOneValueOfEveryType) {
    const Values variables = valuesWith("");
    checkEveryCase("every_type_single", variables.setup, singleCases(variables));
    const Values consts = valuesWith("const ");
    checkEveryCase("every_type_single_const", consts.setup, singleCases(consts));
}
