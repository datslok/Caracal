#pragma once

#include "base/index.h"
#include "base/interner.h"
#include "base/position.h"
#include "program/types.h"
#include "runtime/runtime.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace program {

/*
 * The checked program as plain data (docs/LAYOUT.md): what the checker found, which lowering turns into LLVM's code
 * (docs/architecture/program.md). Each function's body is a flat run of instructions, its blocks marked by start and
 * end instructions as WebAssembly's are, so lowering reads it front to back with a stack and never recurses. An
 * instruction that gives a value is named by its index in its function; its operands are earlier instructions. Locals
 * too are numbered in their function.
 */
using InstructionId = base::Index<struct InstructionTag>;
using LocalId = base::Index<struct LocalTag>;
using FunctionId = base::Index<struct FunctionTag>;
using IntegerId = base::Index<struct IntegerTag>;
using DecimalId = base::Index<struct DecimalTag>;

// `print`'s options (docs/design/numbers.md), each from 0 to a most of its own.
enum class PrintOption : std::uint8_t { decimals, width, all, aligned };

constexpr int mostOf(PrintOption option) {
    return option == PrintOption::decimals ? runtime::mostDecimals : runtime::mostWidth;
}

// How a print instruction lays its value out: the options' values, each from an Op::printOption, and the character
// after it.
struct PrintStyle {
    std::optional<InstructionId> decimals = std::nullopt;
    std::optional<InstructionId> width = std::nullopt;
    // A bool: a list past 1000 elements prints whole rather than as a summary (docs/design/list-printing.md).
    std::optional<InstructionId> all = std::nullopt;
    // A bool: a list of lists of numbers prints a row a line, its columns lined up.
    std::optional<InstructionId> aligned = std::nullopt;
    char ending = '\n';
};

// What an Op::checkApart says when it stops the program: the text before a list's position, the position, if known,
// and the text after it.
struct ApartCheck {
    std::string before;
    std::optional<InstructionId> position = std::nullopt;
    std::string after = {};
};

// What an Op::checkLengthsMatch says when it stops the program: the text before the one length and between the two, or
// all of it where both lists are empty.
struct LengthCheck {
    std::string before;
    std::string between;
    std::string empty;
};

// What an Op::checkRowsMatch says when it stops the program, its texts standing round the steps to the two rows,
// `[1][0]`: `before` steps `leftCount` length `between` steps `rightCount` length; or, where both rows are empty,
// `before` steps `emptyBetween` steps `emptyAfter`, the second steps left out with an empty `emptyAfter`: a list beside
// itself.
struct RowCheck {
    std::string before;
    std::string leftCount;
    std::string between;
    std::string rightCount;
    std::string emptyBetween;
    std::string emptyAfter;
};

// That a look an `if` picked lies where this side put it: both by their local's number.
struct SideRan {
    std::uint32_t picked;
    std::uint32_t side;

    bool operator==(const SideRan&) const = default;
};

// Where in a list something lies: an element, `u[i]`; one of a window, `part[i]`; or all of a window, `part`, with no
// position. Each window by its interval, the next one lying in it.
struct ElementsAt {
    std::vector<InstructionId> windows = {};
    std::optional<InstructionId> position = std::nullopt;

    bool operator==(const ElementsAt&) const = default;
};

// A step from a value to what is inside it: the part of this number, or elements of a list. All of a window stands for
// any one of its elements, only parts of one coming after it.
struct PlaceStep {
    std::uint32_t part = 0;
    std::optional<ElementsAt> elements = std::nullopt;

    bool operator==(const PlaceStep&) const = default;
};

// That what a call gave back, the look `look`, lies where these steps lead from `variable`.
struct GivenLiesAt {
    LocalId look;
    LocalId variable;
    std::vector<PlaceStep> steps;
    // Of what may be a window into the list there: that these elements of it, and these of the list, share one; all of
    // either where neither a window nor a position is named.
    std::optional<std::pair<ElementsAt, ElementsAt>> elements = std::nullopt;

    bool operator==(const GivenLiesAt&) const = default;
};

// An Op::checkNameKept: a change under a plain name, `ships[j].fuel = 99` after `a := ships[i]`, that meets it where
// each side ran, each pair shares an element, and what a call gave back lies there. Needed only if the name is
// read later, known once the body is finished.
struct NameCheck {
    std::vector<SideRan> sides;
    std::vector<std::pair<ElementsAt, ElementsAt>> positions;
    std::optional<GivenLiesAt> given = std::nullopt;
    ApartCheck said = {};
    bool isNeeded = false;
};

// What an Op::tradePlaces or Op::tradeWindows exchanges, each place an addressOf or a window, in the line's order.
struct Trade {
    std::vector<InstructionId> places;
    // For each place, the number of the one whose old contents it gets.
    std::vector<std::uint32_t> takes;
    // Two of them, the program stopping where they meet as said below.
    struct Stop {
        std::uint32_t first;
        std::uint32_t second;
        std::string said;
        base::Position at;
    };
    // Two each keeping what the line gives it, as no later one is the same place, yet taking from one place: its
    // contents would be wanted twice.
    std::vector<Stop> stops = {};
    // Two windows sharing elements, yet not all of them.
    std::vector<Stop> overlaps = {};
};

// The built-in maths functions an Op::maths computes (docs/design/maths.md).
enum class MathsFunction : std::uint8_t {
    // Exact by IEEE; nan for a negative.
    squareRoot,
    // Correctly rounded, by the runtime's LLVM libc (the user's choice).
    sine,
    cosine,
    // To an i64: down, to the nearest (a tie to the even one), toward 0. One that doesn't fit, nan among them, stops
    // the program at `at`.
    floor,
    round,
    truncate,
    // `first`, a decimal, to the power `third`, of any whole type, by repeated squaring: may be a few last digits off
    // (the user's choice). A whole number's power is Op::power.
    fastPower,
    // `first` kept inside the interval `third`, of its type or whole ends meeting a decimal; a left-out end gives the
    // nearest number of the type inside; an empty interval stops the program at `at` (the user's choices).
    clamp,
};

enum class Op : std::uint8_t {
    // Values. `first` is the IntegerId or DecimalId; a whole number's bits are cut to the instruction's type, so a u64
    // above the largest int64 is kept as its bits.
    integer,
    decimal,
    // `first` is the local.
    readLocal,
    // Moves a list, or a tuple or struct holding some, out of the local `first`, giving it and leaving empty lists
    // without room, so freeing those does nothing (docs/design/memory.md). Only ever the value of what keeps it: a
    // writeLocal or writePlace, or a list, tuple or struct it is moved into.
    takeLocal,
    // The same out of a part of the local `first`, `second` the part's place in Program::paths.
    takePlace,
    // The list `first` without its room, as a function gives back one it was given: where it goes it frees nothing
    // (docs/architecture/returned-lists.md).
    giveLook,
    // The list `first`, which a return gives; if it is the one in the local `second`, or in its part at the path
    // `third`, that one is left without room, and it is the caller's. Of a struct or tuple holding lists, `first` is
    // where it lies, and so is what this gives: if that is the local, or that part, it is moved to the place the caller
    // keeps for a new one.
    handOver,
    // `first` is the local, `second` the value; gives nothing.
    writeLocal,
    // A part of a local's tuple or struct, read and written where it lies, so its cost grows with the part: `first` is
    // the local, `second` the part's place in Program::paths; the instruction's type is the part's.
    readPlace,
    // `first` is the local, `second` the value, `third` the part's place in Program::paths; gives nothing. The lists
    // lying there before are freed.
    writePlace,
    // Where a local or a part of it is, as readPlace names it, for a `mut` parameter: only ever a call's argument, what
    // checkApart compares, the list a part given to the call lies in too, and what tradePlaces exchanges. The
    // instruction's type is what lies there.
    addressOf,
    // Stops the program at `at` if the two places `first` and `second`, each an addressOf made for one call or line,
    // are the
    // same or
    // one lies in the other; `third` is the message in Program::apartChecks. Gives nothing.
    checkApart,
    // Stops the program at `at` if the lists `first` and `second`, a window at least, hold one element: compared by
    // where their elements lie, so an empty one meets none. Beside a window, one may be an addressOf one of its
    // elements' type, a place it may hold. `third` is the message in Program::apartChecks.
    checkWindowsApart,
    // Stops the program at `at`, before a change, if it is to what a plain name read later looks at: `first` is its
    // place in Program::nameChecks. Nothing where that isn't needed. Gives nothing.
    checkNameKept,
    // The places of Program::trades' `first` exchange what they hold, all read before any is written: no list is copied
    // or freed. Gives nothing.
    tradePlaces,
    // The windows of Program::trades' `first` exchange their elements, position by position, as if all were read before
    // any is written: nothing is copied to a list or freed. One taking from a window of another length stops the
    // program at `at`, the `=`. Gives nothing.
    tradeWindows,
    // Arithmetic on two values of the instruction's type, `first` and `second`. On whole numbers, a result that doesn't
    // fit and a whole zero divisor stop the program, at `at` (docs/design/numbers.md).
    add,
    subtract,
    multiply,
    // Real division: an f64 from two whole numbers of one type, or the decimals' own type (docs/design/numbers.md).
    divide,
    // Rounds down, as Python's `//`.
    floorDivide,
    // Takes the sign of the divisor, as Python's `%`, so `(a // b) * b + a % b == a`.
    remainder,
    // `first` to the power `second` (docs/design/powers.md): `first` of the instruction's type,
    // `second` of it or of any whole type. A whole number's negative power, or a result that doesn't fit, stops the
    // program, at `at`.
    power,
    // `first`, of the instruction's type.
    negate,
    // `first` as the instruction's type, another number type (docs/design/numbers.md): between whole types the
    // value kept, stopping the program at `at` if it doesn't fit; to a decimal type the nearest decimal.
    convert,
    // Comparisons of `first` and `second`, both of one type, or whole numbers of any two, or a whole number and a
    // decimal, compared by their true values (docs/design/comparisons.md); the instruction's type is boolean.
    equal,
    notEqual,
    less,
    lessEqual,
    greater,
    greaterEqual,
    // `first`, true or false.
    logicalNot,
    // `and` and `or`, which skip their right side once the left decides: `first` is the left value. The right
    // side's instructions follow, then shortCircuitEnd, whose `first` is the right value and which gives the result.
    andStart,
    orStart,
    shortCircuitEnd,
    // `if c then a else b`: choiceStart (`first` the condition), `a`'s instructions, choiceElse, `b`'s, choiceFirst,
    // what
    // turns `a` into the type they share, then choiceEnd, `first` and `second` the two values, which gives the chosen
    // one. After choiceFirst the code goes on where `a`'s stopped: that type is known only once `b` is checked.
    choiceStart,
    choiceElse,
    choiceFirst,
    choiceEnd,
    // `first` is the FunctionId, `second` where its arguments start in Program::arguments; as many as it has
    // parameters.
    call,
    // `first` is the value, `second` its style's place in Program::printStyles counted from 1, or 0 for a line of its
    // own with no options; gives nothing.
    print,
    // A struct's check (docs/design/checks.md): `first`, a bool, must be true, else the program stops at `at`, the
    // condition, telling Program::checkTexts[`second`]; gives nothing.
    checkHolds,
    // `first`, a whole number of any type, as the PrintOption `second`, an i64; out of its range it stops the program
    // at `at`.
    printOption,
    // A built-in maths function, `second` the MathsFunction, of `first`, a decimal; the instruction's type is the
    // answer's (docs/design/maths.md).
    maths,
    // One of the runtime's functions for a window on the screen, `second` its place in windowFunctions
    // (program/window_functions.h); its arguments start at `first` in Program::arguments, as many as it has parameters.
    windowFunction,
    // An interval (docs/design/intervals.md) of its ends `first` and `second`, values of its element type, with
    // `openStart` and `openEnd` kept in it, as a variable may hold any of the four forms.
    makeInterval,
    // An end of the interval `first` as written, a left-out one too: its start where `second` is 0, its end where 1;
    // the instruction's type is the ends'.
    intervalEnd,
    // `first`, a number of any type, in the interval `second`: compared with each end by true value, strictly at a
    // left-out end (docs/design/comparisons.md); the instruction's type is boolean.
    inInterval,
    // A range of the interval `first` and the step `second`, a whole number of any type taken by its true value;
    // stops the program if the step is 0, at `at`, the `by`.
    makeRange,
    // `first`, a number of any type, a point of the range `second`, by true value; the instruction's type is boolean.
    inRange,
    // A tuple or struct of the instruction's type (docs/design/tuples.md): its parts' values start at `first` in
    // Program::arguments, as many as the type has parts. With `second` 1 it only looks at the lists in them, which
    // stay their owner's: a variable's tuple given to a call with a number in it made a decimal.
    makeTuple,
    // Part `second` of the tuple or struct `first`, a value not in a local, counted from 0; the instruction's type is
    // the part's.
    tuplePart,
    // A list of the instruction's type (docs/design/lists.md): its elements' values start at `first` in
    // Program::arguments, `second` of them; its block comes from the program's heap, made at `at`, the `[`.
    makeList,
    // `xs.copy()`: another list with the elements of the list `first`, in a block of its own made at `at`, every list
    // inside copied too. Of a tuple or struct holding lists: another, each of its lists copied so. Of a small value:
    // the same value, no longer the place it was read from.
    copyList,
    // How many elements the list `first` holds, an i64.
    listLength,
    // Whether the lists `first` and `second`, equally long and of one element type, a number or a bool, hold equal
    // elements by `==`; a bool.
    sameNumbers,
    // Whether every element of the list `first` is smaller than, or as small as, its own in the list `second`; lists
    // as sameNumbers takes, of numbers; a bool.
    lessNumbers,
    lessEqualNumbers,
    // Stops the program at `at` if the lists `first` and `second` have different lengths, or are both empty; `third` is
    // the message in Program::lengthChecks. Gives nothing.
    checkLengthsMatch,
    // Stops the program at `at` if two rows inside two lists can't be compared: Program::arguments holds, from `first`,
    // `second` values: a bool, whether there are such rows, their two lengths, and the steps to them, each an i64, -1
    // past the last. `third` is the message in Program::rowChecks. Gives nothing.
    checkRowsMatch,
    // The element of the list `first` at the position `second`, a whole number of any type; one outside the list
    // stops the program at `at`, the `[` (docs/design/errors.md). The instruction's type is the element's.
    listElement,
    // A window into the list `first`, `u[1 .. 3]`: its elements from the interval `second`'s start to its end, a whole
    // number type's, with no room, so it frees nothing (docs/design/intervals.md). Its start may be one past the
    // list's end and its end at -1, for an empty window; any other end outside stops the program at `at`.
    listWindow,
    // `u[1 .. 3] = [7, 8, 9]`: the elements of the list `second` moved into the window `first`, as if copied first when
    // the two overlap (docs/design/intervals.md); its own block then freed, and the window's old elements. Lengths
    // that differ stop the program at `at`, the `=`.
    writeWindow,
    // `u[1 .. 3] = 0`: the value `second`, of the window `first`'s element type and holding no list, written into each
    // of its elements.
    fillWindow,
    // Writes `third` into the list `first` at the position `second`, checked as listElement is, at `at`. A list there
    // is
    // freed, and `third` is the list's from then on, as an element given to makeList or appendToList is.
    setListElement,
    // Makes the local `first` (Local::isLook) the element of the list `second` at the position `third`, where it lies:
    // from here on readPlace, writePlace and addressOf of the local reach into the list. Checked as listElement is, at
    // `at`; gives nothing.
    lookAtElement,
    // Makes the local `first` (Local::isLook) the part of the local `second` at `third`, its place in Program::paths,
    // where it lies; gives nothing.
    lookAtPart,
    // Makes the local `first` (Local::isLook) what the call `second` gave the place of (givesPlace); gives nothing.
    lookAtResult,
    // Where a function gives back a window, what it tells its caller (Function::toldHolders), so the caller can check
    // the structs around the window after changing it; nothing where the function tells nothing. The input it lies in,
    // the parameter `first`.
    tellInput,
    // A struct with checks around it, of the instruction's type, which lies at the addressOf `first`.
    tellHolder,
    // All that the call `first` of the function itself told.
    tellAsCall,
    // The caller's side. Makes the local `first` (Local::isLook) the struct of its type that the call `second` told of;
    // a bool, false if it told of none.
    lookAtHolder,
    // Whether what the call `first` gave lies in its argument `second`, a bool; true where it told nothing.
    liesInInput,
    // Adds `second` at the end of the list in the local `first`, its room doubled first when full, at `at`.
    appendToList,
    // Takes the element at the position `second` out of the list in the local `first` and gives it, a list in it then
    // the value's own. Where the bool `third` is true the later ones move one place down, else the last one fills the
    // gap. Checked as listElement is, at `at`.
    removeFromList,
    // What removeWhere is made of, a position each an i64 that lies in the list. Gives the element at the position
    // `second` of the list in the local `first`, a list in it then the value's own; its place is left to be written
    // over.
    liftFromList,
    // Moves the element at the position `second` of the list in the local `first` to `third`, at or before it.
    moveElementDown,
    // Leaves the list in the local `first` its first `second` elements, the others moved out already. Where it has a
    // type, gives the list in the local `third`, left empty there, the value's own.
    cutList,
    // Gives the list in the local `first` room for `second` elements in all, a whole number of any type; one below 0
    // stops the program at `at`, as does running out of memory.
    reserveList,
    // Empties the list in the local `first`, keeping its room; the lists inside it are freed.
    clearList,
    // Gives the list in the local `first` the smallest block holding its elements, none if empty, at `at`.
    shrinkList,
    // Whether the look `first`, picked by an `if`, lies where the look `second` did, in the branch that ran
    // (Local::pickedAs); a bool. Where it is true, what that branch worked out may be used again.
    isPicked,
    // Blocks. `if`: ifStart (`first` the condition), the instructions, optionally elseStart and more, then ifEnd.
    ifStart,
    elseStart,
    ifEnd,
    // `while`: loopStart, the condition's instructions, exitUnless (`first` the condition), the body, loopEnd.
    loopStart,
    exitUnless,
    loopEnd,
    // `for i in r`: forStart (`first` the local, `second` the interval or range, of whole numbers), the body,
    // loopEnd. The local takes the interval's whole numbers, or the range's points, in order. Over a list, the local
    // takes its elements in order, `third` the i64 local counting their positions; one that is a look
    // (Local::isLook) is each element where it lies.
    forStart,
    // Leave or restart the innermost loop.
    breakLoop,
    continueLoop,
    // `first` is the value, unless the instruction's type is nothing.
    returnValue,
};

// A comparison with its sides swapped: `a < b` is `b > a`.
constexpr Op mirrored(Op comparison) {
    switch (comparison) {
    case Op::less:
        return Op::greater;
    case Op::lessEqual:
        return Op::greaterEqual;
    case Op::greater:
        return Op::less;
    case Op::greaterEqual:
        return Op::lessEqual;
    default:
        return comparison;
    }
}

struct Instruction {
    Op op;
    // The type of the value it gives; nothing for instructions that give none.
    Type type = Type::nothing;
    // On makeInterval: a `<` beside that end leaves it out.
    bool openStart = false;
    bool openEnd = false;
    // Written inside `wrap(...)`: a whole-number sum, power, negation or conversion goes round instead of stopping the
    // program when it doesn't fit (docs/design/wrapping.md).
    bool wraps = false;
    std::uint32_t first = 0;
    std::uint32_t second = 0;
    std::uint32_t third = 0;
    // Where a run-time error points, on arithmetic that can fail: its operator. On a call, the called name, where a
    // run-time error's call stack points (docs/design/errors.md). On a return, the word, for the checker's messages;
    // left out for a one-line body's, which has none.
    base::Position at = {};
};

struct Local {
    // Means nothing for the counter of a `for _ in`, which has no name.
    base::NameId name;
    Type type;
    // The local whose storage it shares: itself, unless it was defined in every branch of an `if` and so lives on
    // after it as one variable (docs/design/syntax.md), when every branch's local shares the first branch's storage.
    LocalId storage;
    // A `mut` parameter: the function is given the caller's own variable, by its address (docs/design/parameters.md).
    bool byAddress = false;
    // A list's element or a variable's part, where it lies, from its lookAtElement, lookAtPart or forStart on; or the
    // name of a look at a field, which no instruction uses.
    bool isLook = false;
    // Named in one branch of an `if`, a look in another at least: the look the name is after the `if`, which lies where
    // this one does if its branch ran (docs/architecture/looks.md). On the local whose storage it is.
    std::optional<LocalId> pickedAs = std::nullopt;

    // Whether what it holds is another's, the caller's or the list's it lies in: a list there is freed where a new one
    // takes its place, not after its last use here.
    bool holdsAnothers() const {
        return byAddress || isLook;
    }
};

struct Function {
    base::NameId name;
    // A method's struct, which the call stack names before it, `Ball.step`.
    std::optional<base::NameId> structName = std::nullopt;
    // An operator's definition has its symbol instead of a name; the call stack shows it as written,
    // `(v: Vec2) * (k: f64)`.
    std::string_view symbol = {};
    // An unnamed function as it is written, `x => x^2`, which the call stack shows.
    std::string written = {};
    // Where it is defined: its name; for the script, its file's first byte.
    base::Position at = {};
    Type returnType = Type::nothing;
    // A copy made for the types a call gave, a parameter's type left out: named with its parameters' types,
    // `double(f64)`, as there may be several of one name (docs/design/functions.md).
    bool namedByTypes = false;
    // A filler of left-out defaults (docs/design/functions.md): always inlined and with no place of its own, so the
    // call stack never shows it; its code takes the place of the call it is inlined into.
    bool fillsDefaults = false;
    // A struct's filler: the lists it is given go into what it builds.
    bool keepsGiven = false;
    // Which of its parameters say `keep`, in its arguments' order: what the caller gives those is the function's
    // own (docs/design/parameters.md). Empty when none does.
    std::vector<bool> keeps = {};
    // The parameters whose lists its result may be, or lie in: those last as long as the result is used.
    std::vector<std::uint32_t> looksInto = {};
    // Its caller changes what it gives back where that lies, `cell(u, 1) = 99`.
    bool givesPlaces = false;
    // Of one giving back windows that change what it was given: the structs with checks that may lie around them inside
    // an input, which it tells its caller of (tellHolder). None where nothing is told.
    std::optional<std::vector<Type>> toldHolders = std::nullopt;
    // Its parameters are its first locals, in order.
    std::uint32_t parameterCount = 0;
    // Its own, numbered from 0, so bodies may be checked in any order, one paused while another is checked
    // (docs/architecture/program.md).
    base::IndexVector<InstructionId, Instruction> instructions = {};
    base::IndexVector<LocalId, Local> locals = {};
};

struct Program {
    base::IndexVector<FunctionId, Function> functions;
    base::IndexVector<IntegerId, std::int64_t> integers;
    base::IndexVector<DecimalId, double> decimals;
    // The types built from others that its values have.
    TypeTable types;
    // Every call's arguments and every tuple's parts, each an instruction's value, in order.
    std::vector<InstructionId> arguments;
    // Where parts lie in a local, for readPlace and writePlace: how many steps, then each step's part, outermost first.
    std::vector<std::uint32_t> paths;
    std::vector<PrintStyle> printStyles;
    // Each struct check's condition as written, `low <= high`, which a failed one shows.
    std::vector<std::string> checkTexts;
    std::vector<LengthCheck> lengthChecks;
    std::vector<RowCheck> rowChecks;
    std::vector<ApartCheck> apartChecks;
    std::vector<NameCheck> nameChecks;
    std::vector<Trade> trades;
    // The script's own lines, run top to bottom when the program starts: a function with no parameters.
    FunctionId script;
};

// Whether it gives back where its result lies: a struct or tuple holding lists that may be one it was given, or what
// its caller changes (docs/architecture/returned-lists.md). Any other list is given back as its three numbers,
// whoever's it is.
inline bool givesPlace(const Program& program, const Function& function) {
    return !function.looksInto.empty() && (function.givesPlaces || !program.types.isList(function.returnType));
}

} // namespace program
