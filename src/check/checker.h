#pragma once

// The checker's insides, shared by its files (docs/architecture/checker.md); check.h is its one entry.

#include "base/big_integer.h"
#include "base/interner.h"
#include "check/broken_types.h"
#include "check/known_values.h"
#include "check/options.h"
#include "check/scopes.h"
#include "check/tree_shape.h"
#include "diagnostics/collector.h"
#include "lex/tokenized_file.h"
#include "parse/parse.h"
#include "program/program.h"
#include "source/source_files.h"

#include <algorithm>
#include <cstdint>
#include <deque>
#include <expected>
#include <functional>
#include <initializer_list>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace check {

// A type read from what is written, or the cause of its not being one: the receipt of the message told.
using TypeRead = std::expected<program::Type, ErrorCause>;

// Where a function's body is in checking: open while checked or paused at a call, until finished.
enum class BodyState : std::uint8_t { unchecked, open, done };

// A blank of a function's, `T` in `sum[T: Adds]`: the type standing for it in the first line, and the interfaces it
// must fit (docs/design/functions.md). A parameter `p: Pair` brings one no line names: `unnamedOf` is that struct.
struct Blank {
    base::NameId name;
    base::Span span;
    program::Type placeholder;
    std::vector<std::uint32_t> interfaces = {};
    std::optional<std::uint32_t> unnamedOf = std::nullopt;
    // A method's own `T`, named as its struct's: a condition is asked for with `where`.
    bool ofStruct = false;
};

// An interface a struct's line says it fits, at its name there. With a `where`, `implements Adds where T: Adds`, only
// the kinds meeting it are promised: `blanks` are the struct's with the line's conditions, the struct with their
// placeholders checked in place of its own (docs/design/structs.md).
struct Implemented {
    std::uint32_t interface;
    base::Span span;
    std::vector<Blank> blanks = {};
};

// One `implements` line: its struct's definition and which of its lines.
struct ImplementsLine {
    std::uint32_t definition;
    std::size_t line;

    auto operator<=>(const ImplementsLine&) const = default;
};

// The receipt of a message told where something is written, and while it is owed, the promise a call took for it.
struct OwedMessage {
    std::optional<diagnostics::Promise> promise;
    diagnostics::Reported receipt;
};

enum class OperandKind : std::uint8_t;

// What the checker knows of a function's definition, read from its first line; or of a struct's, which is built by the
// rules of a call, its fields the parameters (docs/design/structs.md).
struct FunctionInfo {
    // The struct type it builds; none for a function. It has no body, and no copies but its fillers.
    std::optional<program::Type> builds = std::nullopt;
    // One kind of a struct with blanks, `Pair[f64]`: the struct's definition, whose `builds` is `Pair[T]`, its blanks
    // their placeholders (struct_blanks.cpp).
    std::optional<std::uint32_t> oneKindOf = std::nullopt;
    // A method's struct; its first parameter is `self`, of that type. A struct's methods, in file order.
    std::optional<program::Type> methodOf = std::nullopt;
    std::vector<std::uint32_t> methods = {};
    // A struct's fields written `use motion: Body`, lending theirs, in file order (docs/design/embedding.md).
    std::vector<std::uint32_t> lends = {};
    // A struct's `implements` lines, in file order.
    std::vector<Implemented> implemented = {};
    // A struct's `check` lines, each its checkLine node, in file order; and the copy that runs them, taking the fields
    // as its parameters, called after every build (docs/design/checks.md).
    std::vector<std::uint32_t> checks = {};
    std::optional<std::uint32_t> checkCopy = std::nullopt;
    // An unnamed function, `x => k * x` (function_values.cpp): its first parameter is the function value, holding the
    // variables it kept; the names of those, and the names that keep their meaning, a const's or a `T`. `written` is
    // how a message shows it.
    bool isUnnamed = false;
    std::string written = {};
    std::vector<base::NameId> keptNames = {};
    std::vector<base::Span> keptSpans = {};
    std::vector<std::pair<base::NameId, Binding>> keptMeanings = {};
    // One given back by a generic function, that function's `T`s made other types: the definition it is made from.
    std::optional<std::uint32_t> madeFrom = std::nullopt;
    // An unnamed function's: the copy whose body made it; none for the script's.
    std::optional<std::uint32_t> madeInCopy = std::nullopt;
    // A line of an interface, what it asks for: it has no body and no copies (InterfaceInfo::asked).
    bool isAsked = false;
    // Such a line of a built-in interface, as it would be written; it has no nodes.
    std::string_view builtInLine = {};
    // Such a line asking for a field: `writtenReturnType` is the field's type.
    bool asksField = false;
    // Such a line asking that a written number can be the type: a whole one or a decimal.
    std::optional<OperandKind> asksWritten = std::nullopt;
    // An operator's definition: its symbol, `*`, which `nameSpan` points at; it has no `name` (Context::nameOf).
    std::optional<lex::TokenKind> symbol = std::nullopt;
    // Its statement's nodes: functionStart first, the function node last; structStart and structure for a struct.
    parse::NodeRange nodes;
    // Where its body's nodes begin: a block, or one expression.
    std::uint32_t bodyBegin = 0;
    // Where its first line ends, at the `:=`.
    base::Position bodyStart = {};
    base::NameId name;
    base::Span nameSpan;
    std::vector<base::NameId> parameterNames = {};
    std::vector<base::Span> parameterSpans = {};
    // Each one's name; and whether it is `mut`, given by its address, or `keep`, the function's own once given
    // (docs/design/parameters.md).
    std::vector<lex::TokenIndex> parameterTokens = {};
    std::vector<bool> parameterMuts = {};
    std::vector<bool> parameterKeeps = {};
    // The `slice` of `mut xs: slice List[f64]`: given a list or a slice, whose size stays
    // (docs/design/slices-as-inputs.md).
    std::vector<std::optional<lex::TokenIndex>> parameterSlices = {};
    // Those written `f64*`, their type the list: one thing given counts as a list of it
    // (docs/design/one-or-many.md).
    std::vector<bool> parameterSeveral = {};
    // Each as written; none where it is left out, so each call's argument gives it; nothing where it is wrong.
    std::vector<std::optional<program::Type>> parameterTypes = {};
    // The interface a parameter takes, its type then left out: any argument's that fits (docs/design/interfaces.md).
    std::vector<std::optional<std::uint32_t>> parameterInterfaces = {};
    // The function's type a parameter takes, `f64 -> f64`, its type then left out: any function that fits.
    std::vector<std::optional<program::Type>> parameterSignatures = {};
    // Its blanks, and the types of the parameters holding any, as written, each blank its placeholder: `T`, `Pair[T]`
    // or `(T, T)`. Such a parameter's type is then left out.
    std::vector<Blank> blanks = {};
    std::vector<std::optional<program::Type>> parameterPatterns = {};
    // Its parameters' types when it is checked where it is written: placeholders for those taking an interface or a
    // blank, nothing for one with no type written. Empty for a function asking for nothing (placeholders.cpp).
    std::vector<program::Type> standIns = {};
    // Its copy with those types; and the receipt of a mistake a copy made for such checks told, so the program's
    // copies need not tell it again.
    std::optional<std::uint32_t> writtenCopy = std::nullopt;
    std::optional<diagnostics::Reported> failedWhereWritten = std::nullopt;
    // Each parameter's default's nodes, none where it has none; and the receipt of a mistake checking it at the
    // definition told, so a call leaving it out is accepted in silence (docs/design/functions.md).
    std::vector<std::optional<parse::NodeRange>> defaults = {};
    std::vector<std::optional<diagnostics::Reported>> brokenDefaults = {};
    // A default's own type where it holds no blank's (`1`'s i64), found at the definition: what a struct's `T` is when
    // only left-out defaults hold it, as in `Lone()` (docs/design/functions.md). Empty until the defaults are checked.
    std::vector<std::optional<program::Type>> defaultsAlone = {};
    // The defaults checked where written so far (BodyChecker::checkDefaults); empty before the first.
    std::vector<bool> defaultsChecked = {};
    // A parameter whose name was taken: the receipt of its message, told once by the defaults' check. Empty where that
    // check didn't run, so the body tells it.
    std::vector<std::optional<ErrorCause>> parameterClashes = {};
    // A parameter had a wrong type, or a struct's field couldn't be read: its calls are accepted in silence.
    std::optional<ErrorCause> brokenSignature = std::nullopt;
    // A struct's line that couldn't be read, maybe a field: how many it has, and their names, aren't known.
    std::optional<ErrorCause> unreadMember = std::nullopt;
    bool returnWritten = false;
    // Written `-> look List[f64]`: its calls hold every input the first line allows (docs/design/returned-lists.md).
    bool returnsLook = false;
    // Written `-> mut List[f64]`: the same for its `mut` inputs, and the caller may change what it gives; with
    // `-> mut slice List[f64]`, but not its size (docs/design/given-back-to-change.md).
    bool returnsMut = false;
    bool returnsSlice = false;
    // Written `-> f64*`, its type the list: a `return` of one thing gives a list of it.
    bool returnsSeveral = false;
    // Where the written type begins.
    base::Span returnTypeSpan = {};
    // A broken type when written wrong, holding the cause of the message told.
    std::optional<program::Type> writtenReturnType = std::nullopt;
    // The bindings its name got: false for a second definition of a name.
    bool bound = false;
    // Its copies, in the order made, each a CopyInfo.
    std::vector<std::uint32_t> copies = {};
    // Its fillers (CopyInfo::given), apart: a filler's body is its defaults, never the definition's own.
    std::vector<std::uint32_t> fillers = {};

    // The `slice` the parameter says, if it does.
    std::optional<lex::TokenIndex> sliceOf(std::size_t parameter) const {
        return parameter < parameterSlices.size() ? parameterSlices[parameter] : std::nullopt;
    }

    // Whether it takes one thing or a list of them.
    bool takesSeveral(std::size_t parameter) const {
        return parameter < parameterSeveral.size() && parameterSeveral[parameter];
    }

    // Whether a type is written for it, so its first line says what it takes, never its body.
    bool typeIsWritten(std::size_t parameter) const {
        return parameterTypes[parameter] || parameterPatterns[parameter] || parameterInterfaces[parameter];
    }

    // Whether its first line says it changes a whole list there, never a slice (docs/design/slices-as-inputs.md).
    bool takesOnlyWhole(std::size_t parameter) const {
        return parameterMuts[parameter] && typeIsWritten(parameter) && !sliceOf(parameter);
    }

    // Whether its first line says it gives back a part of what it was given.
    bool returnsPart() const {
        return returnsLook || returnsMut;
    }

    // What it says of what it gives.
    program::GivenBack givenBack() const {
        return returnsSlice  ? program::GivenBack::sliceToChange
               : returnsMut  ? program::GivenBack::toChange
               : returnsLook ? program::GivenBack::look
                             : program::GivenBack::own;
    }

    // Its first line has a mistake, told: the first cause found is kept.
    void breakSignature(ErrorCause cause) {
        brokenSignature = brokenSignature.value_or(cause);
    }
};

// A type standing for any type that fits its interfaces: what it can do, held as a struct's definition is.
struct Placeholder {
    FunctionInfo like;
    std::vector<std::uint32_t> interfaces = {};
    // Blank::unnamedOf and Blank::ofStruct.
    std::optional<std::uint32_t> unnamedOf = std::nullopt;
    bool ofStruct = false;
    // Whether a written number can be one.
    bool takesWhole = false;
    bool takesDecimal = false;
};

// A variable an unnamed function kept, or the part of it the function uses.
struct KeptVariable {
    std::uint32_t local;
    std::vector<std::uint32_t> path;

    bool operator==(const KeptVariable&) const = default;
};

// An interface's definition, and its lines; one with a mistake in them is fitted in silence.
struct InterfaceInfo {
    parse::NodeRange nodes;
    base::NameId name;
    base::Span nameSpan;
    std::vector<FunctionInfo> asked = {};
    std::optional<ErrorCause> brokenBy = std::nullopt;
    bool builtIn = false;
};

// One thing an interface asks for that a type lacks: "it has no `area`", and a hint, or none.
struct Misfit {
    const FunctionInfo* asked;
    std::string why;
    std::string hint = "";
    // What a function's type would have to say it gives instead; `hint` is then when that would do.
    std::optional<program::GivenBack> givenBack = std::nullopt;
    // A function keeping an input only lent to it: the inputs its type would have to say `keep` for.
    std::vector<bool> keeps = {};
    // One changing an input only lent to it: the inputs its type would have to say `mut` for.
    std::vector<bool> muts = {};
    // One taking only whole lists where its type may give a slice: the inputs its type could still say `slice` for;
    // and where its own first line would say it, if it is the file's and its type a list.
    std::optional<std::vector<bool>> slices = std::nullopt;
    std::optional<diagnostics::Help> saySlice = std::nullopt;
    // Only this kind lacks it, `Pair[List[i64]]` where a `Pair[f64]` fits, so it isn't told at an `implements` line.
    bool isOfKind = false;
};

// A method with no type written for an input its interface may give a slice, `mut xs: slice List[f64]`: called with
// these types, its body tells whether it fits, once every body is checked (window_calls.cpp).
struct SliceToldByBody {
    std::uint32_t definition;
    std::vector<program::Type> types;
    std::uint32_t parameter;
    // The interface's input without its `slice`, `mut xs: List[f64]`.
    std::string whole;
};

// Whether a type fits an interface.
struct Fit {
    std::vector<Misfit> misfits = {};
    // Those of its methods that fit only if their bodies keep the size.
    std::vector<SliceToldByBody> toldByBody = {};
    // A copy whose body must be checked first, as its return type is left out.
    std::optional<std::uint32_t> needs = std::nullopt;
    // A mistake already reported, or a type not known here, leaves the answer open: its cause.
    std::optional<ErrorCause> unknown = std::nullopt;

    bool fits() const {
        return misfits.empty() && !needs && !unknown;
    }
};

// Several things asked whether they fit, before a call that tells every mistake: the first that doesn't is kept, but
// one waiting on a body goes before them all, as nothing may still wait once the call tells.
struct FirstMisfit {
    Fit fit = {};

    // Whether the asking stops here, for a body to be checked first.
    bool mustWait(Fit next) {
        if (next.needs || fit.fits()) {
            fit = std::move(next);
        }
        return fit.needs.has_value();
    }
};

// Where a list, or a value holding some, lies: the variable it is in, and the steps leading there, a part's number or
// `anElement` of a list. Which element isn't kept, as it is known only when the program runs, so `grid[1]` and
// `grid[2]` are one place. In a `T`, or a value known only by its interface, it is the step to somewhere inside.
struct ListPlace {
    static constexpr std::uint32_t anElement = std::numeric_limits<std::uint32_t>::max();

    std::uint32_t variable;
    std::vector<std::uint32_t> path = {};

    bool operator==(const ListPlace&) const = default;

    // Whether it lies inside a list.
    bool inList() const {
        return std::ranges::contains(path, anElement);
    }

    // Whether it is the other place, or the other lies inside it.
    bool holds(const ListPlace& other) const {
        return variable == other.variable && startsWith(other.path, path);
    }

    // The same, with no list in between: the other lies among this one's own numbers, not in a block of a list's.
    bool holdsByItself(const ListPlace& other) const {
        return holds(other) && std::ranges::find(other.path.begin() + static_cast<std::ptrdiff_t>(path.size()),
                                                 other.path.end(), anElement) == other.path.end();
    }

    // Whether `path` begins with all of `start`.
    static bool startsWith(std::span<const std::uint32_t> path, std::span<const std::uint32_t> start) {
        return start.size() <= path.size() && std::ranges::equal(start, path.first(start.size()));
    }

    // Whether one path may lead into what the other leads to, `anElement` standing for every position.
    static bool mayMeet(std::span<const std::uint32_t> one, std::span<const std::uint32_t> other) {
        const std::size_t shared = std::min(one.size(), other.size());
        return std::ranges::equal(one.first(shared), other.first(shared), [](std::uint32_t left, std::uint32_t right) {
            return left == right || left == anElement || right == anElement;
        });
    }
};

// One step into a value: a part's number, or `ListPlace::anElement` with the value its position was read as, none where
// only the running program knows it.
struct ExactStep {
    std::uint32_t part;
    std::optional<program::InstructionId> position = std::nullopt;
    // Of an element reached through windows: their intervals, the next one lying in it, the position being in the last.
    std::vector<program::InstructionId> windows = {};
    // The windows and the position are in one a call gave back: only the running program knows where in its list it is.
    bool inGiven = false;
};
// The first position of a step and one past its last, where they are written as numbers.
struct WrittenSpan {
    std::optional<std::int64_t> first = std::nullopt;
    std::optional<std::int64_t> past = std::nullopt;
};
// What a call gave back, `pick(ships, i)`: its local, which of its inputs lies here, and how many steps lead there.
// `isKnown`: it surely does, each position known; else only the running program knows.
struct GivenAt {
    std::uint32_t look;
    std::uint32_t input;
    std::size_t steps;
    bool isKnown;
};

// A ListPlace that knows which element each step takes (plain_names.cpp).
struct ExactPlace {
    std::uint32_t variable;
    std::vector<ExactStep> steps = {};
    // The last step is all of a window, so the next is a position in it.
    bool isWindow = false;
    // It lies there only where these sides of an `if` ran.
    std::vector<program::SideRan> sides = {};
    // The last call on the way there that gave back where it goes on.
    std::optional<GivenAt> given = std::nullopt;

    void add(ExactStep step);
};

// Each place a value may lie at, one for each side an `if` picked it from.
struct ExactPlaces {
    std::vector<ExactPlace> places = {};
    // It lies at one of them; else it may lie somewhere else, as something new a call gave back.
    bool isAll = true;
};

// A change that may be to what a plain name looks at.
struct NameMet {
    // The name's local, or that of the side of an `if` it was picked from.
    std::uint32_t side;
    // What must hold for it to be so; nothing where it surely is.
    program::NameCheck when;
    // The part of it changed.
    std::string name;
    std::vector<std::uint32_t> path;
    // The name is a window's.
    bool isWindow = false;
    // Of a name for what a call gave back: which of its inputs is changed.
    std::optional<std::uint32_t> input = std::nullopt;
};

// A call that took its copy to give back only the inputs known then (returned_looks.cpp).
struct EarlyLook {
    base::Span span;
    std::vector<ListPlace> known;
};

/*
 * A function made for one set of parameter types: a definition with every type written has one, made at once; one
 * with a type left out gets one per argument types its calls give (docs/design/functions.md).
 */
struct CopyInfo {
    // Its FunctionInfo.
    std::uint32_t definition = 0;
    // Made only to check functions where they are written: no function of the program.
    bool scratch = false;
    // Of an unnamed function nothing calls: its inputs may be anything (checkUncalledUnnamed). Its own calls make
    // copies only if the function that made it is being checked where it is written.
    bool inputsUnknown = false;
    bool makesNoCopies = false;
    program::FunctionId function;
    std::vector<program::Type> parameterTypes;
    // Known once written, or once a return settles it, or once its body is checked; unknown when it couldn't be worked
    // out: then the cause.
    std::optional<program::Type> returnType = std::nullopt;
    // A body still open whose returns so far were all written numbers or tuples: the type they take, `1` an i64 and
    // `(1, 2.5)` an (i64, f64), which a call of itself settles (docs/design/functions.md).
    std::optional<program::Type> returnGuess = std::nullopt;
    // Either still holds what only its own body can settle, the `T` of a `return Stack()`: no other body may read it.
    bool returnWaits = false;
    // Once its body is checked: BodyChecker::baseCaseLine.
    std::optional<std::uint32_t> baseCaseLine = std::nullopt;
    BodyState state = BodyState::unchecked;
    // A struct's checks, its body the `check` lines' conditions (FunctionInfo::checkCopy).
    bool checks = false;
    // The call that made it, for the notes of a mistake inside it, and the copy that call is in; none for a function
    // with every type written, and none for a call in the script (docs/design/functions.md).
    std::optional<base::Span> madeBy = std::nullopt;
    std::optional<std::uint32_t> madeIn = std::nullopt;
    // How many copies of its definition the chain of calls that made it holds, itself included: at most
    // maxCopyDepth (docs/design/functions.md).
    std::uint32_t depth = 1;
    // Empty for a copy of the definition; for a filler, which parameters the call gave. A filler is a small function
    // per call shape, taking the given arguments (`parameterTypes`, theirs only), working out the left-out defaults
    // and calling the definition's copy; always inlined, so the call stack never shows it (docs/design/functions.md).
    std::vector<bool> given = {};
    // A filler of a struct built in a const, run while compiling: its defaults may call no function of the program's
    // own, whose body may not be checked yet (docs/architecture/consts.md).
    bool forConst = false;
    // A filler's: the copy it calls, once found.
    std::optional<std::uint32_t> fills = std::nullopt;
    // The inputs it may give back, or parts of them, by their number, in order: all of them once its body is checked
    // (docs/architecture/returned-lists.md).
    std::vector<ListPlace> looksInto = {};
    // Whether it may also give a new one, none of its inputs.
    bool givesNew = false;
    // Whether some `return` gives an input, or a part of one, only to look at, or a whole one that may change.
    bool givesOnlyLooks = false;
    bool givesWholes = false;
    // Whether some `return` gives a window that may change.
    bool givesWindows = false;
    // Whether some `return` may give a window, one only to look at too.
    bool mayGiveWindow = false;
    // Made for calls whose number, small struct or whole list the line changes, `cell(u, 1) = 99`: gives back where it
    // lies (numbers_given_back.cpp).
    bool givesPlaces = false;
    // Such a copy's first one, with the same body: a mistake in it is told there alone.
    std::optional<std::uint32_t> placesOf = std::nullopt;
    // A mistake told in its body: it then gets no such second copy, which would tell it again.
    std::optional<diagnostics::Reported> failed = std::nullopt;
    // The structs with checks inside its `mut` parameters that it may have changed, the inner ones first: its caller
    // checks them once it returns, as it does the parameter itself (docs/design/checks.md).
    std::vector<ListPlace> changedInside = {};
};

// A mistake inside copies a call made, held until every body is checked, so copies failing alike give one message
// naming each one's calls (docs/design/functions.md).
struct CopyMessage {
    diagnostics::Diagnostic message;
    // The copies it came from, in the order they reported it.
    std::vector<std::uint32_t> copies;
    // An error's promise to the collector: kept when told, dropped for a receipt that already covers it.
    std::optional<diagnostics::Held> held = std::nullopt;
};

// A name the script's lines define, so a function using it hears why it can't.
struct ScriptVariable {
    // Where it is first defined.
    base::Position definedAt;
    // Its line's nodes when that is a plain `g := 9.81` or `g: f32 = 9.81` outside any block.
    std::optional<parse::NodeRange> definition = std::nullopt;
    // Whether a line of the script changes it.
    bool changes = false;
};

// A copy calling itself before any `return` said its type: told once its body ends (docs/design/functions.md).
struct PendingRecursion {
    std::uint32_t copy;
    std::string message;
    // Promised when the call was met, so what it leaves unknown holds a receipt; kept by the message when told.
    diagnostics::Promise promise;
};

// A recursion message's pair of definitions, the caller's (none for the script) and the called's, with its receipt.
struct ToldRecursion {
    std::optional<std::uint32_t> caller;
    std::uint32_t called;
    diagnostics::Reported receipt;
};

// Spans from the first's start to the last's end.
base::Span joined(base::Span first, base::Span last);

// A written number's nearest f32 from its digits ("0.1", "-12", underscores taken out), rounded once: through an
// f64 first, a number just past the halfway point between two f32s can land on it and round the wrong way.
// Too large is inf, too small 0, with the number's sign.
double nearestF64(const std::string& digits);
float nearestF32(const std::string& digits);

// "an i64", "an f64", "a bool": how a message names a type.
std::string describe(program::Type type);

// "`low` and `high`", "`a`, `b` and `c`": names as a sentence lists them.
std::string listed(const std::vector<std::string_view>& names);

// The words and types built in, the same in every file.
struct BuiltIn {
    std::string_view text;
    BindingKind kind;
    // The binding's id: the program::Type of a type, the program::BuiltKind of a box.
    std::uint32_t id = 0;
};

// Whether a struct may become a tuple with exactly its fields, as where one is expected, or stays itself, as where two
// values only stand beside each other, `[t, v]` (the user's rule, docs/design/struct-as-tuple.md).
enum class StructAs : std::uint8_t {
    tuple,
    itself,
};

// One part of what a box's `[ ]` holds: a type, or something else (no type), or a mistake already reported.
struct LabelPart {
    std::optional<program::Type> type = std::nullopt;
    base::Span span;
    std::optional<ErrorCause> brokenBy = std::nullopt;
};
// A type written in a struct's blank that must fit a condition, `bool` in `Sum[bool]`.
struct WrittenCondition {
    program::Type type;
    base::Span span;
};
// A tuple's part, a value or a type, as its name is written: `low := 2.0`, `low: f64`, or no name.
struct PartName {
    std::optional<base::NameId> name = std::nullopt;
    base::Span nameSpan = {};
    base::Span span = {};
    // Given with `:`, as a type's part is, rather than `:=`.
    bool typed = false;
};
// Two tuples' names that clash, and the parts' numbers leading to them from the outer tuple.
struct NamesClash {
    std::vector<base::NameId> left;
    std::vector<base::NameId> right;
    std::vector<std::uint32_t> path = {};
};
std::vector<BuiltIn> builtIns();

// The longest piece of a program shown whole in a message or a call stack, where it may be any length.
constexpr std::size_t longestWritten = 40;

// Two parts at the same place in two tuples, `path` leading there, that `<` can't compare.
struct UnorderedPart {
    std::vector<std::uint32_t> path;
    program::Type left = program::Type::nothing;
    program::Type right = program::Type::nothing;
};

// `==` or `!=`.
inline bool isEquality(lex::TokenKind op) {
    return op == lex::TokenKind::equalEqual || op == lex::TokenKind::notEqual;
}

// How a message about lengths names a list: as written, or by its place if that is too long, then the steps into it,
// `[1][0]`. `beforeStep` and `afterStep` stand round one more step.
struct SideName {
    std::string written;
    std::string place;
    std::string path = {};

    std::string whole() const;
    std::string beforeStep() const;
    std::string afterStep() const;
};

// One step to a row, found while running: a position in a list, held in a variable, or a tuple's part.
struct RowStep {
    std::optional<program::LocalId> position = {};
    std::uint32_t part = 0;
};

// What is written, ready for a method or a `[1]` after it: `(s + s)`.
std::string readyForMethod(std::string_view written);

// The runtime's functions for a decimal to a whole power, by the exponent's signedness and the decimal type.
struct WholeExponentPowers {
    double (*whole)(double, long long);
    double (*unsignedWhole)(double, unsigned long long);
    float (*wholeF32)(float, long long);
    float (*unsignedWholeF32)(float, unsigned long long);
};

// A built-in maths function's name, one row each (docs/design/maths.md).
struct MathsName {
    std::string_view text;
    program::MathsFunction function;
};

std::span<const MathsName> mathsNames();

/*
 * What an expression turned out to be, kept on a stack while a body's nodes are read children first. Nothing is
 * emitted for a name or a written number until something uses it, so a written number can take the type it meets.
 */
enum class OperandKind : std::uint8_t {
    value,
    local,
    wholeNumber,
    decimalNumber,
    // A call that gives no value.
    nothing,
    function,
    print,
    wrap,
    // A built-in maths function: `id` is the program::MathsFunction.
    maths,
    // As BindingKind::windowFunction.
    windowFunction,
    type,
    // A name being defined.
    binding,
    // `x: T` before its value: `type` holds T.
    annotation,
    // Something already reported: every check accepts it in silence, so one mistake gives one message.
    error,
    // `Interval` or `Range` before its label: `id` is the program::BuiltKind.
    box,
    // `Pair`, a struct with blanks, before its `[ ]`: `id` is its FunctionInfo.
    structWithBlanks,
    // Where a call's arguments, a bracket, or a `[ ]`, begin; and a list's elements.
    callStart,
    parenStart,
    indexStart,
    listStart,
    // The left side of an `and` or `or` (or a chain), its start instruction emitted, unless it is `startsLater`.
    shortCircuit,
    // A tuple part's name before its `:=`: `id` is the NameId.
    partName,
    // Where an unpacking's names begin.
    unpackStart,
    // Where its values without brackets begin, `1, 2` in `a, b := 1, 2`.
    valuesStart,
    // A tuple holding a written number, `(1, 2.5)`, made only when it meets a type, so its numbers take that type's
    // parts as a written number takes the type it meets (docs/design/numbers.md): its parts in `writtenParts`; `type`
    // is the one it takes alone, `(i64, f64)`. A struct with blanks written in place, `Pair(1, 2)`, is one too: its
    // parts are the fields given, `type` its kind alone, `Pair[i64]` (the user's rule, docs/design/structs.md).
    writtenTuple,
    // An interval of two written ends, `0 .. 10`, made only when it meets a type, as a written tuple: its ends in
    // `writtenParts`, `id` its operator's node; `type` is the one it takes alone, `Interval[i64]`.
    writtenInterval,
    // A list written in place, `[0, n]`, made only when it meets a type, as a written tuple, each element taking that
    // type's (docs/design/written-lists.md): its elements in `writtenParts`; `type` is the one it takes alone,
    // `List[i64]`. One whose elements share none alone says so (`clashes`). `[]` and `[[]]` have none
    // alone (`type` is `nothing`) and fit any list type, or list of lists type, so each is a value only where one is
    // expected (`isEmptyList`).
    writtenList,
    // `if c then 1 else 2.5`, a choice of written numbers, which takes the type it meets: the two in `writtenParts`,
    // each with its instruction in `id`, as the choice has; `type` is the one it takes alone.
    writtenChoice,
    // `if c then a else b` whose sides gave the line's name its value (choice_branches.cpp): nothing is left to define.
    namedChoice,
    // `c.area` before its brackets: `id` is the method's FunctionInfo, its one `writtenParts` what it is called on, and
    // `span` its name.
    method,
    // `xs.append` before its brackets: `id` is the ListMethod, its one `writtenParts` the list, and `span` its name.
    listMethod,
};

// A list's methods (docs/design/lists.md), in the order listMethodNames spells them; then `values`, a tuple's alone.
enum class ListMethod : std::uint8_t { append, remove, removeWhere, reserve, clear, shrinkToFit, copy, len, values };

struct Operand {
    OperandKind kind;
    base::Span span = {};
    program::Type type = program::Type::nothing;
    // An InstructionId, LocalId, FunctionId or NameId, by kind.
    std::uint32_t id = 0;
    // A binding's: where its value's instructions begin.
    std::uint32_t second = 0;
    // A written whole number's exact value, or one worked out from them (docs/design/numbers.md).
    base::BigInteger whole = 0;
    // A decimal's value in each type it may meet: written ones read from their text, each rounded once; worked out
    // ones step by step in that type, as the program would (the user's rule, docs/design/numbers.md).
    double decimal = 0;
    float decimalF32 = 0;
    // A written number too large for an f32, this one or one it was worked out from: an error once it meets an f32
    // (docs/design/numbers.md).
    std::optional<base::Span> tooLargeForF32 = std::nullopt;
    // A number that came from a const, not typed in place: dividing by its zero doesn't warn.
    bool fromConst = false;
    // One inside a const's tuple, so a message says which number it means.
    bool inConstTuple = false;
    // A const's use, or a part of one: where its name stands. It can't change.
    std::optional<base::Span> constName = std::nullopt;
    // A comparison's right side, for a chain going on from it: its value and type. A written number stays one, so
    // it meets the next side as written numbers do: its kind and span here, its value in `whole` and the decimals; a
    // written tuple too, by its parts; one that is or holds a list whole, as the one part (list_equality.cpp).
    bool chains = false;
    std::uint32_t chainRight = 0;
    program::Type chainType = program::Type::nothing;
    OperandKind chainKind = OperandKind::value;
    base::Span chainSpan = {};
    std::vector<Operand> chainParts = {};
    // A shortCircuit whose start waits until its right side is worked out: a chain of lists by `<` looks at every
    // length first (the user's rule, docs/design/comparisons.md).
    bool startsLater = false;
    // A chain that goes on: the `and`s begun in it, closed together at its end, so a side worked out inside one can be
    // read by the next.
    std::uint32_t openStarts = 0;
    // An interval whose whole ends were typed in place, not from a const: its entry in `writtenEnds`, plus one; 0 for
    // any other operand.
    std::uint32_t writtenEnds = 0;
    // A tuple part's value given a name, `low := 2.0`: the name and where it is written, until the tuple takes it.
    std::optional<base::NameId> partName = std::nullopt;
    base::Span partNameSpan = {};
    // Whether that name came with `:`, as a type's part does, `low: f64`, rather than `:=`.
    bool partTyped = false;
    // A call's argument given by name, `damping = 0.3`: the name and where it is written, until the call matches it.
    std::optional<base::NameId> argumentName = std::nullopt;
    base::Span argumentNameSpan = {};
    // Where an unnamed argument stands in the call as written, when lent fields before it were gathered into their part
    // (BodyChecker::withLentFieldsBuilt); otherwise its place is its index.
    std::optional<std::size_t> argumentPlace = std::nullopt;
    // A writtenTuple's parts, each a value or a written number or tuple itself; for a struct leaving a default out,
    // which fields those are.
    std::vector<Operand> writtenParts = {};
    std::vector<bool> given = {};
    // A writtenList whose elements share no type alone, `[v, t]`: a value only where each fits the type expected.
    bool clashes = false;
    // A writtenList no one wrote: one thing given where `f64*` takes a list too, told as that thing.
    bool isAlone = false;
    // A part read from a variable's tuple, `pair[1][0]`: the variable's LocalId and the parts' numbers, outermost
    // first, so an assignment can write it back (docs/design/functions.md).
    std::optional<std::uint32_t> placeLocal = std::nullopt;
    std::vector<std::uint32_t> placePath = {};
    // Named through a look, `points` after `points := mut ship.points`, or a part of one.
    bool byLook = false;
    // A variable read early, before a call in the same line could change it (BodyChecker::readWaitingVariables).
    std::optional<std::uint32_t> readAs = std::nullopt;
    // A list a call has changed something in since the line named it: where (BodyChecker::noteListsChangedUnread).
    std::optional<base::Span> changedBy = std::nullopt;
    // A list that a call may have moved elsewhere since the line looked this up in it, or this list itself: where. One
    // inside the list, `xs[0]`, is then no place to change any more (`placeLost`).
    std::optional<base::Span> resizedBy = std::nullopt;
    bool placeLost = false;
    // A number or other small value inside what a call on this line has since kept or moved, `y[1]` beside
    // `keptLength(y)`: that variable, as changing it in place would write where it was (BodyChecker::noteStillRead).
    std::optional<std::uint32_t> movedAwayIn = std::nullopt;
    // What was resized is a list, not a struct or tuple holding some.
    bool resizedIsList = true;
    // A callee called through a value with a written type: what the call must give.
    std::optional<program::Type> gives = std::nullopt;
    // That type says `-> nothing`, so the call gives no value.
    bool givesNoValue = false;
    // That type itself, which says which inputs may be slices: the function given was held to it where it was given.
    std::optional<program::Type> signature = std::nullopt;
    // The `slice` before a name's written type, `part: slice List[f64] = ...` (docs/design/plain-names.md).
    std::optional<lex::TokenIndex> slice = std::nullopt;
    // The `look` there, `row: look List[f64] = ...`.
    std::optional<lex::TokenIndex> look = std::nullopt;
    // An error's cause: the receipt of the message that made it, or unknown, so it can't be silent without one
    // (docs/research/ERROR_RECEIPTS.md).
    std::optional<ErrorCause> cause = std::nullopt;

    // The one way to make an error operand; the docs check refuses any other.
    static Operand broken(ErrorCause cause, base::Span span = {}) {
        Operand operand = {.kind = OperandKind::error, .span = span};
        operand.cause = cause;
        return operand;
    }
};

// The help that writes `.copy()` after the list at `list` (moves.cpp).
diagnostics::Help copyInstead(std::string text, base::Span list);
// windows.cpp: why `slice` before this type is wrong, told; `written` is where the type stands.
struct Context;
std::optional<ErrorCause> refuseSliceOf(Context& context, program::Type type, base::Span written);
// window_calls.cpp: each window given to a function that changes its size, told once every body is checked.
struct Context;
void settleWindowCalls(Context& context);
// function_values.cpp: what asks for a whole list, as a message names it, and what to write for it to take a slice too.
struct WholeAsked;
std::string wholeAsker(Context& context, const WholeAsked& whole);
std::optional<diagnostics::Help> takeSliceHelp(Context& context, const WholeAsked& whole);
std::optional<diagnostics::Help> saySliceHelp(const Context& context, const FunctionInfo& called,
                                              std::size_t parameter);
// embedding.cpp: "`a`, `b` or `c`"
std::string eitherOf(const std::vector<std::string>& choices);
std::string listedOr(const std::vector<std::string>& choices);

// The cause an error operand holds, to pass on to what is made from it; asking a value for one is a compiler bug.
inline ErrorCause causeOf(const Operand& error) {
    return error.cause.value();
}

// A call's arguments in its parameters' order, a named one in its parameter, an unnamed one where it stands; none if
// any is wrong; a parameter with a default may be left out. Silent: a call's own matching tells the mistakes
// (BodyChecker::matchArguments).
struct OrderedArguments {
    // The given ones, in their parameters' order.
    std::vector<Operand> values;
    // For each parameter, whether it was given.
    std::vector<bool> given;
};
std::optional<OrderedArguments> argumentsInOrder(const FunctionInfo& called, const std::vector<Operand>& arguments);

// A written number as an f64, a whole one rounded once to the nearest; and as an f32, rounded once from its exact
// value, as when it meets one.
double asDouble(const Operand& operand);
float asF32(const Operand& operand);
std::optional<base::Span> tooLargeForF32(std::initializer_list<const Operand*> numbers);
// A whole or decimal number with no type of its own yet: written, or from a const.
bool isConstant(const Operand& operand);
// A written number, tuple, interval, list or choice of numbers: no type of its own until it meets one.
bool isWritten(const Operand& operand);
// `[]`, or `[[]]` of nothing but such: a written list with no type of its own yet.
bool isEmptyList(const Operand& operand);
// lists.cpp: why a list can't hold values of this type yet; none for numbers and bools.
// Whether a list's method of that name changes it, so `rows[0].append(1)` is no read of `rows`.
bool changesItsList(std::string_view method);
bool asksItsLength(std::string_view method);
bool isListMethod(std::string_view name);
std::optional<std::string> notListedYet(const program::TypeTable& types, program::Type type);

// Where a variable or a part of one is: its local, and the parts' numbers leading to it.
struct Place {
    std::uint32_t local;
    std::vector<std::uint32_t> path = {};

    bool operator==(const Place&) const = default;
};

// How an element read in `xs[i]` is used: as a value; asked what needs no type, its length or to be printed, as
// `cube[0][1]` in `cube[0][1].len()`, with `cube[0]` on the way there; given a new one, `xs[i] = v`; or changed
// inside, as `grid[0]` in `grid[0][1] = v` and `grid[0].append(v)`. Only a read settles a waiting list
// (docs/design/lists.md).
enum class ElementUse : std::uint8_t { read, asked, askedInside, replaced, changedInside };

// A place in a waiting list: the variable, and the parts leading there, a list's one part its element.
struct WaitingPlace {
    std::uint32_t local = 0;
    std::vector<std::uint32_t> path = {};
};

// What is known so far of a waiting list or a place in it (docs/design/lists.md): `(0, y)` is a tuple of a written
// whole number, which takes the type its place meets, and y's type.
struct WaitingKind {
    // `nothing`: an empty list's elements. `decimal`: a written one, an f64 unless its place has a type already.
    // `tuple` and `list` still hold something open, a list's elements being its one part; with nothing open, `type`.
    enum class Known : std::uint8_t { nothing, whole, decimal, type, tuple, list };
    Known known = Known::nothing;
    program::Type type = program::Type::nothing;
    std::vector<base::NameId> names = {};
    std::vector<WaitingKind> parts = {};

    bool operator==(const WaitingKind&) const = default;
};

// What a list, or a value holding some, is moved into: a new variable, a variable or field given it by `=`, a list with
// a name, a list, tuple or struct written in place, or the names a tuple is unpacked into.
enum class MovedInto : std::uint8_t {
    definition,
    assignment,
    namedList,
    writtenList,
    writtenTuple,
    structure,
    unpacking,
    // Handed to a function that keeps it, its parameter saying `keep`.
    kept
};

/*
 * Something a body does to a look, a copied element or a list variable, just before the instruction `at` (looks.cpp):
 * it starts, its name is used, or something changes after which a use would be a mistake, or whose change a use must
 * read.
 */
struct FlowEvent {
    enum class Kind : std::uint8_t { starts, uses, changes };
    // What changes: a copy itself; its list's size; what holds a look's field, replaced; its list, moved to another
    // variable; a variable's own list, or one in a part of it, is moved; its list is given to a `mut` parameter; or
    // what a plain name looks at is changed by another.
    enum class By : std::uint8_t { copy, resized, replaced, holderMoved, moved, given, changed };
    std::uint32_t at;
    Kind kind;
    // The look's, copy's or list's local.
    std::uint32_t item;
    base::Span span;
    By by = By::copy;
    // The list resized or moved from under a look, or what a list is moved into, as it is written: `ship.points`; or
    // the part changed under a plain name, `fuel`, empty for all of it.
    std::string name = "";
    // The list changed lies inside the list `name`, at any depth.
    bool inside = false;
    // The function the list is given to.
    std::string function = "";
    // What is given or moved is a list, not a struct or tuple holding some.
    bool isList = true;
    MovedInto into = MovedInto::definition;
    // Named before the move on its line, and read after it.
    bool sameLine = false;
    // Which part of the variable is moved, changed, used, or given a new value, by the parts' numbers and the elements'
    // positions, `ListPlace::anElement` for one not written as a number; all of it if empty.
    std::vector<std::uint32_t> path = {};
    // Of a look at what holds a part: the part moved away, given a new list since, or named to be given one.
    std::optional<ListPlace> part = std::nullopt;
    // Of a change that only the running program can tell is one under a plain name: its Program::nameChecks.
    std::optional<std::uint32_t> check = std::nullopt;
    // Of a change under a plain name an `if` picked: the local of the side it changes, any of them if not checked.
    std::optional<std::uint32_t> side = std::nullopt;
    // Of a change under a plain name for what a call gave back: which of its inputs it changes.
    std::optional<std::uint32_t> input = std::nullopt;
    // Of a change under a window's plain name: what is changed as written, `u[i]`, and the position, told as the
    // number it is while running.
    std::string written = "";
    std::optional<program::InstructionId> position = std::nullopt;
};

// A copy of an element or a field, or a look at one: what it names as written, and the variable holding that, if it may
// change.
struct CopiedPart {
    base::Span value;
    std::optional<std::uint32_t> holder;
    // Where a look's `mut` is written, if it has one.
    std::optional<base::Position> mutAt = std::nullopt;
    // The `look` its written type says, up to the type.
    std::optional<base::Span> lookWord = std::nullopt;
};

// A name given in every branch of an `if`, a look in one of them at least, as it is after the `if` (branch_looks.cpp):
// each branch's local, which may be such a one itself.
struct PickedLook {
    base::Position ifAt;
    std::vector<std::uint32_t> branches;
    // Picked by `if c then a else b`.
    bool oneLine = false;
};

// An element read from a list, or a part of it: the Op::listElement, and the parts' numbers leading from it.
struct ElementPlace {
    program::InstructionId read;
    std::vector<std::uint32_t> path = {};
};
// An element of a list where a look, named or not, lies: the values its list and position were read as, and the list as
// it is written, `grid[i]`.
struct ElementLook {
    program::InstructionId list;
    program::InstructionId position;
    base::Span written;
};
// A `mut` list parameter of a copy, by its number among the copy's own (a filler's are the given ones).
struct ListParameter {
    std::uint32_t copy;
    std::uint32_t parameter;
    auto operator<=>(const ListParameter&) const = default;
};
// What a body does to a `mut` list parameter that a window, which keeps its size, can't take (window_calls.cpp).
enum class SizeChange : std::uint8_t { adds, removes, empties, changesRoom, replaces };
struct ParameterResized {
    ListParameter parameter;
    SizeChange change;
    base::Span at;
};
// What says that a call's parameter takes only a whole list (docs/design/slices-as-inputs.md): the called function's
// first line, or the written type of the parameter it is called through, `f`, standing at `callee`.
struct WholeAsked {
    std::uint32_t definition;
    std::size_t parameter;
    std::optional<program::Type> signature = std::nullopt;
    // The input's number in that type.
    std::size_t input = 0;
    base::Span callee = {};
};
// The parameter given whole to another function's `mut` one, at that call.
struct ParameterHanded {
    ListParameter from;
    ListParameter to;
    base::Span at;
    std::optional<WholeAsked> whole = std::nullopt;
};
struct WindowGiven {
    ListParameter to;
    base::Span argument;
    std::optional<WholeAsked> whole = std::nullopt;
    // It may be a whole list: an `if` picked it, or a function gave it back, a window on one path at least.
    bool isPicked = false;
    // For a function given to a parameter whose type says it may be given a slice: what may give it one, as a message
    // writes it, `f: mut slice List[f64] -> nothing`, and how to ask for whole lists only. `argument` is then the
    // function. For a method an interface asks for, the interface; `argument` is then the struct, or its `implements`.
    std::string asked = {};
    std::string wholeHelp = {};
    bool isByInterface = false;
};
// Settled once every body is checked, so a call may come before the body, or be inside it, calling itself.
struct WindowCalls {
    std::vector<ParameterResized> resized = {};
    std::vector<ParameterHanded> handed = {};
    std::vector<WindowGiven> given = {};
    // The arguments told where their function was checked as written, so its copies don't tell them again.
    std::vector<base::Span> toldAsWritten = {};
};
// Two arguments of a call, by their order there, that only the running program can tell apart (methods.cpp).
struct ApartPair {
    std::size_t first;
    std::size_t second;
    // `trade` changes both `a` and `b`, but here: what both messages begin with.
    std::string start;
    // The second may lie in the list the first is, through lists of its own.
    bool isPart = false;
    // One at least is a window: compared by where their elements lie, not where the lists do.
    bool isWindows = false;
};
// A window's first and last positions, where the line writes them as numbers.
struct WrittenWindowEnds {
    std::optional<std::int64_t> first = std::nullopt;
    std::optional<std::int64_t> last = std::nullopt;
};
// Whether two values, or two places, are one.
enum class Meeting : std::uint8_t { never, always, maybe };
// Whether two places meet as far as the line shows, and where they always do, how: "`u[4]` is part of `u[3 .. 5]`".
struct MeetingTold {
    Meeting meeting;
    std::string said = {};
};
// A place read earlier on the line, beside what a call in it changes, that only the running program can tell apart
// (list_arguments.cpp). The pair counts the read as 0 and the changed argument as 1.
struct ReadBeside {
    Operand read;
    std::size_t changed;
    ApartPair pair;
};
// A call's argument it changes, by its order there; beside it, whether what the line read is a place to write to.
struct ChangedArgument {
    std::size_t at;
    bool isTarget = false;
};
// choices.cpp: for a choice of written numbers, the one that decides which types it may take; else the operand.
const Operand& decidingNumber(const Operand& operand);
// Whether an interval's operator leaves out its start (`<..`, `<..<`) or its end (`..<`, `<..<`).
bool opensStart(lex::TokenKind op);
bool opensEnd(lex::TokenKind op);
// Why a const's formula can't use `name`, which is `what` ("a parameter"): `not-constant`'s message.
std::string knownOnlyRunning(std::string_view name, std::string_view what);

/*
 * A const: its number, worked out while compiling, which each use becomes as if written there
 * (docs/design/syntax.md). Without a type it has none of its own; with one, from `: T` or `->`, it keeps it.
 */
struct ConstInfo {
    // A script's const: its statement's nodes, worked out before any body; empty for a function's own.
    parse::NodeRange nodes = {};
    base::NameId name;
    base::Span nameSpan;
    // Once worked out, a whole or decimal number, or a writtenTuple of such, a tuple or struct; or an error operand
    // when it couldn't be,
    // so uses stay silent. A number's `type` is `nothing` until it meets one, or the type it was given.
    std::optional<Operand> value = std::nullopt;
    // A script's const a loop of them comes back to: the loop's receipt, for a use met before it is worked out.
    std::optional<diagnostics::Reported> loopTold = std::nullopt;
};

// A struct with checks built in a const's formula, or by a const meeting another kind: its fields, and where a check
// that fails is told.
struct ConstChecks {
    KnownChecks met;
    base::Span built;
};

// constants.cpp: each broken check told, once every body is checked.
void runConstChecks(Context& context);

// check.cpp: a filler a const needs, checked at once, for the program though a body is checked where it is written.
void checkConstFiller(Context& context, std::uint32_t copy);

// A const's formula worked out from its instructions, and why that stopped, if it did.
struct ConstFormula {
    KnownRun run;
    std::optional<KnownStop> stop = std::nullopt;
};

// Everything the checker's parts share while checking one file.
struct Context {
    const parse::Tree& tree;
    const lex::TokenizedFile& tokens;
    const base::Interner& names;
    // How large a written whole number, or a step in working one out, may grow.
    const lex::Options& options;
    const Options& checkOptions;
    const source::SourceFiles& files;
    diagnostics::Collector& collector;
    program::Program program;
    Scopes scopes;
    // A type read wrong is an error type holding why; this makes and reads them.
    BrokenTypes brokenTypes;
    // The definitions, in file order, then the unnamed functions as they are made: a deque, so one being read stays
    // where it is.
    std::deque<FunctionInfo> functions;
    // The interfaces, in file order, and whether each type asked about fits one, by the two's numbers.
    std::vector<InterfaceInfo> interfaces = {};
    std::map<std::pair<std::uint32_t, program::Type>, Fit> fits = {};
    // The function comparing two lists by a sign, or why there is none, by it and their types; only looked up
    // (list_equality.cpp).
    std::map<std::tuple<lex::TokenKind, program::Type, program::Type>, std::expected<program::FunctionId, ErrorCause>>
        listComparers = {};
    // The function finding rows `<` can't compare, by the two lists' types; only looked up (list_lengths.cpp).
    std::map<std::pair<program::Type, program::Type>, program::FunctionId> rowFinders = {};
    // Whether any function has a `mut` parameter, so a call inside a line may change a variable the line reads.
    bool anyMut = false;
    // The operators defined, by symbol, how many sides, and a struct on some side, each in file order. The symbols
    // whose definitions had a mistake, each with its receipt, and a line that couldn't be read that may define any: an
    // operator not found may be that one, so it stays silent.
    std::map<std::tuple<lex::TokenKind, std::size_t, program::Type>, std::vector<std::uint32_t>> operators = {};
    std::vector<std::pair<lex::TokenKind, ErrorCause>> brokenOperators = {};
    std::optional<ErrorCause> unreadOperator = std::nullopt;
    // By a copy not checked yet: the calls that took it to give back only what was known then (returned_looks.cpp).
    std::map<std::uint32_t, std::vector<EarlyLook>> earlyLooks = {};
    // Every copy, in the order made; each found from its definition's list.
    std::vector<CopyInfo> copies;
    // The copies whose bodies are open, the one being checked last, each paused at a call of the next.
    std::vector<std::uint32_t> openBodies;
    // Windows given to functions that change them, and what each body does to its lists' sizes (window_calls.cpp).
    WindowCalls windowCalls = {};
    // Calls of a definition with a copy still open, from one definition (the script: none) to another, already
    // reported: one message for each pair.
    std::vector<ToldRecursion> reportedRecursion;
    // Each misfitting `implements` line's message, told or owed: a call taking its struct is silent with its receipt.
    std::map<ImplementsLine, OwedMessage> implementsMessages = {};
    // Those messages, each waiting for its copy's body to end, so its help can write the type the returns below the
    // call give (docs/design/functions.md); in the order reported.
    std::vector<PendingRecursion> pendingRecursion;
    // The script's consts first, in order, then each function's as its body is checked.
    std::vector<ConstInfo> constants;
    // The checks of the structs built in them, run once their bodies are checked (runConstChecks).
    std::vector<ConstChecks> constChecks = {};
    // Indexed by name.
    std::vector<std::optional<ScriptVariable>> scriptVariables;
    // Mistakes inside copies, in the order first reported, each found again by its place, kind and words; the map's
    // order is by those, never by address (rule 9).
    std::vector<CopyMessage> copyMessages = {};
    std::map<std::tuple<std::uint32_t, std::uint32_t, diagnostics::Kind, std::string>, std::size_t> copyMessageAt = {};

    const parse::Node& node(std::uint32_t index) const {
        return tree[parse::NodeIndex{.value = index}];
    }

    lex::TokenKind tokenKind(std::uint32_t nodeIndex) const {
        return tokens.tokens[node(nodeIndex).token].kind();
    }

    base::NameId nameAt(std::uint32_t nodeIndex) const {
        return {.value = tokens.tokens[node(nodeIndex).token].payload()};
    }

    base::Span spanOf(lex::TokenIndex token) const;
    base::Span nodeSpan(std::uint32_t nodeIndex) const {
        return spanOf(node(nodeIndex).token);
    }
    base::Span spanUpTo(base::Position start, std::uint32_t begin, std::uint32_t end) const;
    lex::TokenKind tokenAfter(std::uint32_t nodeIndex) const {
        return tokens.tokens[{.value = node(nodeIndex).token.value + 1}].kind();
    }
    std::uint32_t lineOf(base::Position position) const;

    source::FileId fileOf(parse::NodeRange nodes) const {
        return files.fileAt(nodeSpan(static_cast<std::uint32_t>(nodes.begin)).start);
    }
    // The names looked up from here on are those of the file these nodes are written in.
    void enterFileOf(parse::NodeRange nodes) {
        scopes.enterFile(fileOf(nodes));
    }
    // Whether the name, defined here, is one a joined file gives the program: window.car's `Window`, animate.car's
    // `circle` (src/program/joined_files.h).
    bool isGivenToProgram(base::NameId name, base::Position definedAt) const;
    // Whether the name is one the compiler brings, `Window` too: a joined file's line is never shown as the user's.
    bool isBuiltIn(const Binding& binding) const;
    // "`print` is built in", or "`total` is already defined on line 1".
    std::string takenBy(base::NameId name, const Binding& existing) const;
    diagnostics::Reported reportTaken(base::NameId name, base::Span span, const Binding& existing);
    std::string_view textOf(base::Span span) const;

    // The definition's copy for these parameter types, made if it is the first call to need it: by the call at
    // `call`, in the copy `caller` (none for the script); none if that would hold more copies of it than maxCopyDepth.
    std::optional<std::uint32_t> copyFor(std::uint32_t definition, const std::vector<program::Type>& parameterTypes,
                                         std::optional<base::Span> call = std::nullopt,
                                         std::optional<std::uint32_t> caller = std::nullopt,
                                         const std::vector<bool>& given = {}, bool givesPlaces = false,
                                         bool forConst = false);
    std::uint32_t copyDepth(std::uint32_t definition, std::optional<std::uint32_t> caller) const;
    // The copy running a struct's checks, its fields' types given: a function named `Range.check` in the call stack;
    // scratch while checking where written. A kind's, `Pair[f64]`'s, is made by its first build.
    std::uint32_t makeCheckCopy(std::uint32_t definition, std::vector<program::Type> fieldTypes,
                                std::optional<base::Span> madeBy = std::nullopt,
                                std::optional<std::uint32_t> madeIn = std::nullopt);

    // A mistake in the body being checked; inside a copy a call made, held to be merged with its alike. An error's
    // receipt: told, held, or one an earlier message already gave.
    std::optional<diagnostics::Reported> report(diagnostics::Kind kind, base::Span span, std::string message,
                                                std::vector<diagnostics::Help> help = {});
    // The same for a kind that is an error, which always gives a receipt.
    diagnostics::Reported reportError(diagnostics::Kind kind, base::Span span, std::string message,
                                      std::vector<diagnostics::Help> help = {});
    // Those told and those held for their copies.
    std::size_t errorsSoFar() const;
    // Those of them that looks made (BodyChecker::checkLooks).
    std::size_t lookErrors = 0;
    diagnostics::Reported implementsReceipt(ImplementsLine line);
    void tellImplements(ImplementsLine line, diagnostics::Diagnostic diagnostic);
    // A copy's mistake held to be merged with its alike, and its receipt if an error.
    std::optional<diagnostics::Reported> reportIn(diagnostics::Diagnostic diagnostic, bool error);
    std::optional<diagnostics::Reported> holdCopyMessage(std::uint32_t copy, diagnostics::Diagnostic diagnostic);
    // The held mistakes, each with the calls that made its copies in notes; once every body is checked.
    void reportCopyMessages();
    // Tells a held mistake, keeping its promise if an error.
    void tellHeld(CopyMessage& held);
    // A copy's body ended: its recursion messages, each with the first line it should have (recursion.cpp).
    void reportRecursion(std::uint32_t copy);
    bool blockGivesNothing(const FunctionInfo& info) const;
    // "an i64", and a built type by its name: "an Interval[f64]".
    std::string describe(program::Type type) const;

    // interfaces.cpp: the type standing for `ThisType`, and a type with another put in its place.
    static constexpr std::uint32_t noDefinition = ~std::uint32_t{0};
    program::Type thisType();
    program::Type withThisType(program::Type type, program::Type actual);
    program::Type replaced(program::Type type, const std::vector<program::Type>& from,
                           const std::vector<program::Type>& to);
    // generics.cpp: a function's blanks; `given` is a filler's, else empty.
    static std::optional<std::size_t> blankOf(const FunctionInfo& info, program::Type type);
    static std::vector<program::Type> placeholdersOf(const FunctionInfo& info);
    bool holdsBlank(const FunctionInfo& info, program::Type type) const;
    bool listsBlank(const FunctionInfo& info, program::Type type) const;
    std::optional<std::string> whyUnlisted(program::Type type);
    std::map<program::Type, std::optional<std::string>> unlisted = {};
    bool isBareStruct(const FunctionInfo& info, program::Type pattern) const;
    void matchBlanks(const FunctionInfo& info, program::Type pattern, program::Type type,
                     std::vector<program::Type>& found) const;
    std::vector<program::Type> blankTypes(const FunctionInfo& info, const std::vector<program::Type>& parameterTypes,
                                          const std::vector<bool>& given = {}) const;
    // The definition's copy checked where it is written, for any types that fit, made early when a call needs it.
    std::uint32_t copyWhereWritten(std::uint32_t definition);
    std::optional<program::Type> writtenReturn(const FunctionInfo& info,
                                               const std::vector<program::Type>& parameterTypes,
                                               const std::vector<bool>& given = {});
    // struct_blanks.cpp: each kind of a struct with blanks, by its type, and those waiting for their fields; and the
    // conditions on the types written in blanks, by place and interface, with the message of each that misfits, told or
    // owed.
    std::map<program::Type, std::uint32_t> kinds = {};
    std::vector<program::Type> waitingKinds = {};
    bool fieldsRead = false;
    std::map<std::pair<std::uint32_t, std::uint32_t>, WrittenCondition> writtenConditions = {};
    std::map<std::pair<std::uint32_t, std::uint32_t>, OwedMessage> writtenConditionMessages = {};
    diagnostics::Reported writtenConditionReceipt(program::Type type, std::uint32_t interface);
    std::uint32_t structDefinition(program::Type type) const;
    program::Type kindOf(std::uint32_t definition, std::vector<program::Type> blankTypes);
    void giveFields(program::Type kind);
    void giveWaitingFields();
    // What nothing says yet, the `T` of an empty `Stack()`: a type no value has (struct_blanks.cpp).
    std::optional<program::Type> unsaid = std::nullopt;
    program::Type unsaidType(base::NameId name);
    bool holdsUnsaid(program::Type type) const;
    // The kinds written before every struct's fields are read, each with where: whether their lists can be built yet
    // is asked once they are.
    std::vector<std::pair<program::Type, base::Span>> kindsWrittenEarly = {};
    std::optional<diagnostics::Reported> tellIfUnlisted(program::Type kind, base::Span span);
    std::string exampleKind(std::uint32_t definition) const;
    TypeRead writtenKind(std::uint32_t definition, base::Span nameSpan, const std::vector<LabelPart>& parts);
    ErrorCause reportBareStruct(std::uint32_t definition, base::Span span);
    diagnostics::Reported reportNoBlank(base::Span nameSpan);
    // placeholders.cpp: the types standing for any type that fits.
    std::vector<Placeholder> placeholders = {};
    // Whether functions are being checked where they are written, after the whole program: copies are then scratch.
    bool checkingWritten = false;
    // The first nodes of the unnamed functions that failed there, uncalled, with the receipt: the program's copies need
    // not tell it again.
    std::map<std::size_t, diagnostics::Reported> unnamedFailedWhereWritten = {};
    // The receipt of the latest error told at once, not held: what a default's check found.
    std::optional<diagnostics::Reported> latestTold = std::nullopt;
    program::Type newPlaceholder(base::NameId name);
    program::Type placeholderFitting(base::NameId name, std::vector<std::uint32_t> fitted);
    // For a struct and an interface it implements, the kind tried for the `where` its help suggests (whereHelp).
    std::map<std::pair<std::uint32_t, std::uint32_t>, program::Type> whereTrials = {};
    void givePlaceholders();
    bool isPlaceholder(program::Type type) const;
    const Placeholder& placeholder(program::Type type) const;
    bool takesWritten(program::Type type, OperandKind number) const;
    std::string doesntAsk(program::Type type, std::string_view what) const;
    diagnostics::Help askHelp(program::Type type, std::string_view line) const;
    // An interface's name where a type or a value goes.
    diagnostics::Reported reportInterfaceAsType(base::Span span);

    // function_values.cpp: functions as values; `anyFunctions` by their written types and the parameter's name.
    std::map<std::pair<program::Type, base::NameId>, program::Type> anyFunctions = {};
    std::string_view functionName(program::Type function) const;
    std::string describeFunction(program::Type type) const;
    program::Type withSignature(program::Type function, program::Type signature);
    static FunctionInfo askedBy(const program::BuiltType& signature, base::NameId parameter);
    program::Type anyFunction(program::Type signature, base::NameId parameter);
    std::string inputName(const FunctionInfo& info, std::size_t parameter) const;
    // Unnamed functions with other types put in, inputs kept or changed or answer dropped, by the definition each is
    // made from, the types it uses, which of its parameters it keeps and changes, and whether its answer is dropped.
    struct UnnamedMade {
        std::uint32_t origin;
        std::vector<program::Type> types;
        std::vector<bool> keeps;
        std::vector<bool> muts;
        bool dropsAnswer;

        auto operator<=>(const UnnamedMade&) const = default;
    };
    std::map<UnnamedMade, program::Type> functionsMadeFrom = {};
    program::Type madeUnnamed(UnnamedMade wanted, program::Type signature);
    program::Type keepingAs(program::Type function, program::Type signature);
    bool isGivenToDrop(std::uint32_t unnamed) const;
    bool isSameFunction(const program::BuiltType& from, const program::BuiltType& to) const;
    program::Type replacedInFunction(program::Type type, const std::vector<program::Type>& from,
                                     const std::vector<program::Type>& to);
    std::vector<program::Type> typesUsed(const FunctionInfo& unnamed) const;
    // `f64 -> f64` where only a value's type goes so far.
    diagnostics::Reported reportFunctionType(base::Span span);
    // `f64*` where a list is written out: told, with the type to write.
    diagnostics::Reported reportMisplacedStar(base::Span type, base::Span star);
    static void addParameter(FunctionInfo& info, base::NameId name, base::Span span, std::optional<program::Type> type);

    // own_operators.cpp: a definition's name in a message, an operator's its symbol; and the operators defined.
    std::string_view nameOf(const FunctionInfo& info) const;
    std::string versionName(const FunctionInfo& version) const;
    static program::Type sideAsWritten(const FunctionInfo& version, std::size_t side);
    std::optional<program::Type> structOfKind(program::Type type) const;
    bool sameSides(const FunctionInfo& version, const FunctionInfo& other);
    void addOperator(std::uint32_t definition);
    // An operator not found may be one whose definition had a mistake, already told: that mistake's cause.
    std::optional<ErrorCause> mayBeUnread(lex::TokenKind symbol) const;
    const std::vector<std::uint32_t>& versionsOf(lex::TokenKind symbol, std::size_t sides,
                                                 program::Type structure) const;

    // own_order.cpp: the built-in `Ordered`, and what a `<` looks at.
    std::uint32_t addOrdered(base::NameId name);
    std::optional<std::vector<bool>> fieldsComparedBy(std::uint32_t version, program::Type structure) const;
    std::string lessEqualLine(const FunctionInfo& less) const;

    // `fibb` isn't defined, with "did you mean `fib`?" when a name in reach is close.
    diagnostics::Reported reportUnknown(base::NameId name, base::Span span);
    diagnostics::Reported reportUnknown(base::NameId name, base::Span span, std::optional<diagnostics::Help> meant);
    std::optional<diagnostics::Help> closeName(base::NameId name, base::Span span) const;
    // For Python's `len(xs)`, its name at `span`: `xs.len()`.
    std::optional<diagnostics::Help> lengthWithADot(base::Span span) const;

    // The type a box's label names, `Interval[f64]`, from what its `[ ]` holds; reported when it names none.
    // Some struct with a `check` holds a list, so a change in a list may need one run (docs/design/checks.md); or a
    // number a function gave back changes, which may lie in one.
    bool checksLists = false;
    bool anyChecks = false;
    TypeRead boxType(program::BuiltKind kind, base::Span labelSpan, const std::vector<LabelPart>& parts);
    // `Interval` written where a type goes, without its label.
    diagnostics::Reported reportBareBox(program::BuiltKind kind, base::Span span);
    // A tuple's names, in a value or in a type (`inType`), checked by the user's rules and reported when broken.
    std::optional<diagnostics::Reported> partNamesBroken(const std::vector<PartName>& parts, bool inType,
                                                         std::vector<base::NameId>& found);
    bool fitsExceptNames(program::Type from, program::Type to) const;
    bool widens(program::Type from, program::Type to, StructAs structs = StructAs::tuple) const;
    std::optional<std::vector<std::uint32_t>> fieldsAsTuple(program::Type from, program::Type to) const;
    // Where two tuple types' names clash, `x` and `y` against `y` and `x`, nested ones too; none if at every level
    // they are the same or one side has none (docs/design/tuples.md).
    std::optional<NamesClash> namesClash(program::Type left, program::Type right) const;
    // `base` with the names `from` has where `base` has none, nested tuples too; `from` fits it except for names.
    program::Type joinNames(program::Type base, program::Type from);
    bool mayHoldLists(program::Type type) const;
    std::vector<std::vector<std::uint32_t>> placesLike(program::Type whole, program::Type wanted, bool insideLists);
    std::vector<ListPlace> placesInGiven(const ListPlace& place, program::Type from, program::Type given,
                                         program::Type wanted);
    bool isSameButNames(program::Type left, program::Type right);
    // tuple_values.cpp (docs/design/tuples.md).
    program::Type withoutNames(program::Type type);
    std::vector<ListPlace> placesAllowed(const std::vector<program::Type>& given, program::Type returned);
    std::vector<ListPlace> looksAllowed(const std::vector<program::Type>& given, program::Type returned);
    std::vector<ListPlace> changesAllowed(const FunctionInfo& info, const std::vector<program::Type>& parameterTypes,
                                          const std::vector<bool>& given, program::Type returned);
    std::string clashMessage(const NamesClash& clash, base::Span left, base::Span right) const;
};

// written_returns.cpp: a first line's `-> look` or `-> mut`, told where nothing it was given could be that.
void checkWrittenReturn(Context& context, FunctionInfo& info);
std::expected<program::Type, ErrorCause> signatureMutChecked(Context& context, const FunctionInfo& info,
                                                             program::Type signature, base::NameId parameter,
                                                             base::Span returnedSpan);

/*
 * Checks one body, the script's or a function's, front to back with a stack of operands, emitting its instructions
 * into the program as it goes (docs/architecture/checker.md). One instance per body.
 */
class BodyChecker {
public:
    // A copy's body; with none, the script's, or, with no function either, a body of its own that never joins the
    // program, for working out the script's consts.
    BodyChecker(Context& context, std::optional<program::FunctionId> function, std::optional<std::uint32_t> copy);
    // The body of a definition nothing called, a type left out: checked for every mistake not built on an untyped
    // parameter, nothing of it joining the program (docs/design/functions.md).
    struct UncalledDefinition {
        std::uint32_t definition = 0;
    };
    BodyChecker(Context& context, UncalledDefinition uncalled);
    // A definition's defaults, checked once where they are written; nothing of them joins the program.
    struct DefinitionDefaults {
        std::uint32_t definition = 0;
    };
    BodyChecker(Context& context, DefinitionDefaults defaults);
    // defaults.cpp: checks each default with the parameters to its left in reach, marking those that told a mistake.
    void checkDefaults(const std::vector<bool>& wanted = {});

    // Checks these nodes at once; for a checker that never pauses, as the script's consts'.
    void checkNodes(parse::NodeRange range);
    // Adds nodes to check, after those added before.
    void queue(parse::NodeRange range);
    // Checks the queued nodes until they run out, or until a call needs a function whose return type must be worked
    // out first: then gives that function, and picks up at the same call when run again.
    std::optional<std::uint32_t> run();
    // While paused, its names are out of reach, so the body checked meanwhile can't see them.
    void hideNames();
    void showNames();
    // Ends the body: its returns worked out and checked, its ranges in the program filled in.
    void finish();
    void finishReturns();
    ErrorCause unknownReturnCause();
    // Works out one of the script's consts, from its statement; for a checker with no body of its own.
    void workOutScriptConst(std::uint32_t id);
    // interfaces.cpp: whether a struct fits an interface it says it does, told if not; or a body to check first. For a
    // checker with no body of its own.
    std::optional<std::uint32_t> checkImplemented(ImplementsLine line);
    std::optional<ImplementsLine> promised(program::Type type, std::uint32_t interface, base::Span at);
    std::optional<std::string> promiseLimit(program::Type type, std::uint32_t interface) const;
    std::optional<std::string> whereHelp(std::uint32_t definition, std::uint32_t interface, base::Span at,
                                         std::optional<std::uint32_t>& needs);
    // struct_blanks.cpp: the same for a type written in a struct's blank.
    std::optional<std::uint32_t> checkWrittenCondition(std::uint32_t interface, const WrittenCondition& written);
    // Ends a checker with no body of its own, as the script's consts': nothing of it stays in the program.
    void finishConsts();

    // A window's new elements, worked out but not yet written: a list, or one value filling it; and where the rows it
    // overwrites lie, none if it holds numbers (windows.cpp).
    struct WindowWrite {
        program::InstructionId value;
        bool fills;
        std::vector<ListPlace> rows = {};
    };

private:
    enum class FrameKind : std::uint8_t { ifChain, whileLoop, forLoop };
    struct Frame {
        FrameKind kind;
        base::Position at;
        bool awaitingCondition = false;
        // `for _ in`: the loop has no variable.
        bool ignoresElement = false;
        // A `for` over a list in a variable, or anywhere inside one: it, which can't change size until the loop ends
        // (docs/design/lists.md).
        std::optional<ListPlace> loopedList = std::nullopt;
        // `for p in mut ps`.
        bool changesElements = false;
        std::uint32_t nestedIfs = 0;
        bool hasElse = false;
        bool allBranchesReturn = true;
        std::vector<std::vector<std::pair<base::NameId, Binding>>> branches = {};
    };
    enum class BlockOwner : std::uint8_t { body, branch, loop };
    struct Block {
        BlockOwner owner;
        bool returns = false;
    };
    // A `look` only reads: `row := grid[1]`, `points := ship.points`.
    enum class LocalRole : std::uint8_t { variable, parameter, loopVariable, look, kept, broken };
    // How many `wrap(...)` brackets the node being checked is inside.
    std::uint32_t wrapDepth = 0;
    // How many comparisons the one being checked is inside whose lengths, the inner ones' too, were looked at first.
    std::uint32_t lengthsLookedAt = 0;
    struct PendingReturn {
        Operand constant;
        program::InstructionId value;
        program::InstructionId returnInstruction;
        // A list whose type nothing said yet: the variable it was moved out of.
        std::optional<std::uint32_t> waitingList = std::nullopt;
    };
    // A line of several names, its operands popped: the names, and the value or the values without brackets.
    struct UnpackedLine {
        std::vector<std::uint32_t> targets;
        std::vector<Operand> values;
        bool bare = false;
    };
    // Two of a line's targets, counted from 0: one, and the one whose old contents it takes.
    struct Trading {
        std::uint32_t target;
        std::uint32_t takes;
    };
    // What an `=` of several changes and its new value, written once every value is worked out.
    struct Change {
        Operand target;
        // A list's element, or a part of one; else the place of a variable or its part.
        std::optional<ElementPlace> element;
        Place place;
        program::InstructionId value;
        // Its new value is a list or holds some, and the variable that was moved out of, if any.
        bool givesList = false;
        std::optional<std::uint32_t> movedFrom = std::nullopt;
        // Takes what another of the line's targets holds, `value` then empty (swaps.cpp).
        std::optional<Trading> trade = std::nullopt;
        // Once written, where in an element the part changed lies.
        std::optional<Place> writtenPart = std::nullopt;
        // What a window is written with; `element`, `place` and `value` then say nothing (window_changes.cpp).
        std::optional<WindowWrite> window = std::nullopt;
    };

    // Where a choice's three parts begin, and how far the walk is through one (choices.cpp).
    struct ChoiceNodes {
        std::uint32_t condition;
        std::uint32_t first;
        std::uint32_t second;
        std::uint32_t node;
        // Where the sides' `mut`s are written.
        std::optional<base::Position> firstMut = std::nullopt;
        std::optional<base::Position> secondMut = std::nullopt;
        // A definition's whole value, or a whole side of one; and whether any such side of that line has a `mut`.
        bool isNamed = false;
        bool anyMut = false;
        // Given back by a copy that gives places, so its sides are looked at (numbers_given_back.cpp).
        bool picksPlace = false;
    };
    enum class ChoicePart : std::uint8_t { condition, first, second };
    // A value picked; or an `if`, as lists and places with `mut` need: the line's name defined on each side, or, where
    // it gives none, each side looked at (choice_branches.cpp). Known once the first value is.
    // `nothing`: two calls giving nothing, run as the `if` and `else` they stand for (docs/design/choices.md).
    enum class ChoiceForm : std::uint8_t { value, named, looked, nothing };
    struct OpenChoice {
        ChoiceNodes nodes;
        ChoicePart part = ChoicePart::condition;
        ChoiceForm form = ChoiceForm::value;
        program::InstructionId start = {};
        // Of one looked at: each side's local, the places among the sides, and the first mistake among them.
        std::vector<Binding> sides = {};
        std::vector<Operand> places = {};
        std::optional<ErrorCause> broken = std::nullopt;
        // Why its choiceStart wasn't emitted: the condition's mistake.
        std::optional<ErrorCause> brokenCondition = std::nullopt;
        // Its first value, once checked.
        std::optional<Operand> first = std::nullopt;
    };
    // A choice of lists with no name, by its local: where it is written, and the places it
    // looks at, which moving it moves.
    struct UnnamedChoice {
        base::Span span;
        std::vector<Operand> places;
    };

    struct InputChanged {
        std::uint32_t parameter;
        Operand value;
        // The call gave back the argument itself, if it is this one, not a part of it.
        bool isResult = false;
    };
    // An argument a call may have given back, or the part of it at this path.
    struct GivenInput {
        Operand argument;
        std::vector<std::uint32_t> path;
    };
    // What a call gave back, by its local: the arguments it may be, or parts of them, and each as messages say it,
    // "`a.points`" or "inside `grid`".
    struct GivenLook {
        std::vector<ListPlace> places = {};
        std::vector<std::string> arguments = {};
        // The same places, as the arguments they are in.
        std::vector<GivenInput> inputs = {};
        // Whether it may be none of them.
        bool mayBeNew = true;
        // Its one place without its names, `b.values()`, made by no call.
        bool isValues = false;
        // A window into its one place, `u[1 .. 3]`, made by no call.
        bool isWindow = false;
        // A window over all of a list, which a call gave back whole, or may have; and whether it may be a window too.
        bool isWhole = false;
        bool isMixed = false;
        // Of a list a call gave back: whether it may be a window into one of them.
        bool mayBeWindow = true;
        // A window's list as written, and whether the window may change it: unnamed in a change, or named with `mut`.
        Operand list = {};
        // A window's interval, its ends.
        program::InstructionId ends = {};
        bool changes = false;
        // The `slice` a parameter's or a name's written type says, which made it a window over all of what it names,
        // a list or a slice.
        std::optional<lex::TokenIndex> word = std::nullopt;
        // The copy whose call gave it; none for a window, or what an interface asks for.
        std::optional<std::uint32_t> calledCopy = std::nullopt;
        // The arguments a change to it changes, for a struct or tuple given back, or what a window given back is one
        // over; else empty.
        std::vector<InputChanged> changed = {};
        // Then the call, and the structs with checks its function may tell of (checkedAround).
        program::InstructionId call = {};
        std::vector<program::Type> checkedAround = {};
    };
    // What a list about to be returned may be: an input or a part of one, and the function's own or a part of it, in no
    // list.
    struct HandedOver {
        std::vector<ListPlace> looked = {};
        std::vector<ListPlace> own = {};
    };
    // A call giving a list while not all of the function's returns are known, as of itself: the inputs known then, and
    // its value, or its local if it was a look already.
    struct EarlyCall {
        std::uint32_t called;
        base::Span span;
        std::vector<ListPlace> known;
        std::uint32_t result;
        bool isLocal;
        std::vector<Operand> passed;
        program::InstructionId made;
        bool givenBack = false;
        bool isCopied = false;
    };

    // body.cpp: the walk, blocks and statements.
    void defineParameters(const std::vector<program::Type>& types);
    void defineKeptParameters(const std::vector<std::size_t>& kept);
    // Whether the parameter says `keep`: what it is given is the function's own.
    bool isKept(std::size_t parameter) const;
    // The same of a function called.
    static bool keptBy(const FunctionInfo& called, std::size_t parameter);
    std::vector<program::InstructionId> valuesPassed(const std::vector<Operand>& passed,
                                                     const std::vector<program::Type>& types,
                                                     const std::vector<bool>& muts, const std::vector<bool>& keeps,
                                                     MovedInto into, std::string_view name);
    void startRange(parse::NodeRange range);
    std::optional<std::uint32_t> bodyNeededAt(std::uint32_t node);
    void visit(std::uint32_t node);
    void startBlock();
    void endBlock();
    void endIf();
    std::vector<Binding> bindingsOf(const Binding& binding) const;
    Binding joinBranches(base::NameId name, base::Position ifAt, const std::vector<Binding>& branches);
    void leaveAfterIf(base::NameId name, const Frame& ended);
    void shareStorage();
    TypeRead loopElement(Operand& over);
    std::uint32_t loopLocal(TypeRead element, bool ignored);
    std::expected<void, ErrorCause> elementsChangeable(const Operand& over);
    diagnostics::Reported reportLoopVariable(std::uint32_t local, base::Span span, std::string_view changer);
    const Frame* loopOver(const ListPlace& list);
    std::string loopedText(const ListPlace& changed, const ListPlace& looped);
    std::expected<void, ErrorCause> refuseIfLooped(const ListPlace& list, base::Span span, SizeChange change);
    std::optional<ErrorCause> refuseGivenInLoop(const Operand& list, std::string_view function);
    bool refuseIfReplacedInLoop(const ListPlace& list, base::Span span);
    void endLoop();
    void define(const Operand& binding, Operand value, std::optional<program::Type> declared);
    // Nothing when the name may be defined here; else the cause of its being refused, told or earlier.
    std::expected<void, ErrorCause> mayDefine(base::NameId name, base::Span span, const Operand* value);
    std::expected<void, ErrorCause> mayBeParameter(std::size_t index);
    program::LocalId newLocal(base::NameId name, program::Type type, base::Position at, LocalRole role);
    program::LocalId addLocal(base::NameId name, program::Type type, LocalRole role);
    // The one way to give a local the broken role: with its cause, which its uses then hold.
    program::LocalId newBrokenLocal(base::NameId name, program::Type type, base::Position at, ErrorCause cause);
    program::LocalId addBrokenLocal(base::NameId name, program::Type type, ErrorCause cause);
    // The cause of what is unknown in a body nothing called, or in one checked where it is written, whose types stand
    // for any; anywhere else, a compiler bug.
    ErrorCause unknown() const;
    // TEMPORARY (error-operands, taken out before merging): a silent path whose message is told elsewhere, later.
    [[noreturn]] static ErrorCause toldLater(const char* where);
    void assign(std::uint32_t node);
    std::optional<program::InstructionId> assignedValue(std::uint32_t node, const Operand& target, Operand value);
    void writeTo(const Place& place, program::InstructionId value);
    void noteElementUse(std::uint32_t node, ElementUse use);
    void notePrintedElements(std::uint32_t callStart);
    std::vector<std::uint32_t> argumentsOf(std::uint32_t callStart) const;
    ElementUse elementUse(std::uint32_t node) const;
    std::optional<ElementPlace> elementPlace(const Operand& value);
    Operand holderOf(const ElementPlace& place, base::Span span);
    Operand lookedAt(const Operand& value);
    std::optional<std::uint32_t> changeableHolder(const Operand& value);
    std::optional<ListPlace> placeOfList(const Operand& list);
    ListPlace placeOfVariable(std::uint32_t local);
    ListPlace placeOfPart(const Place& place);
    std::string nameOfPlace(const ListPlace& place);
    std::string nameOfParts(program::Type type, std::span<const std::uint32_t> path) const;
    std::uint32_t lookAt(const Operand& value);
    std::span<const std::uint32_t> pathAt(std::uint32_t start) const;
    std::expected<std::uint32_t, ErrorCause> listToChange(const Operand& list, base::Span call, SizeChange change);
    void replaceListElement(std::uint32_t node, const Operand& target, const ElementPlace& place, Operand value);
    std::optional<program::InstructionId> listForElement(const Operand& target, Operand value);
    std::expected<std::optional<program::InstructionId>, ErrorCause> givenToWaiting(Operand& element,
                                                                                    const Operand& value);
    std::optional<Place> writeElement(const Operand& target, const ElementPlace& place, program::InstructionId stored);
    void checkElement(const Operand& target, const ElementPlace& place, const std::optional<Place>& part);
    void assignElement(std::uint32_t node, const Operand& target, const ElementPlace& place, const Operand& value);
    // `changer` is the function a call gives the target to, as a `mut` argument; empty for a line changing it itself.
    std::expected<std::uint32_t, ErrorCause> changeableLocal(const Operand& target, std::string_view changer = {});
    void defineConst(std::uint32_t node);
    void takeBack(std::uint32_t formulaStart);
    Operand workedOut(const Operand& value, std::optional<program::Type> declared, std::uint32_t node,
                      const Operand& binding);
    ConstFormula workOutFrom(std::uint32_t formulaStart);
    void noteConstChecks(const ConstFormula& formula, base::Span whole);
    std::optional<Operand> heldByConst(const Operand& value, const ConstFormula& formula);
    void buildChecked(const Operand& value, program::Type type);
    Operand constUsed(const Operand& held, base::Span span);
    diagnostics::Reported reportNotConstant(const Operand& value, std::uint32_t definitionNode,
                                            const ConstFormula& formula);
    diagnostics::Reported reportDefaultStops(const KnownStop& stop, base::Span span);
    void tryDefaultsOfConst(const Operand& written, program::Type type);
    bool needsItsBody(std::uint32_t callee) const;
    diagnostics::Reported reportCallInConst(base::Span span, base::Span calleeName);
    Operand typedConst(const Operand& held, program::Type declared);
    std::optional<diagnostics::Reported> reportPartsOutside(const Operand& held, program::Type declared);
    // returns.cpp: returns, and a return type worked out from them.
    void returnValue(const Operand& returned);
    void returnNothing(base::Span span);
    void reportGivesNothing(const Operand& value);
    void noteReturnWord(base::Span span);
    void noteBaseCase(base::Span returnSpan);
    void breakReturn(const ErrorCause& told);
    void settleReturnType(program::Type type, base::Span at);
    diagnostics::Reported reportPendingDiffers(const PendingReturn& pending, program::Type type);
    std::string describePending(const PendingReturn& pending);
    void redoPending(const Operand& written, program::InstructionId at, program::Type type);
    std::optional<program::Type> pendingGuess();
    std::optional<Operand> joinedReturns(const Operand& left, const Operand& right);
    std::optional<Operand> joinedTuples(const Operand& left, const Operand& right);
    Operand joinedIntervals(const Operand& left, const Operand& right);
    std::optional<Operand> joinedLists(const Operand& left, const Operand& right);
    // returned_looks.cpp: lists given back by the function they were given to.
    const GivenLook* givenLook(const Operand& value) const;
    bool comesFromGiven(const ListPlace& place, bool byNumbers = false);
    std::vector<ListPlace> looksGivenBy(std::uint32_t called) const;
    std::vector<ListPlace> looksGivenBy(std::uint32_t called, const std::vector<program::Type>& given,
                                        program::Type returns);
    CopyInfo changesAsked(const FunctionInfo& called, const std::vector<program::Type>& types,
                          const std::vector<Operand>& passed, std::optional<std::uint32_t> writtenAt);
    Operand callAsked(const FunctionInfo& called, std::vector<Operand> passed, base::Span span,
                      std::optional<std::uint32_t> writtenAt);
    Operand lookAtGiven(const std::vector<ListPlace>& given, bool mayBeNew, program::InstructionId result,
                        program::Type type, const std::vector<Operand>& passed, base::Span span, bool isPlace = false);
    Operand givenAt(std::uint32_t local, const std::vector<ListPlace>& given, bool mayBeNew,
                    const std::vector<Operand>& passed, base::Span span);
    program::InstructionId readFromKept(program::InstructionId read);
    void keepForResult(const std::vector<ListPlace>& given, bool isOpen, const std::vector<program::Type>& types,
                       std::vector<Operand>& passed, bool givesPlaces = false);
    Operand resultOf(std::uint32_t called, const std::vector<ListPlace>& given, program::InstructionId result,
                     program::Type type, const std::vector<Operand>& passed, base::Span span);
    void nameGivenLook(const Operand& binding, const Operand& value, std::optional<program::Type> declared);
    std::string describeGiven(const GivenLook& look) const;
    std::string sayLooked(const GivenLook& look) const;
    diagnostics::Reported reportGivenLook(std::uint32_t local, base::Span span, std::string_view changer);
    diagnostics::Reported reportGivenMoved(const Operand& value);
    bool gatherHanded(const ListPlace& place, HandedOver& found);
    std::size_t parameterCount() const;
    std::string sayGiven(const Operand& argument, std::span<const std::uint32_t> path);
    std::optional<ErrorCause> mayGiveInputBack(const Operand& value);
    program::InstructionId giveInputBack(const Operand& value, HandedOver found);
    void handOverArguments(const EarlyCall& call, program::Type type, HandedOver& found);
    bool isNameless(const EarlyCall& call) const;
    void noteLooksInto(const ListPlace& place);
    void noteGivesNew();
    void noteResultCopied(const Operand& value);
    void settleLooksInto();
    void checkKnown(std::uint32_t called, const EarlyLook& early);
    void expectLooks(std::uint32_t called, EarlyLook early);
    void reportKnownTooLate(std::uint32_t called, base::Span span, const ListPlace& place);
    // returned_lists.cpp: new lists given back.
    std::optional<ErrorCause> mayGiveBack(Operand& value, std::optional<program::Type> wanted);
    program::InstructionId giveBack(const Operand& value, program::Type type);
    void returnWaiting(const Operand& value);
    std::optional<program::Type> pendingListGuess();
    void settlePendingList(const PendingReturn& pending, program::Type type, base::Span at);
    void reportUntypedReturns();
    // A call of itself, made since the last return, settled its type from the written numbers returned so far.
    void takeSettledReturnType();
    void takeSettledStructs();
    void noteReturnType();
    void noteReturnGuess();
    void checkValueUsed(std::uint32_t statement, const Operand& alone);
    void statementReturns(bool returns);
    void loopJump(std::uint32_t node);
    Operand pop();
    // The function being checked, found again each time: checking another may move it.
    program::Function& body();

    // expressions.cpp: operands, operators and calls.
    Operand resolve(base::NameId name, base::Span span);
    diagnostics::Reported reportAmbiguousField(base::NameId name, base::Span span);
    Operand undefined(base::NameId name, base::Span span);
    Operand annotation(const Operand& type);
    Operand annotationAt(std::uint32_t node);
    // Nothing for a value; otherwise the cause: what it is instead told, or an error's own.
    std::expected<void, ErrorCause> isValue(const Operand& operand);
    std::expected<void, ErrorCause> areValues(std::initializer_list<const Operand*> operands);
    std::optional<program::Type> typeOf(const Operand& operand) const;
    bool fits(const Operand& operand, program::Type type) const;
    // As the free describe, and a built type by its name: "an Interval[f64]".
    std::string describe(program::Type type) const;
    std::string describeOperand(const Operand& operand) const;
    std::string writtenTupleName(const Operand& tuple, std::size_t depth) const;
    diagnostics::Reported reportUnsaidStruct(const Operand& made);
    Operand callWrap(const Operand& callee, const std::vector<Operand>& arguments);
    Operand goneRound(const Operand& operand, program::Type type) const;
    program::InstructionId materialize(const Operand& operand, program::Type type);
    program::Type defaultType(const Operand& operand) const;
    program::InstructionId emit(program::Instruction instruction);
    program::InstructionId constant(const Operand& operand, program::Type type);
    // Whether a written whole number is outside the type, reported if so.
    std::optional<diagnostics::Reported> reportIfOutside(const Operand& operand, program::Type type,
                                                         std::vector<diagnostics::Help> help = {});
    Operand valueOperand(program::InstructionId id, program::Type type, base::Span span) const;
    // `true` or `false`: a bool known while compiling, so a const may hold it.
    Operand boolOperand(bool value, base::Span span);
    Operand prefix(std::uint32_t node, const Operand& operand);
    Operand infix(std::uint32_t node, const Operand& left, const Operand& right);
    Operand arithmetic(lex::TokenKind op, base::Span opSpan, const Operand& left, const Operand& right);
    program::Type arithmeticType(const Operand& left, const Operand& right) const;
    bool meets(const Operand& value, program::Type type, StructAs structs = StructAs::tuple) const;
    program::InstructionId widened(const Operand& value, program::Type type, base::Span at);
    program::InstructionId widenedLook(program::InstructionId whole, program::Type from, program::Type to,
                                       base::Span at);
    bool takes(const FunctionInfo& called, std::size_t parameter, const Operand& value, program::Type type) const;
    diagnostics::Reported reportWrongArgument(const FunctionInfo& called, std::size_t parameter,
                                              const Operand& argument, program::Type type);
    // powers.cpp: `^` and `fastPower`.
    Operand power(base::Span opSpan, const Operand& number, const Operand& exponent);
    Operand wholePower(base::Span opSpan, const Operand& number, const Operand& exponent, base::Span span);
    Operand callFastPower(const Operand& callee, const std::vector<Operand>& arguments, base::Span callSpan);
    Operand foldPower(const base::BigInteger& number, const base::BigInteger& exponent, base::Span span);
    Operand decimalPower(base::Span opSpan, const Operand& number, const Operand& exponent);
    Operand writtenDecimal(base::Span span);
    diagnostics::Reported reportTooLarge(base::Span span, program::Type type);
    std::optional<diagnostics::Reported> reportTooLargeForF64(std::initializer_list<const Operand*> numbers);
    Operand foldDecimalPower(const Operand& number, const Operand& exponent, base::Span span);
    Operand foldWholeExponent(const WholeExponentPowers& powers, const Operand& number, const Operand& exponent,
                              base::Span span);
    program::InstructionId wholeExponent(const Operand& exponent);
    // A written whole number past the setting wholeNumberBits, reported; gives an error operand.
    Operand tooLargeToWorkOut(base::Span span);
    Operand convert(base::Span arrowSpan, const Operand& value, const Operand& target);
    Operand foldNumbers(lex::TokenKind op, const Operand& left, const Operand& right);
    void warnWrittenZero(const Operand& divisor, std::optional<double> result, base::Span division);
    Operand comparison(lex::TokenKind op, base::Span opSpan, const Operand& left, const Operand& right,
                       std::optional<program::InstructionId> chainSoFar = std::nullopt);
    program::Type comparedType(const Operand& side, const Operand& other) const;
    // A comparison against a written number, made exact: `typed operation bound`, or its answer for every value.
    struct ExactComparison {
        std::optional<bool> answer = {};
        std::string why = {};
        program::Op operation = program::Op::equal;
        Operand bound = {};
    };
    program::InstructionId againstWritten(program::Op operation, program::Type type, program::InstructionId typedValue,
                                          const Operand& written);
    ExactComparison wholeAgainstWritten(program::Op operation, program::Type type, const Operand& written);
    ExactComparison decimalAgainstWritten(program::Op operation, program::Type type, const Operand& written);
    ExactComparison pastEveryDecimal(program::Op operation, program::Type type, const Operand& written);
    static base::BigInteger wholeBound(double whole);
    static bool holds(program::Op operation, const base::BigInteger& left, const base::BigInteger& right);
    // list_equality.cpp: whole lists by `==` and the like.
    bool holdsNumber(program::Type type, const Operand& number);
    program::Type meetingType(const std::vector<const Operand*>& written, program::Type own, program::Type other);
    program::Type comparedListType(const Operand& side, program::Type other);
    std::optional<std::pair<program::Type, program::Type>> uncomparable(lex::TokenKind op, program::Type left,
                                                                        program::Type right);
    std::optional<ErrorCause> elementsTold(lex::TokenKind op, std::pair<program::Type, program::Type> elements,
                                           base::Span opSpan, const Operand& left, const Operand& right);
    Operand listComparison(lex::TokenKind op, base::Span opSpan, Operand left, Operand right,
                           std::optional<program::InstructionId> chainSoFar);
    Operand* chainedSide(Operand& chain);
    std::expected<program::FunctionId, ErrorCause> listComparer(lex::TokenKind op, program::Type left,
                                                                program::Type right, base::Span at);
    std::optional<ErrorCause> compareElements(lex::TokenKind op, program::Type left, program::Type right,
                                              base::Span at);
    program::InstructionId wholeNumber(std::int64_t number);
    Operand hiddenParameter(program::Type type, base::Span at);
    Operand elementAt(const Operand& list, program::LocalId position, base::Span at);
    void eachPosition(program::InstructionId count, base::Span at, const std::function<void(program::LocalId)>& body);
    // list_order.cpp: which lists `<` and the like compare.
    bool neverOrdered(program::Type type) const;
    std::optional<ErrorCause> refuseUnorderedLists(base::Span opSpan, const Operand& left, program::Type leftType,
                                                   const Operand& right, program::Type rightType);
    // list_lengths.cpp: the lengths they look at first.
    SideName sideName(const Operand& side, std::string_view place) const;
    SideName insideName(const SideName& name, const Operand* side, std::size_t position) const;
    bool hasLengths(program::Type type) const;
    std::optional<ErrorCause> refuseUnmatched(base::Span opSpan, const Operand* left, const SideName& leftName,
                                              const Operand* right, const SideName& rightName);
    void checkLengths(base::Span opSpan, Operand& left, const SideName& leftName, Operand& right,
                      const SideName& rightName);
    void checkLengthsMatch(base::Span opSpan, const Operand& left, const SideName& leftName, const Operand& right,
                           const SideName& rightName);
    void checkRowsMatch(base::Span opSpan, const Operand& left, const SideName& leftName, const Operand& right,
                        const SideName& rightName);
    std::uint32_t stepsInside(program::Type type) const;
    program::Type rowFound(program::Type list);
    program::FunctionId rowFinder(program::Type left, program::Type right, base::Span at);
    void findInElements(const Operand& left, const Operand& right, base::Span at, std::vector<RowStep>& steps,
                        program::Type gives);
    void findInside(const Operand& left, const Operand& right, base::Span at, std::vector<RowStep>& steps,
                    program::Type gives);
    Operand chainedComparison(std::uint32_t node, const Operand& left, const Operand& right);
    bool chainGoesOn(std::uint32_t node) const;
    Operand interval(std::uint32_t node, const Operand& left, const Operand& right);
    program::InstructionId makeInterval(std::uint32_t node, program::InstructionId start, program::InstructionId end,
                                        program::Type type);
    Operand range(base::Span opSpan, const Operand& interval, const Operand& step);
    Operand membership(const Operand& number, const Operand& interval);
    // empty_intervals.cpp: the warnings for an interval or range whose written ends give nothing.
    struct WrittenEnds {
        base::BigInteger start;
        base::BigInteger end;
        bool openStart = false;
        bool openEnd = false;
        base::Span startSpan;
        base::Span opSpan;
        base::Span endSpan;
    };
    void noteRangeInterval(std::uint32_t node);
    void noteWrittenEnds(Operand& made, std::uint32_t node, const Operand& start, const Operand& end);
    void warnIfEmptyRange(const Operand& interval, const Operand& step, base::Span span);
    void warnIfNoWholeInside(const Operand& over);
    std::string writtenRange(const WrittenEnds& ends, const base::BigInteger& step) const;
    static bool rangeIsEmpty(const WrittenEnds& ends, const base::BigInteger& step);
    void startShortCircuit(std::uint32_t logicNode);
    Operand endShortCircuit(const Operand& left, const Operand& right);
    std::expected<program::InstructionId, ErrorCause> condition(const Operand& operand);
    // choices.cpp: `if c then a else b`.
    void noteChoice(std::uint32_t node);
    void followChoices();
    void startChoice(OpenChoice& open);
    void endFirstValue();
    Operand endChoice(std::uint32_t node);
    std::optional<program::Type> sharedType(const Operand& first, const Operand& second);
    static bool isWrittenNumber(const Operand& operand);
    Operand writtenChoice(const Operand& first, const Operand& second, base::Span span);
    void makeWrittenChoice(const Operand& choice, program::Type type);
    bool holdsChoice(program::Type type, const Operand& choice);
    Operand call(std::uint32_t node);
    // `changed`: the target of an `=`, an element changed, not read.
    Operand index(base::Span closeSpan, ElementUse use);
    // lists.cpp (docs/design/lists.md): made from the elements on the stack; read by position, `last` and `len`.
    Operand list(base::Span closeSpan);

    Operand listOf(std::vector<Operand> elements, base::Span span);

    // One thing where `f64*` takes a list too (one_or_many.cpp).
    bool isOneThing(const Operand& value) const;

    Operand asSeveral(const Operand& value) const;

    void takeOneAsSeveral(const FunctionInfo& called, OrderedArguments& arguments) const;

    std::optional<ErrorCause> refuseLentAlone(const Operand& value, std::string_view name);

    std::string describeSeveral(program::Type list) const;

    std::vector<diagnostics::Help> sayGivesSeveral(program::Type one, const Operand& other) const;
    program::InstructionId makeList(const std::vector<Operand>& elements, program::Type type, base::Span span);
    program::InstructionId makeListOf(const std::vector<program::InstructionId>& values, program::Type type,
                                      base::Span span);
    bool holdsMadeList(const Operand& written) const;
    std::optional<program::Type> sharedElement(const std::vector<const Operand*>& values);
    diagnostics::Reported reportElementClash(const std::vector<Operand>& elements);
    diagnostics::Reported reportElementMisfit(const Operand& list, program::Type type);
    Operand listElement(const Operand& list, const std::vector<Operand>& inside, base::Position at, base::Span span);
    std::expected<void, ErrorCause> isPosition(const Operand& position);
    Operand lastPosition(base::Span span);
    // windows.cpp: windows into a list, `u[1 .. 3]`.
    Operand window(const Operand& list, const Operand& ends, base::Position at, base::Span span);
    void defineSliceInputs();
    bool isWindowEnds(const std::vector<Operand>& inside) const;
    GivenLook* windowLook(const Operand& value);
    bool isWindowOfNumbers(const Operand& value);
    std::optional<ListPlace> placeOfContents(const Operand& value);
    bool mayResizeAround(const Operand& changed, const Operand& list);
    std::vector<const GivenLook*> windowsOf(const Operand& value);
    const GivenLook* pickedWindow(const Operand& value);
    bool refuseMixedPick(const Operand& target, const Operand& value);
    Operand windowOverAll(const Operand& given, base::Span span, lex::TokenIndex word);
    Operand asSlice(const Operand& value, lex::TokenIndex word);
    void refuseSliceUnneeded(const Operand& binding, const Operand& value, const Operand& declared);
    std::optional<Operand> windowChanging(std::uint32_t local, base::Span span);
    bool nameChangingWindow(const Operand& binding, const Operand& value, base::Position mutAt);
    std::optional<ErrorCause> refuseWindowResized(const Operand& target);
    void writeIntoWindow(std::uint32_t node, const Operand& target, Operand value);
    std::optional<WindowWrite> windowWrite(const Operand& target, Operand value);
    std::optional<WindowWrite> listWrite(const Operand& target, Operand value);
    std::optional<std::vector<ListPlace>> rowsOverwritten(const Operand& target);
    std::optional<WindowWrite> fillWrite(const Operand& target, const Operand& value);
    void writeWindow(const Operand& target, const WindowWrite& write, base::Position at);
    bool refuseWrongLength(const Operand& target, const Operand& value);
    std::optional<std::int64_t> writtenLength(const Operand& value);
    std::optional<std::int64_t> windowLength(const GivenLook& window);
    // window_apart.cpp: two windows of a list given to one call that changes one.
    bool isWindowPair(const Operand& one, const Operand& other);
    std::expected<bool, ErrorCause> windowsMayMeet(const std::string& start, const Operand& one, const Operand& other,
                                                   std::vector<diagnostics::Help> help);
    MeetingTold windowsMeeting(const Operand& one, const Operand& other);
    bool isElementBeside(const Operand& element, const Operand& window);
    MeetingTold elementMeeting(const Operand& element, const Operand& window);
    WrittenWindowEnds writtenEndsOf(program::InstructionId ends);
    std::optional<std::int64_t> writtenWhole(program::InstructionId value);
    void checkWindowsApart(const ApartPair& pair, const std::vector<Operand>& passed,
                           const std::vector<program::InstructionId>& addresses);
    // written_returns.cpp: `-> mut List[f64]`.
    std::optional<ErrorCause> refuseUnsaid(const Operand& value);
    // windows_given_back.cpp: `middle(u)[0] = 99`.
    bool changesItsPlace(const Operand& value);
    void noteWayBack(const Operand& value);
    bool mayBeWhole(const Operand& value);
    bool mayBeWindow(const Operand& value);
    bool isOnlyRead(const Operand& target);
    const GivenLook* windowAmong(const Operand& value);
    static bool givesWayBack(const CopyInfo& gives);
    Operand givenToChange(const Operand& value, const std::vector<ListPlace>& given, const std::vector<Operand>& passed,
                          program::InstructionId call, const CopyInfo& gives);
    void noteWaysBack(const Operand& result, const std::vector<ListPlace>& given, const std::vector<Operand>& passed,
                      program::InstructionId call);
    bool nameWayBack(const Operand& binding, const Operand& value, base::Position mutAt);
    Operand windowGivenBack(const Operand& result, const std::vector<ListPlace>& given,
                            const std::vector<Operand>& passed, program::InstructionId call, const CopyInfo& gives);
    Operand partOfArgument(const Operand& argument, const std::vector<std::uint32_t>& path, program::Type type);
    std::string describeWindowed(const GivenLook& window) const;
    std::string describePlaceGiven(const GivenLook& look, program::Type type) const;
    std::optional<diagnostics::Reported> reportNoWayBack(const Operand& value);
    // checks_given_back.cpp: a struct with checks around a window given back, which only the function knows.
    bool hasCheckLines(program::Type type) const;
    std::vector<program::Type> checkedAround(const std::vector<ListPlace>& places,
                                             const std::vector<program::Type>& inputs);
    void tellHolders(const Operand& value);
    void checkOrTell(program::Type type, std::uint32_t local, std::vector<std::uint32_t> path, base::Span at);
    void checkGivenHolders(const GivenLook& given, base::Span at);
    void tellHoldersOfItself(const EarlyCall& call, program::InstructionId made);
    // numbers_given_back.cpp: `cell(u, 1) = 99`.
    std::uint32_t placeStart(std::uint32_t node) const;
    void noteChangedCall(std::uint32_t node);
    void noteReturnedPlace(std::uint32_t node);
    bool mayBePlace(std::uint32_t node) const;
    void noteChangedArguments(std::uint32_t callStart);
    bool changesCall(std::uint32_t node, program::Type gives) const;
    bool changesWhole(std::uint32_t node) const;
    bool mayGivePlace(std::uint32_t made) const;
    bool givesWindowBack(const std::vector<ListPlace>& given, const std::vector<Operand>& passed);
    std::uint32_t placeCopyOf(std::uint32_t made, base::Span callSpan);
    bool givesPlaces() const;
    bool returnsPlaces() const;
    diagnostics::Help ownInstead(std::string_view written, program::Type type) const;
    diagnostics::Reported reportChangedInItself(std::string_view name, base::Span call, program::Type type);
    // window_calls.cpp: windows given to functions that change them.
    void noteWindowCalls(const FunctionInfo& called, const Operand& callee, const OrderedArguments& arguments,
                         std::uint32_t made, base::Span callSpan);
    void noteSizeChange(const Operand& list, SizeChange change, base::Span at);
    std::vector<std::uint32_t> parametersThatAre(const Operand& list);
    program::InstructionId listLength(const Operand& list);
    Operand listMethodNamed(std::uint32_t node, const Operand& list, base::Span span);
    Operand callListMethod(const Operand& callee, const std::vector<Operand>& arguments, base::Span span);
    Operand callAppend(const Operand& callee, const std::vector<Operand>& arguments, base::Span span);
    Operand callRemove(const Operand& callee, const std::vector<Operand>& arguments, base::Span span);
    struct RemoveArguments {
        Operand position;
        std::optional<Operand> keepOrder = std::nullopt;
    };
    std::expected<RemoveArguments, ErrorCause> removeArguments(const Operand& callee,
                                                               const std::vector<Operand>& arguments);
    std::expected<std::uint32_t, ErrorCause> listToShorten(const Operand& list, base::Span span);
    const Operand* listOfLast() const;
    // remove_where.cpp: every element a condition holds for, taken out.
    program::Type conditionOn(program::Type listType);
    std::optional<std::uint32_t> conditionNeeds(const Operand& callee, const std::vector<Operand>& arguments);
    std::expected<void, ErrorCause> isConditionOn(const Operand& condition, program::Type asked);
    Operand asked(const Operand& condition, const Operand& element, base::Span span);
    Operand callRemoveWhere(const Operand& callee, const std::vector<Operand>& arguments, base::Span span);
    // lists.cpp again.
    Operand callReserve(const Operand& callee, const std::vector<Operand>& arguments, base::Span span);
    Operand callCopy(const Operand& callee, const std::vector<Operand>& arguments, base::Span span);
    Operand callRoomMethod(const Operand& callee, const std::vector<Operand>& arguments, base::Span span);
    std::expected<program::InstructionId, ErrorCause> reserveCount(const Operand& count);
    Operand callLength(const Operand& callee, const std::vector<Operand>& arguments, base::Span callSpan);
    std::optional<ErrorCause> listNotBuiltYet(const Operand& value, std::string_view before,
                                              std::string_view after = "");
    bool holdsList(const Operand& value) const;
    // list_arguments.cpp: lists a call only looks at, and what it may not change meanwhile.
    std::optional<ErrorCause> settleArgument(Operand& argument, std::optional<program::Type> wanted);
    diagnostics::Help copyOfLookedAt(std::string_view why, const Operand& list);
    Meeting lyingInList(const Operand& changed, const Operand& list);
    std::expected<std::vector<ApartPair>, ErrorCause> listsLookedAtApart(const FunctionInfo& called,
                                                                         const OrderedArguments& arguments);
    std::vector<ReadBeside> noteListsChangedUnread(const OrderedArguments& arguments, const FunctionInfo& called);
    void noteChangedUnreadOnLine(const Operand& changed, std::size_t at, std::vector<ReadBeside>& apart);
    std::optional<ErrorCause> mayLook(Operand& argument, std::optional<program::Type> wanted, bool changes);
    void noteChangedUnread(Operand& waiting, const Operand& changed, ChangedArgument argument,
                           std::vector<ReadBeside>& apart);
    std::optional<ApartPair> readApartByRun(const Operand& waiting, const Operand& changed, bool isTarget);
    void checkReadsApart(const std::vector<ReadBeside>& reads, const std::vector<Operand>& passed,
                         const std::vector<program::InstructionId>& values);
    std::string saidChangedAfterRead(std::string_view changed, std::string_view read);
    std::string saidResizedAfterLookUp(std::string_view changed, std::string_view lookedUp, bool isList);
    std::optional<ErrorCause> refuseChangedUnread(const Operand& list);
    diagnostics::Reported reportResized(const Operand& lookedUp);
    std::expected<bool, ErrorCause> listAndPartMayMeet(const std::string& start, const Operand& whole,
                                                       const Operand& part, std::vector<diagnostics::Help> help);
    MeetingTold listAndPartMeeting(const Operand& whole, const Operand& part);
    Operand named(const Operand& value);
    Operand whereItLies(const Operand& value);
    bool liesByItself(const ListPlace& whole, const ListPlace& part);
    std::optional<Operand> listAround(const Operand& part);
    Operand outTo(const ListPlace& whole, const Operand& part);
    void checkPartApart(const ApartPair& pair, const std::vector<Operand>& passed,
                        const std::vector<program::InstructionId>& addresses);
    void checkOutwards(const ListPlace& whole, program::Instruction check, const Operand& part);
    // moves.cpp (docs/design/memory.md): `b := a` hands a list over, and `b = a` to a variable already holding one.
    bool isListVariable(const Operand& value) const;
    bool isListPart(const Operand& value) const;
    program::Type typeOfLocal(std::uint32_t local);
    std::optional<ErrorCause> mayMove(Operand& list, const std::string& target, std::optional<program::Type> declared);
    std::optional<ErrorCause> mayOwn(Operand& value, const std::string& target, std::optional<program::Type> wanted);
    diagnostics::Reported reportMovedOut(const Operand& list);
    diagnostics::Reported reportParameterMoved(const Operand& list);
    program::InstructionId own(const Operand& value, program::Type type, MovedInto into, const std::string& to = "");
    program::InstructionId takeList(const Operand& list);
    program::InstructionId takePart(const Operand& value);
    void noteListMade(const Place& place, base::Span span);
    void noteMoved(const Operand& list, MovedInto into, const std::string& to);
    void noteStillRead(const ListPlace& moved);
    void notePartInLooks(const ListPlace& part, FlowEvent::Kind kind, base::Span span);
    // What an `=` gives a list variable or field, and the variable it was moved out of, if any.
    struct GivenList {
        program::InstructionId value;
        std::optional<std::uint32_t> movedFrom = std::nullopt;
    };
    std::optional<GivenList> givenList(const Place& place, const Operand& target, Operand value);
    void noteListGiven(const Place& place, base::Span span, bool movedAway);
    void reportUsedAfterMove(const FlowEvent& move, const FlowEvent& use);
    void reportNotRefilled(const FlowEvent& move, std::uint32_t leftAt);
    // waiting_lists.cpp (docs/design/lists.md): `results := []` or `v := [0, 0]`, its type settled by what it is
    // given first.
    bool leavesWaiting(const Operand& value);
    Operand writtenSoFar(std::uint32_t local, base::Span span);
    std::optional<program::Type> knownAlone(const WaitingKind& kind);
    WaitingKind writtenKind(const Operand& value);
    void makeWaitingList(base::NameId name, base::Span nameSpan, const Operand& list);
    program::LocalId addWaitingList(base::NameId name, base::Span nameSpan, const Operand& list);
    struct WaitingList;
    program::InstructionId emitWaiting(WaitingList& waiting, const Operand& value, const WaitingKind& kind,
                                       std::vector<std::uint32_t>& path);
    program::InstructionId emitWritten(const Operand& number);
    bool isWaiting(const Operand& list) const;
    OrderedArguments waitingAsWritten(const FunctionInfo& called, OrderedArguments arguments);
    void settleBlankLists(const FunctionInfo& called, OrderedArguments& arguments);
    void noteWaitingRead(std::uint32_t local, program::InstructionId read);
    std::optional<WaitingPlace> waitingPlace(const Operand& value);
    void noteChangedElement(const Operand& element);
    void noteWaitingLook(program::LocalId look, const Operand& element);
    void noteWaitingWindow(Operand& look, const Operand& list, program::InstructionId made);
    std::optional<ErrorCause> settleWhole(Operand& list);
    ErrorCause breakWaiting(std::uint32_t local, ErrorCause told);
    // given_broken.cpp: `xs.append(speed)`, `xs` still waiting and no `speed`.
    void noteGivenBroken(const Operand& target, const ErrorCause& told);
    bool typeFromBroken(const Operand& value, std::optional<program::Type> written);
    void noteCallBroken(const FunctionInfo& called, const std::vector<Operand>& arguments, const ErrorCause& told);
    void noteTargetsGivenBroken(std::uint32_t target, const ErrorCause& told);
    Operand unknownCallBroken(const Operand& callee, const std::vector<Operand>& arguments, const ErrorCause& told);
    // unread_lines.cpp: `return x / 2 * 3`, which the parser gave up on.
    void skipUnreadLine(std::uint32_t node);
    void noteMayHaveReturned(const ErrorCause& told);
    void noteNamesUnread(lex::TokenIndex first, const ErrorCause& told);
    void breakNamesMade(lex::TokenIndex first, const ErrorCause& told);
    // Whether nothing says yet what a list holds.
    bool holdsUnknown(const Operand& value) const;
    bool callsUnknownOnRow(const Operand& list) const;
    ErrorCause reportUnknownList(std::uint32_t local, std::size_t lists, base::Span span);
    diagnostics::Reported reportUntypedChoice(std::uint32_t local);
    std::optional<ErrorCause> readWaiting(Operand& value, base::Span span);
    std::optional<ErrorCause> changeInside(const Operand& list, base::Span span);
    std::expected<bool, ErrorCause> waitsAfter(const WaitingPlace& place, const WaitingKind& given,
                                               const Operand& value);
    std::expected<std::optional<program::InstructionId>, ErrorCause> giveWaiting(const WaitingPlace& place,
                                                                                 const Operand& value);
    program::InstructionId emitGiven(const WaitingPlace& place, const Operand& value);
    void settleAs(std::uint32_t local, program::Type declared, base::Span at);
    void settleList(std::uint32_t local, program::Type list, base::Span at);
    void retypeWritten(program::InstructionId id, const Operand& number, program::Type type, std::uint32_t local);
    void settleWaitingLists();
    // Lists named in every branch of an `if`.
    struct BranchesKind {
        WaitingKind kind;
        // The last branch that said something new.
        base::Span at;
        // No branch's written numbers become another type by what another branch says.
        bool keepsNumbers = true;
    };
    std::optional<BranchesKind> kindOfBranches(const std::vector<Binding>& branches);
    void settleBranches(const std::vector<Binding>& branches, const BranchesKind& together);
    void breakEmptyLists(const std::vector<Binding>& branches, const ErrorCause& told);
    void setWaitingType(std::uint32_t local, const WaitingList& waiting, program::Type type);
    std::string becameText(std::uint32_t local, const Operand& value);
    // Tuples (docs/design/tuples.md): made from the parts on the stack; a part read by its written number or name.
    Operand tuple(base::Span closeSpan);
    Operand readNow(const Operand& part, MovedInto into, const std::string& to = "");
    program::InstructionId makeTuple(const std::vector<Operand>& parts, program::Type type);
    program::InstructionId makeTupleOf(const std::vector<program::InstructionId>& values, program::Type type);
    Operand tupleType(const std::vector<Operand>& parts, base::Span span);
    static std::vector<PartName> partNames(const std::vector<Operand>& parts);
    Operand tupleComparison(lex::TokenKind op, base::Span opSpan, const Operand& left, const Operand& right,
                            std::optional<program::InstructionId> chainSoFar);
    std::optional<ErrorCause> refuseUnordered(lex::TokenKind op, const Operand& left, const Operand& right);
    // A value that doesn't fit `type`: clashing tuple names said as such, else `otherwise`; `target` is what takes it.
    diagnostics::Reported reportMisfit(const Operand& value, program::Type type, base::Span target,
                                       std::string otherwise);
    Operand held(const Operand& part);
    static bool isAllNumbers(const Operand& operand);
    Operand besideParts(const Operand& side, const Operand& other);
    Operand partsComparison(lex::TokenKind op, base::Span opSpan, const Operand& left, const Operand& right,
                            std::optional<program::InstructionId> chainSoFar = std::nullopt);
    Operand partAt(const Operand& tuple, const std::vector<Operand>& inside, base::Span span);
    Operand partNamed(std::uint32_t node, const Operand& tuple);
    Operand readPlaceAt(Place place, program::Type type, base::Span span);
    // interval_ends.cpp.
    std::optional<Operand> endNamed(std::uint32_t node, const Operand& whole, base::Span span);
    std::optional<diagnostics::Reported> reportEndChanged(const Operand& target);
    // tuple_values.cpp.
    std::optional<Operand> valuesNamed(std::uint32_t node, const Operand& tuple);
    void dropNames(Operand& written);
    Operand callValues(const Operand& callee, const std::vector<Operand>& arguments, base::Span span);
    Operand lookAtValues(const Operand& tuple, program::Type type, base::Span span);
    Operand readPart(const Operand& tuple, std::uint32_t part, base::Span span);
    bool isReadyInParts(const Operand& operand) const;
    std::uint32_t addPath(const std::vector<std::uint32_t>& path);
    // structs.cpp (docs/design/structs.md).
    const FunctionInfo& structInfo(program::Type type) const;
    std::optional<ErrorCause> brokenForTuple(program::Type from, program::Type to) const;
    Operand structComparison(lex::TokenKind op, base::Span opSpan, const Operand& left, const Operand& right);
    Operand fieldNamed(std::uint32_t node, const Operand& whole, base::Span span);
    Operand buildStruct(const FunctionInfo& called, const std::vector<Operand>& fields, base::Span at);
    std::optional<std::uint32_t> checksOf(program::Type type, base::Span at);
    bool hasChecks(program::Type type, base::Span at);
    void callChecks(program::Type type, const std::vector<program::InstructionId>& fields, base::Span at);
    std::optional<Operand> copyNamed(std::uint32_t node, const Operand& whole);
    void checkHolder(const Operand& list, base::Span at);
    void checkChanged(std::uint32_t local, const std::vector<std::uint32_t>& path, bool whole, base::Span at);
    void checkAt(std::uint32_t local, const std::vector<std::uint32_t>& path, program::Type type, base::Span at);
    void noteChangedInside(const ListPlace& place);
    std::vector<std::vector<std::uint32_t>> checkedInside(program::Type type) const;
    void checkInside(const Operand& argument, std::uint32_t parameter, std::optional<std::uint32_t> called,
                     base::Span at);
    // One `check` line's condition, left by its range: true, or the program stops.
    void takeCheck();
    Operand buildKind(const Operand& callee, const OrderedArguments& arguments, const std::vector<Operand>& written,
                      base::Span callSpan);
    std::vector<program::Type> blanksFromDefaults(const FunctionInfo& origin, const OrderedArguments& arguments,
                                                  std::vector<program::Type> blanks, base::Span callSpan);
    bool mayBeOtherKind(const Operand& field) const;
    std::optional<std::vector<program::Type>> partTypesAs(const Operand& written, program::Type type) const;
    bool hasNoType(const Operand& operand) const;
    bool holdsEmptyStruct(const Operand& operand) const;
    bool mayBecome(const Operand& operand, program::Type type) const;
    program::InstructionId buildWritten(const Operand& written, program::Type type);
    std::optional<Operand> joinedStructs(const Operand& left, const Operand& right);
    // waiting_structs.cpp (docs/design/lists.md): `s := Stack()`, its `T` a stand-in type until a later line says it.
    void findStandIns(program::Type type, std::vector<program::Type>& found) const;
    std::optional<program::Type> standInOf(program::Type type) const;
    program::Type asSettled(program::Type type);
    void takeSettledTypes(Operand& operand);
    bool isOfUnknownType(program::Type type) const;
    void noteStandIns(program::Type type, std::optional<program::InstructionId> made,
                      std::optional<std::uint32_t> local);
    program::Type newStandIn(const Blank& blank);
    Operand makeWaitingStruct(const Operand& written, base::Span name);
    Operand returnedWaitingStruct(const Operand& written);
    void waitWithStruct(const FunctionInfo& structure, Operand& list, program::Type pattern);
    void settleTogether(program::Type one, program::Type other, base::Span at);
    void settleStandIn(program::Type standIn, program::Type type, base::Span at);
    void settleMeeting(program::Type wanted, Operand& value, base::Span at);
    void settleArguments(const FunctionInfo& called, OrderedArguments& arguments);
    const Operand* unknownWithoutBlank(const FunctionInfo& called, const OrderedArguments& arguments) const;
    static bool givesOneTypeForAny(const FunctionInfo& called);
    bool waitsForTypes(const std::vector<program::Type>& key) const;
    TypeRead returnWhileWaiting(std::uint32_t definition, const std::vector<program::Type>& key,
                                const std::vector<bool>& given);
    diagnostics::Reported reportUnknownStruct(program::Type type, base::Span span);
    void silenceWaitingStruct(program::Type type, diagnostics::Reported told);
    void settleWaitingStructs();
    Operand metBy(const Operand& side, const Operand& other);
    // embedding.cpp: what a field written `use motion: Body` lends (docs/design/embedding.md).
    std::vector<std::uint32_t> partsLending(program::Type type, base::NameId name) const;
    bool reaches(program::Type type, base::NameId name) const;
    program::Type holderOf(program::Type type, base::NameId name) const;
    bool lentByTwo(program::Type type, const FunctionInfo& asked, Fit& fit) const;
    std::vector<std::string_view> lenderNames(program::Type type, const std::vector<std::uint32_t>& lenders) const;
    std::expected<std::vector<Operand>, ErrorCause> withLentFieldsBuilt(const FunctionInfo& called,
                                                                        const Operand& callee,
                                                                        const std::vector<Operand>& written,
                                                                        base::Span callSpan);
    bool givenWhole(const std::vector<Operand>& written, std::uint32_t part, base::NameId name) const;
    Operand buildPart(const FunctionInfo& called, program::Type part, const std::vector<Operand>& fields,
                      base::Span calleeSpan, base::Span callSpan);
    diagnostics::Reported reportNoFieldNorLent(program::Type type, const Operand& argument);
    diagnostics::Reported reportLentByTwoBuilt(program::Type type, const std::vector<std::uint32_t>& lenders,
                                               const Operand& argument);
    void addLentNames(program::Type type, std::vector<std::string_view>& names, bool methodsToo) const;
    diagnostics::Reported reportLentByTwo(const Operand& whole, const std::vector<std::uint32_t>& lenders,
                                          std::uint32_t node);
    void addUsedOnSelf(std::uint32_t method, std::vector<base::NameId>& used, std::vector<std::uint32_t>& seen) const;
    void warnHiddenFromLent(const Operand& whole, std::uint32_t part, base::NameId wanted, base::Span nameSpan);
    // methods.cpp: methods, and what `mut` parameters are given.
    Operand methodOn(const Operand& receiver, std::uint32_t definition, base::Span nameSpan);
    static std::vector<Operand> withReceiver(const Operand& callee, std::vector<Operand> arguments);
    diagnostics::Reported reportUncalledMethod(const Operand& method);
    std::optional<std::uint32_t> methodNamed(program::Type type, base::NameId name) const;
    void readWaitingVariables();
    std::vector<std::uint32_t> listsChanged(const Operand& argument);
    std::expected<std::vector<ApartPair>, ErrorCause> mutArgumentsApart(const FunctionInfo& called,
                                                                        const OrderedArguments& arguments);
    Meeting meeting(const Operand& left, const Operand& right);
    std::optional<ElementLook> elementOf(const Operand& argument);
    Meeting sameRead(program::InstructionId left, program::InstructionId right);
    bool unchangedBetween(program::InstructionId left, program::InstructionId right);
    std::string sayMeeting(const Operand& left, const Operand& right);
    void checkAllApart(const std::vector<ApartPair>& pairs, std::vector<Operand> passed,
                       std::vector<program::InstructionId> addresses, const std::vector<bool>& muts);
    void checkPairApart(const ApartPair& pair, const std::vector<Operand>& passed,
                        const std::vector<program::InstructionId>& addresses);
    void checkApart(const ApartPair& pair, const std::vector<Operand>& passed,
                    const std::vector<program::InstructionId>& addresses);
    program::InstructionId addressOf(const Operand& argument);
    std::optional<diagnostics::Help> mutHelp(base::NameId name) const;
    // own_operators.cpp: operators on structs.
    std::optional<program::Type> structAmong(const std::vector<Operand>& sides) const;
    std::vector<std::uint32_t> fittingVersions(lex::TokenKind symbol, const std::vector<Operand>& sides);
    std::vector<std::uint32_t> versionsTaking(lex::TokenKind symbol, const std::vector<Operand>& sides) const;
    bool takesAsTuple(const FunctionInfo& version, std::size_t side, const Operand& value) const;
    bool makesATuple(const FunctionInfo& version, const std::vector<Operand>& sides) const;
    bool blanksTakeSides(const FunctionInfo& version, const std::vector<Operand>& sides);
    std::optional<std::uint32_t> nearVersion(lex::TokenKind symbol, const std::vector<Operand>& sides) const;
    std::optional<std::uint32_t> blankVersionNeeded(std::uint32_t version, const std::vector<Operand>& sides,
                                                    base::Span span);
    std::optional<std::uint32_t> operatorNeededAt(std::uint32_t node);
    Operand ownOperator(lex::TokenKind op, base::Span opSpan, const std::vector<Operand>& sides);
    ErrorCause reportNoVersion(lex::TokenKind symbol, base::Span opSpan, const std::vector<Operand>& sides,
                               const std::vector<std::uint32_t>& fitting);
    diagnostics::Help versionHelp(lex::TokenKind symbol, const std::vector<Operand>& sides);
    Operand workedOut(const Operand& side, program::Type asked);
    program::Type comparedAs(std::uint32_t version, std::size_t side, const std::vector<Operand>& sides) const;
    std::optional<Operand> ownEquality(lex::TokenKind op, base::Span opSpan, const Operand& left, const Operand& right);
    // own_order.cpp: `<`, `<=`, `>` and `>=` on structs.
    bool comparesInOrder(lex::TokenKind symbol, program::Type left, program::Type right);
    std::optional<UnorderedPart> unorderedPart(lex::TokenKind op, program::Type left, program::Type right);
    Operand orderComparison(lex::TokenKind op, base::Span opSpan, const Operand& left, const Operand& right);
    ErrorCause reportNoOrder(lex::TokenKind op, base::Span opSpan, const Operand& left, const Operand& right);
    void warnOfMissedTies(lex::TokenKind op, base::Span opSpan, program::Type structure, std::uint32_t less);
    // interfaces.cpp: whether a type fits an interface. `FitsAsked` holds the questions still open.
    using Fit = check::Fit;
    using FitsAsked = std::vector<std::pair<std::uint32_t, program::Type>>;
    // What a call or an operator would give: none when not known, or not until `needs` is checked.
    // What a call gives; or the body to check first to know it; or why it can't be known.
    struct Given {
        std::optional<program::Type> type = std::nullopt;
        std::optional<std::uint32_t> needs = std::nullopt;
        std::optional<ErrorCause> unknown = std::nullopt;
        // The copy it needs would be past maxCopyDepth: a misfit saying so, as for a function value.
        bool tooDeep = false;
        // Whether it may be an input, or a part of one, so only to look at; and whether its first line says so.
        bool isLook = false;
        bool saysLook = false;
        // Whether the caller may change it where it lies, and it may then be a slice; if not, whether that is because
        // the function only looks at it, not as it may be a new one.
        bool changes = false;
        bool isSlice = false;
        bool onlyLooks = false;
    };
    Given givenBy(std::uint32_t definition, const std::vector<program::Type>& types, base::Span at,
                  bool toChange = false);
    // Why what is given isn't what is asked for, and what to ask for `whenEnough` holds, "if looking is enough".
    struct GivenMisfit {
        std::string why;
        std::string whenEnough;
        program::GivenBack instead;
    };
    Given givenAs(program::Type type, program::GivenBack said) const;
    std::optional<GivenMisfit> givenMisfit(const Given& given, program::GivenBack asked, const std::string& what) const;
    bool comparesEqual(program::Type left, program::Type right);
    std::optional<program::Type> builtInResult(lex::TokenKind symbol, const std::vector<Operand>& sides);
    void checkGiven(const Given& given, const FunctionInfo& asked, program::Type actual, const std::string& what,
                    Fit& fit);
    bool bigOnlyForKind(program::Type asked, program::Type actual);
    void checkFieldAsked(const FunctionInfo& asked, program::Type actual, Fit& fit);
    void checkOperatorAsked(const FunctionInfo& asked, program::Type actual, base::Span at, Fit& fit);
    void checkMethodAsked(const FunctionInfo& asked, program::Type actual, base::Span at, FitsAsked& open, Fit& fit);
    Fit fitOf(program::Type type, std::uint32_t interface, base::Span at, FitsAsked& open);
    Fit fitOf(program::Type type, std::uint32_t interface, base::Span at);
    Fit argumentsFit(const FunctionInfo& called, const OrderedArguments& arguments);
    Fit interfaceFit(const Operand& argument, std::uint32_t interface);
    std::vector<diagnostics::Help> misfitHelp(std::uint32_t interface, const std::vector<Misfit>& misfits) const;
    void noteToldByBody(const Fit& fit, std::uint32_t interface, base::Span at);
    std::expected<void, ErrorCause> takenByInterface(const Operand& value, std::uint32_t interface);
    // generics.cpp: what each blank is, from the arguments, or the parts of them, that stand where it does.
    enum class BlankRule : std::uint8_t {
        // A whole number may become a decimal.
        meets,
        // In a `mut` argument nothing is converted.
        fits,
        // A struct's kind never changes: a variable's `Pair[i64]` says `T` is an i64.
        same,
    };
    struct BlankArgument {
        std::size_t parameter;
        // None for a part of a value, which has only a type.
        const Operand* value;
        program::Type type;
        base::Span span;
        BlankRule rule;
        // The argument itself, not a part of it.
        bool whole = false;
        // For elements written in a list, all of them, as they share one type: `value` is the first that isn't an empty
        // list, `type` what they take alone.
        std::vector<const Operand*> elements = {};
    };
    // For each blank, in the order written.
    using BlankArguments = std::vector<std::vector<BlankArgument>>;
    struct UntakenArgument {
        std::size_t parameter;
        const Operand* value;
    };
    std::optional<program::Type> writtenReturn() const;
    void defineBlanks(const std::vector<program::Type>& types);
    bool addBlankArguments(const FunctionInfo& called, program::Type pattern, const BlankArgument& argument,
                           BlankArguments& found) const;
    bool addBlankArguments(const FunctionInfo& called, std::size_t parameter, const Operand& value,
                           BlankArguments& found) const;
    bool addListArgument(const FunctionInfo& called, program::Type list, const BlankArgument& argument,
                         BlankArguments& found) const;
    bool addElements(const FunctionInfo& called, program::Type pattern, const BlankArgument& elements,
                     BlankArguments& found) const;
    // A blank that only an empty list in the call stands for, so nothing says what it is.
    struct UnsaidBlank {
        std::size_t blank;
        const Operand* value;
    };
    std::optional<UnsaidBlank> unsaidBlank(const FunctionInfo& called, const OrderedArguments& arguments,
                                           const std::vector<program::Type>& types, const BlankArguments& found);
    void settledByDefaults(const FunctionInfo& called, const OrderedArguments& arguments,
                           std::vector<program::Type>& types, const BlankArguments& found,
                           std::vector<base::Span>* settledAt = nullptr);
    // A given list whose elements, each blank settled, no list holds yet, and why.
    struct UnlistedArgument {
        const Operand* value;
        std::string why;
    };
    std::optional<UnlistedArgument> unlistedArgument(const FunctionInfo& called, const OrderedArguments& arguments,
                                                     const std::vector<program::Type>& types);
    std::optional<UntakenArgument> matchPatterns(const FunctionInfo& called, const OrderedArguments& arguments,
                                                 BlankArguments& found) const;
    std::optional<UntakenArgument> untakenAs(const FunctionInfo& called, const OrderedArguments& arguments,
                                             const std::vector<program::Type>& types);
    bool takesBlank(const BlankArgument& argument, program::Type type) const;
    std::optional<program::Type> sharedType(std::span<const BlankArgument> arguments) const;
    std::optional<std::vector<program::Type>> sharedTypes(const BlankArguments& found,
                                                          const FunctionInfo* called = nullptr) const;
    std::optional<std::vector<program::Type>> solvedBlanks(const FunctionInfo& called,
                                                           const OrderedArguments& arguments);
    // The blanks only a function given says, `T` in `f: () -> T`, read after the other arguments.
    std::optional<program::Type> givenWith(const FunctionInfo& called, std::size_t parameter, const Operand& value,
                                           const std::vector<program::Type>& types, Fit& fit);
    Fit settledByFunctions(const FunctionInfo& called, const OrderedArguments& arguments,
                           std::vector<program::Type>& types, std::vector<base::Span>* settledAt = nullptr);
    std::expected<void, ErrorCause> functionsFine(const FunctionInfo& called, const OrderedArguments& arguments,
                                                  const std::vector<program::Type>& types);
    std::string describeBlankArgument(const BlankArgument& argument) const;
    diagnostics::Reported reportBlankClash(const FunctionInfo& called, const Blank& blank,
                                           std::span<const BlankArgument> arguments);
    std::expected<void, ErrorCause> blanksFine(const FunctionInfo& called, const OrderedArguments& arguments);
    // Which blank's type missed which condition, for a message naming them.
    struct MissedCondition {
        std::size_t blank;
        program::Type type;
        std::uint32_t interface;
    };
    Fit blanksFit(const FunctionInfo& called, const OrderedArguments& arguments,
                  std::optional<MissedCondition>* missed = nullptr);
    Fit functionsFit(const FunctionInfo& called, const OrderedArguments& arguments,
                     const std::vector<program::Type>& types);
    void checkWrittenAsked(const FunctionInfo& asked, program::Type actual, Fit& fit);
    // placeholders.cpp: what a placeholder isn't asked to do.
    diagnostics::Reported reportFieldNotAsked(program::Type type, std::uint32_t node);
    std::optional<diagnostics::Reported> reportedNegativePower(lex::TokenKind symbol,
                                                               const std::vector<Operand>& sides);
    void reportNotAskedForAny(lex::TokenKind op, base::Span opSpan, const Operand& left, const Operand& right);
    // Whether it told one: what follows from it stays silent.
    bool toldNotAskedForAny = false;
    std::optional<program::Type> placeholderAmong(const std::vector<Operand>& sides) const;
    diagnostics::Reported reportOperatorNotAsked(lex::TokenKind symbol, base::Span opSpan,
                                                 const std::vector<Operand>& sides);
    std::optional<Operand> reportedNamedForAsked(const FunctionInfo& called, const std::vector<Operand>& arguments);
    // function_values.cpp: functions as values.
    struct UsedName {
        base::NameId name;
        base::Span span;
        // For each use, the parts read of it: `mass` in `ball.mass`.
        std::vector<std::vector<base::NameId>> parts;
    };
    Operand asValue(Operand operand);
    std::vector<UsedName> namesUsed(std::uint32_t start, std::uint32_t end) const;
    std::vector<std::uint32_t> pathOf(program::Type type, const std::vector<base::NameId>& parts) const;
    base::Span spanOfUnnamed(std::uint32_t start) const;
    Operand makeUnnamed(std::uint32_t start);
    void defineKept();
    void prepareCall(std::uint32_t node);
    std::expected<void, ErrorCause> takeInputs(const Operand& value, const program::BuiltType& signature,
                                               std::size_t firstArgument);
    void handOver(std::size_t argument, program::Type type, const std::string& to);
    Operand calledThrough(const Operand& value, std::size_t firstArgument);
    Fit mathsFit(program::Type function, const std::vector<program::Type>& inputs, Given& given) const;
    Fit calledFit(const Operand& value, const program::BuiltType& wanted, Given& given);
    OrderedArguments argumentsOf(const Operand& value, const std::vector<program::Type>& inputs) const;
    std::optional<WholeAsked> wholeAsked(const FunctionInfo& called, const Operand& callee, std::size_t parameter);
    std::optional<ErrorCause> refuseSliceAsked(const FunctionInfo& called, const Operand& callee,
                                               const OrderedArguments& arguments);
    bool saysSlice(const Operand& callee, std::size_t parameter) const;
    std::optional<Misfit> wholeListMisfit(const FunctionInfo& called, std::size_t unwritten,
                                          const program::BuiltType& wanted) const;
    void noteTakesSlices(const Operand& value, program::Type signature, base::NameId parameter, program::Type written);
    Fit calledWith(const Operand& value, program::Type signature, Given& given);
    Fit signatureFit(const Operand& value, program::Type signature);
    bool onlyWorksOut(const Operand& value) const;
    Fit givenBackFit(const Operand& value, const Given& given, const program::BuiltType& wanted) const;
    std::expected<void, ErrorCause> takenBySignature(const Operand& value, program::Type signature,
                                                     const FunctionInfo& called, std::size_t index,
                                                     std::optional<program::Type> written = std::nullopt);
    // changed_since.cpp
    void warnOfChangesSinceMade();
    // looks.cpp: `p := mut ps[3]`, and what a look's or a changed copy's later use says.
    void defineNamed(const Operand& binding, const Operand& value, std::optional<base::Position> mutAt,
                     const Operand* declared);
    // typed_looks.cpp: `row: look List[f64] = grid[0]`.
    bool onlyLooks(const Operand& value);
    bool writesBlank(lex::TokenIndex look);
    base::Span lookWordOf(const Operand& declared);
    ErrorCause reportLookUnneeded(const Operand& declared, const std::string& message);
    ErrorCause reportLookUnsaid(const Operand& binding, const Operand& value, const Operand& declared);
    ErrorCause reportLookAtOwn(const Operand& binding, const Operand& declared);
    ErrorCause reportLookChanges(const Operand& binding, const Operand& declared, bool isSlice);
    std::optional<ErrorCause> refuseSmallLook(const Operand& declared);
    std::optional<ErrorCause> refuseLookWord(const Operand& binding, Operand value, bool hasMut,
                                             const Operand& declared);
    std::optional<ErrorCause> refusePickedLookWord(const Operand& binding, const Operand& declared);
    void keepLookWord(const Operand& binding, const Operand& declared);
    bool anySlice(const std::vector<std::uint32_t>& sides);
    void takeOutLook(diagnostics::Fix& fix, const std::vector<std::uint32_t>& sides, bool changes);
    void defineLook(const Operand& binding, Operand value, base::Position mutAt, const Operand* declared);
    std::optional<ErrorCause> refuseTypedLook(const Operand& binding, const Operand& value, const Operand& declared);
    std::expected<std::uint32_t, ErrorCause> lookHolder(const Operand& value);
    void defineRow(const Operand& binding, const Operand& value, std::optional<program::Type> declared);
    diagnostics::Reported reportLook(std::uint32_t local, base::Span span, std::string_view changer);
    void startLook(std::uint32_t local, Place place, base::Span span);
    std::vector<ListPlace> listsAround(std::uint32_t local);
    std::uint32_t storageOf(std::uint32_t local);
    // branch_looks.cpp: a look named in every branch of an `if`, after it.
    Binding pickLook(base::NameId name, base::Position ifAt, const std::vector<Binding>& branches);
    std::vector<std::uint32_t> pickedFrom(std::uint32_t local) const;
    std::vector<Place> everyPlace(const Place& place);
    std::vector<ListPlace> everyPlace(const ListPlace& place);
    bool mayHold(const ListPlace& outer, const ListPlace& inner);
    diagnostics::Reported reportPickedLook(std::uint32_t local, base::Span span, std::string_view changer);
    diagnostics::Reported reportPickedMoved(std::uint32_t local, const Operand& list);

    // choice_branches.cpp: a choice on one line of lists, or of places with `mut`, as the `if` it stands for.
    std::optional<base::Position> sideMut(std::uint32_t begin) const;
    void noteNamedChoice(std::uint32_t definition);
    ChoiceForm formOfChoice(const Operand& first);
    const Operand& choiceBinding() const;
    const Operand* choiceType() const;
    void startBranches(OpenChoice& open, ChoiceForm form);
    void openSide();
    void nameSide(const Operand& value, std::optional<base::Position> mutAt);
    Operand endNamedChoice(const OpenChoice& open, const Operand& second, base::Span span);
    Operand endNothingChoice(const OpenChoice& open, const Operand& second, std::uint32_t node, base::Span span);
    ErrorCause reportSidesDiffer(const Operand& first, const Operand& second, std::uint32_t node);
    Binding lookAtSide(Operand& value);
    void lookAtChosen(OpenChoice& open, Operand& value);
    Operand endLookedChoice(OpenChoice& open, Operand second, base::Span span);
    const UnnamedChoice* lookedChoice(const Operand& value) const;
    std::optional<ErrorCause> maySidesMove(const UnnamedChoice& choice, std::optional<program::Type> wanted);
    void noteSidesMoved(const UnnamedChoice& choice, MovedInto into, const std::string& to);
    std::string_view nameOfLocal(std::uint32_t local);
    void checkPicked(std::uint32_t local, base::Span at);
    bool liesInChecked(const ListPlace& place, base::Span at);
    diagnostics::Reported reportNotAfterIf(const Partial& partial, std::string_view name, base::Span span);
    std::uint32_t nextInstruction();
    void noteNamed(std::uint32_t local, base::Span span);
    void notePartNamed(const Operand& whole, const std::vector<std::uint32_t>& path, base::Span span);
    void noteTarget(const Operand& target);
    void noteChangedCopy(std::uint32_t local, base::Span span);
    void noteResized(std::uint32_t list, base::Span span);
    void cutLooksInto(const ListPlace& list, FlowEvent::By by, base::Span span, std::string_view function = "",
                      bool isList = true);
    void noteReplaced(const Place& replaced, base::Span span);
    void noteCopy(std::uint32_t local, const Operand& value);
    void checkLooks();
    void reportLookedInto(const FlowEvent& change, const FlowEvent& useEvent, bool nextRound);
    void warnLostChange(const FlowEvent& change);
    // plain_names.cpp
    std::optional<ExactPlace> stepsRead(program::InstructionId read);
    std::optional<ExactPlace> stepsWritten(const Operand& value);
    ExactPlaces exactPlaces(const Operand& value);
    ExactPlaces exactPlacesOf(std::uint32_t local);
    ExactPlaces placesOfField(std::uint32_t local);
    ExactPlaces placesPicked(std::uint32_t picked);
    ExactPlaces placesGiven(std::uint32_t given);
    WrittenSpan writtenSpan(const ExactStep& step);
    Meeting stepsMeeting(const ExactStep& one, const ExactStep& other);
    std::optional<program::NameCheck> whenMeeting(const ExactPlace& named, ExactPlace changed);
    std::uint32_t partOfStep(const ExactStep& step);
    std::uint32_t partInWindow(const ExactStep& window, const ExactStep& changed);
    std::vector<std::uint32_t> pathOfSteps(std::span<const ExactStep> steps);
    std::string nameOfSteps(program::Type type, std::span<const ExactStep> steps);
    bool isPlainLook(std::uint32_t local);
    std::vector<NameMet> meetingsWithName(std::uint32_t look, const ExactPlaces& changed);
    std::optional<program::InstructionId> positionTold(const Operand& changed);
    void noteChangedUnderNames(const Operand& changed, base::Span at);
    void noteElementNamed(const Operand& read);
    void noteLoopedOver(const Operand& over);
    std::string sayStillLooksAtAll(const FlowEvent& change, std::string_view used);
    std::vector<diagnostics::Help> keepOrFollow(std::uint32_t local);
    program::ApartCheck sayStillLooks(const FlowEvent& change, std::string_view used);
    program::ApartCheck sayGaveBack(const FlowEvent& change, std::string_view used);
    void reportChangedUnderName(const FlowEvent& change, std::string_view used);
    void stopChangeUnderName(const FlowEvent& change, std::string_view used);
    // unpacking.cpp: `a, (b, _) := t`, each name a new variable holding its part.
    void unpack(std::uint32_t node);
    UnpackedLine takeUnpackedLine(std::uint32_t node);
    // A part to unpack, or why there is none: the cause its names are defined broken with.
    using UnpackedPart = std::expected<program::InstructionId, ErrorCause>;
    std::expected<void, diagnostics::Reported> sameCount(const UnpackedLine& line);
    std::expected<void, diagnostics::Reported> partsFit(const std::vector<std::uint32_t>& targets, program::Type type,
                                                        const std::string& written);
    UnpackedPart tupleToUnpack(const Operand& value);
    UnpackedPart wholeToUnpack(Operand value, program::Type type);
    void unpackValues(const UnpackedLine& line);
    void unpackInto(const std::vector<std::uint32_t>& targets, UnpackedPart whole, program::Type type,
                    const std::string& written);
    void unpackTarget(std::uint32_t target, UnpackedPart part, program::Type type, const std::string& written);
    void definePart(std::uint32_t node, UnpackedPart part, program::Type type);
    // several_changed.cpp: `a, b = b, a`, every value worked out before any variable changes.
    void changeSeveral(std::uint32_t node);
    void changeInto(const std::vector<std::uint32_t>& targets, program::InstructionId whole, program::Type type,
                    const std::string& written, std::vector<Change>& changes);
    void changeTo(std::uint32_t target, const Operand& value, const std::string& written, std::vector<Change>& changes,
                  std::optional<Trading> trade = std::nullopt);
    void changePlace(const Operand& target, const Operand& value, const std::string& written,
                     std::vector<Change>& changes, std::optional<Trading> trade);
    bool changedAlready(const Operand& target, const std::vector<Change>& changes);
    // window_changes.cpp: a window among them.
    void changeWindow(const Operand& target, const Operand& value, std::vector<Change>& changes,
                      std::optional<Trading> trade);
    bool refuseReadAfterTrade(const UnpackedLine& line, const std::vector<std::optional<Trading>>& trades);
    void reportOverwrittenRead(const Operand& value, const std::string& after, Meeting met);
    bool refuseOverwrittenRead(const Operand& value, const std::vector<Change>& changes);
    MeetingTold placesMeeting(const Operand& one, const Operand& other);
    bool refuseBesideWindow(const Change& earlier, const Operand& target);
    bool holdsInside(const ListPlace& outer, const ListPlace& inner);
    bool movedOnLine(const std::vector<Change>& changes);
    const FlowEvent* movedSinceLineStart(const ListPlace& place);
    void writeChange(Change& change, std::vector<Change>& changes, base::Position at);
    void checkChange(const Change& change);
    // swaps.cpp: `grid[i], grid[j] = grid[j], grid[i]` of lists, two places or more.
    std::vector<std::optional<Trading>> findTrades(const UnpackedLine& line);
    void settleTrades(const UnpackedLine& line, const std::vector<std::optional<Trading>>& trades);
    bool namesSamePlace(std::uint32_t target, const Operand& value);
    bool leavesItsPlace(const Operand& list);
    bool mayTrade(Operand& target, Operand value);
    std::optional<ErrorCause> settleForTrade(Operand& side);
    const GivenLook* targetWindow(std::uint32_t target);
    bool isSameWindow(const GivenLook& one, const GivenLook& other);
    bool isSameEnd(const GivenLook& one, const GivenLook& other, bool first);
    std::optional<WindowWrite> windowTrade(Operand& target, Operand value);
    void tradePlaces(std::vector<Change*> trading, base::Position at);
    std::vector<program::Trade::Stop> tradeOverlaps(const std::vector<Change*>& trading);
    Meeting meetingInTrade(const Operand& one, const Operand& other);
    std::string saySamePlace(const Operand& one, const Operand& other);
    void stopWhereGivenMeetsTrade(const std::vector<Change>& changes);
    void stopWhereTheyMeet(const Operand& earlier, const Operand& traded);
    program::InstructionId blockToCompare(const Operand& place);
    std::vector<program::Trade::Stop> tradeStops(const std::vector<Change*>& trading,
                                                 const std::vector<std::uint32_t>& takes);
    std::string_view targetsWord(const std::vector<std::uint32_t>& targets) const;
    std::vector<std::uint32_t> subtreeRoots(std::uint32_t first, std::uint32_t end) const;
    base::Span spanOfTargets(const std::vector<std::uint32_t>& targets) const;
    // Why a value of this type can't be printed yet, or nothing if it can.
    // print.cpp: `print`, its values and its options.
    struct PrintArguments {
        std::vector<Operand> values = {};
        std::optional<Operand> decimals = std::nullopt;
        std::optional<Operand> width = std::nullopt;
        std::optional<Operand> all = std::nullopt;
        std::optional<Operand> aligned = std::nullopt;

        std::optional<Operand>& of(program::PrintOption option);
    };
    Operand callPrint(const Operand& callee, const std::vector<Operand>& arguments);
    std::expected<PrintArguments, ErrorCause> printArguments(const Operand& callee,
                                                             const std::vector<Operand>& arguments);
    diagnostics::Reported reportUnknownOption(std::string_view function, const Operand& argument,
                                              const std::vector<std::string_view>& options);
    std::expected<void, diagnostics::Reported> printable(const Operand& value, bool hasWidth);
    struct Unprintable {
        diagnostics::Kind kind;
        std::string why;
    };
    std::optional<Unprintable> unprintable(program::Type type) const;
    std::expected<void, diagnostics::Reported> optionFits(const Operand& option);
    // An option that is true or false, and the types it is for: at least one value must be of one.
    struct SwitchOption {
        const std::optional<Operand>& given;
        bool (program::TypeTable::*isFor)(program::Type type) const;
        std::string_view noneHere;
    };
    std::expected<void, diagnostics::Reported> switchFits(const SwitchOption& option,
                                                          const std::vector<Operand>& values);
    program::InstructionId printOption(const Operand& option, program::PrintOption which);
    // A named argument a built-in function has no parameter for.
    diagnostics::Reported reportNoParameter(std::string_view function, const Operand& argument);
    // So many arguments, none named, for a built-in function; the cause after telling a mistake.
    std::expected<void, ErrorCause> unnamedArguments(std::string_view name, const Operand& callee,
                                                     const std::vector<Operand>& arguments, std::size_t count,
                                                     bool mayBeEmptyList = false);
    // maths.cpp: the built-in maths functions (docs/design/maths.md).
    Operand callMaths(const Operand& callee, const std::vector<Operand>& arguments, base::Span callSpan);
    Operand ownMaths(const Operand& callee, std::string_view name, const Operand& argument, base::Span callSpan);
    Operand decimalAnswer(program::MathsFunction function, const Operand& argument, base::Span callSpan);
    void warnNegativeSquareRoot(const Operand& argument, base::Span callSpan);
    Operand madeWhole(program::MathsFunction function, const Operand& argument, base::Span callSpan);
    Operand wholeFromWritten(double rounded, const Operand& argument, base::Span callSpan);
    // desktop_window.cpp: the runtime's functions for a window on the screen.
    Operand callWindowFunction(const Operand& callee, const std::vector<Operand>& arguments, base::Span callSpan);
    // function_values.cpp: whether the value is a function written in a joined file, as a default of animate's is.
    bool isJoinedFilesFunction(const Operand& value) const;
    // clamp.cpp: `clamp(x, interval)` (docs/design/maths.md).
    Operand callClamp(const Operand& callee, const std::vector<Operand>& arguments, base::Span callSpan);
    std::optional<diagnostics::Reported> reportThreeNumbers(const Operand& callee,
                                                            const std::vector<Operand>& arguments);
    std::expected<program::Type, diagnostics::Reported> clampType(const Operand& number, const Operand& interval);
    Operand clampWritten(const Operand& number, const Operand& interval, base::Span callSpan);
    Operand callFunction(const Operand& callee, const std::vector<Operand>& arguments, base::Span callSpan);
    // A call's arguments in its parameters' order, matched by name or by place; none after telling a mistake.
    std::expected<OrderedArguments, ErrorCause> matchArguments(const FunctionInfo& called, const Operand& callee,
                                                               const std::vector<Operand>& arguments);
    diagnostics::Reported reportPlaceTaken(const Operand& argument, std::size_t parameter, const Operand& before,
                                           const FunctionInfo& called, std::vector<bool>& settled);
    diagnostics::Reported reportPastTheLast(const Operand& argument, std::size_t place, const FunctionInfo& called,
                                            std::vector<bool>& settled);
    std::vector<diagnostics::Help> nameWhatItIsFor(const Operand& argument, const FunctionInfo& called,
                                                   std::vector<bool>& settled);
    diagnostics::Reported reportUnknownParameter(const Operand& argument, const FunctionInfo& called,
                                                 std::vector<bool>& settled);
    // The parameter types of the copy a call needs: each as written, or its argument's where left out; none when an
    // argument is missing or is no value (the call reports it).
    std::optional<std::vector<program::Type>> copyKey(const FunctionInfo& called, const OrderedArguments& arguments);
    // What a checked or open copy gives; none when a mistake left it unknown, a call of itself too early told here.
    TypeRead returnTypeOf(std::uint32_t called);
    // The same for a call with these types, which the copy a function is checked with where it is written stands for.
    TypeRead returnTypeOf(std::uint32_t called, const std::vector<program::Type>& types);
    diagnostics::Reported holdRecursion(std::uint32_t called);
    // While a default is checked: a parameter named that isn't to its left, reported; false for any other name.
    std::optional<diagnostics::Reported> reportedLaterParameter(base::NameId name, base::Span span);

    // unseen_names.cpp
    diagnostics::Reported reportScriptVariable(base::NameId name, base::Span span, const ScriptVariable& variable);
    std::optional<diagnostics::Help> lonePart(base::NameId name, base::Span span);
    std::optional<diagnostics::Help> meantInstead(base::NameId name, base::Span span);

    // missing_colon.cpp: `a = 5` where no `a` was ever made.
    std::optional<std::uint32_t> assignmentOf(std::uint32_t target) const;
    diagnostics::Reported reportMissingColon(const std::vector<base::NameId>& names, base::Span targets,
                                             std::uint32_t firstNode, std::uint32_t assignment);
    std::optional<diagnostics::Reported> reportedMissingColon(base::NameId name, base::Span span);
    void reportMissingColons(std::uint32_t assignment, const std::vector<std::uint32_t>& targets);
    bool addUnmadeNames(std::uint32_t target, std::vector<base::NameId>& names) const;
    // A filler's body (defaults.cpp): its given parameters bound in order up to a default, each default defined as its
    // parameter once worked out, then the call of the definition's copy, which may pause for it.
    void checkLeftOut(std::uint32_t structure, const std::vector<bool>& given);
    void startFilling();
    void bindGivenBefore(std::size_t parameter);
    void bindBlanksBefore(std::size_t parameter);
    OrderedArguments filledSoFar(std::size_t parameter, const Operand& value);
    TypeRead blankDefaultType(std::size_t parameter, const Operand& value);
    void takeDefault(std::size_t parameter);
    std::optional<std::uint32_t> callFilled();

    Context& context;
    program::FunctionId function;
    // The copy checked, and its definition: none for the script.
    std::optional<std::uint32_t> copy;
    // In a function comparing two lists, the copy it was made for, which has made the copies this one asks for.
    std::optional<std::uint32_t> comparesFor;
    FunctionInfo* info = nullptr;
    // An uncalled definition's body, checked for what doesn't wait for a call.
    bool uncalledBody = false;
    // The script's consts' body, an uncalled definition's or a scratch copy's, when there is no function.
    std::optional<program::Function> scratch;
    std::optional<TreeShape> shape;
    // What `run` has queued, and how far it got: the range, its node, and the next short circuit to start.
    std::vector<parse::NodeRange> queued;
    std::size_t nextRange = 0;
    bool rangeStarted = false;
    std::uint32_t cursor = 0;
    std::size_t nextStart = 0;
    // Its names while paused.
    Scopes::Hidden hidden;
    // For each node starting the right side of an `and`, an `or` or a chained comparison: that operator's node.
    std::vector<std::pair<std::uint32_t, std::uint32_t>> shortCircuitStarts;
    // The range's choices, by where they begin; the next to start; and those the walk is inside, innermost last.
    std::vector<ChoiceNodes> choices;
    std::size_t nextChoice = 0;
    std::vector<OpenChoice> openChoices;
    // The nodes of intervals a `by` makes into ranges, sorted: whether one is empty waits for its step.
    std::vector<std::uint32_t> rangeIntervals;
    std::vector<WrittenEnds> writtenEnds;
    // What each unnamed function made here kept, by its instruction; where each read of a function variable is
    // written; and where each change after one was made is: for the warning (changed_since.cpp).
    std::map<std::uint32_t, std::vector<KeptVariable>> keptFrom;
    std::map<std::uint32_t, base::Span> functionReads;
    std::map<std::uint32_t, base::Position> changePlaces;
    std::vector<Operand> operands;
    // How many of them, from the bottom, readWaitingVariables has gone through.
    std::size_t readOperands = 0;
    std::vector<Frame> frames;
    std::vector<Block> blocks;
    // Indexed by local, counted from this body's first; a broken one's cause by its number.
    std::vector<LocalRole> roles;
    std::map<std::uint32_t, ErrorCause> brokenLocals = {};
    // A list made without its type, `results := []` or `v := [0, 0]`, until its first typed use settles it
    // (docs/design/lists.md); meanwhile its type is the one it takes if nothing more is given, written whole numbers
    // as i64s. By local: its name, what is known of it and where that was given last, and what then changes, each by
    // its place in the list: the instructions making or reading the list, a row or a tuple, or reading an element to
    // change it; the looks such a change is made by; and each written whole number given.
    struct WaitingList {
        struct Typed {
            program::InstructionId made;
            std::vector<std::uint32_t> path = {};
        };
        struct Look {
            program::LocalId look;
            std::vector<std::uint32_t> path = {};
        };
        struct Written {
            program::InstructionId made;
            Operand number;
            std::vector<std::uint32_t> path = {};
        };
        base::Span name;
        WaitingKind kind = {};
        base::Span shapedAt = {};
        std::vector<Typed> typed = {};
        std::vector<Look> looks = {};
        std::vector<Written> written = {};
        // The other branches' locals, where an `if` names the list in each: one list to what follows it.
        std::vector<std::uint32_t> inOtherBranches = {};
        // A mistake in what it was given, told, which may have been to say its type.
        std::optional<ErrorCause> givenBroken = std::nullopt;
    };
    std::map<std::uint32_t, WaitingList> waitingLists = {};
    // What nothing says yet of a struct, its `T`: what it was settled as and where, the interfaces its struct asks of
    // it, and the instructions and locals whose types hold it.
    struct StandIn {
        std::vector<std::uint32_t> interfaces = {};
        std::optional<program::Type> is = std::nullopt;
        base::Span settledAt = {};
        std::vector<program::InstructionId> instructions = {};
        std::vector<std::uint32_t> locals = {};
    };
    std::map<program::Type, StandIn> standIns = {};
    // Each variable waiting so, in the order made: its name, its stand-ins, the help writing its type, and its message.
    struct WaitingStruct {
        base::Span name;
        std::vector<program::Type> standIns = {};
        std::string help = {};
        // It has no name, as a `return` gives it back.
        bool isReturned = false;
        // Some of its blanks were known where it is made, the `K` of `Table([1])`.
        bool saidWhenMade = false;
        std::optional<diagnostics::Reported> told = std::nullopt;
        std::optional<diagnostics::Reported> givenBroken = std::nullopt;
    };
    std::vector<WaitingStruct> waitingStructs = {};
    // A call made before its types are known: its copy is made once they are. `key` as copyFor takes it, after the
    // struct's own type for one that builds it; only that type for a struct's checks.
    struct WaitingCall {
        enum class Use : std::uint8_t { calls, builds, checks };
        Use use;
        program::InstructionId made;
        std::uint32_t definition = 0;
        std::vector<program::Type> key;
        base::Span span;
        std::vector<bool> given = {};
        // The inputs it gives back where it is written.
        std::vector<ListPlace> looksInto = {};
    };
    std::vector<WaitingCall> waitingCalls = {};
    void makeWaitingCall(const WaitingCall& call);
    std::string_view nameOfStandIn(program::Type standIn) const;
    bool someSaid(const WaitingStruct& waiting);
    std::optional<diagnostics::Reported> reportedBecame(const BlankArgument& had, const BlankArgument& given);
    // Where each list that waited was settled, for a later use that disagrees.
    std::map<std::uint32_t, base::Span> settledLists = {};
    // Each look by its name's local: the place it names, which for an element is that local itself.
    std::map<std::uint32_t, Place> looks = {};
    // Those whose name is still in reach: one out of reach has no later use.
    std::set<std::uint32_t> openLooks = {};
    // By a local lying inside another value (Local::isLook): where, and what it lies in, the list or the part.
    std::map<std::uint32_t, ListPlace> lookPlaces = {};
    // By a look's local, for one at an element whose position its line says.
    std::map<std::uint32_t, ElementLook> elementLooks = {};
    std::map<std::uint32_t, Operand> lookHolders = {};
    // Whether the walk out of a changed place (checkHolder) tells the caller of each struct with checks instead of
    // checking it: only within tellHolders.
    bool tellsHolders = false;
    // By a value with no name a part was moved out of: the nameless variable it was given for that.
    std::map<std::uint32_t, std::uint32_t> takenApart = {};
    // By a look: what it looks at, as written, and the variable holding that, if it may change.
    std::map<std::uint32_t, CopiedPart> lookedParts = {};
    std::map<std::uint32_t, PickedLook> pickedLooks = {};
    std::map<std::uint32_t, UnnamedChoice> unnamedChoices = {};
    std::map<std::uint32_t, GivenLook> givenLooks = {};
    std::vector<EarlyCall> earlyCalls = {};
    std::map<std::uint32_t, CopiedPart> copies = {};
    // What happens to the looks and copies, in order.
    std::vector<FlowEvent> flowEvents = {};
    // By a `for` loop's variable: what it runs over.
    std::map<std::uint32_t, Operand> loopedOver = {};
    // By a loop's variable that is a look: the position its round is at, read as the round starts.
    std::map<std::uint32_t, program::InstructionId> loopRounds = {};
    // The range's `[ ]` that are no plain read, by node, sorted.
    std::vector<std::pair<std::uint32_t, ElementUse>> elementUses;
    // The range's calls whose result the line changes, known before each is checked; and the node of the call about
    // to be checked (numbers_given_back.cpp).
    std::set<std::uint32_t> changedCalls;
    std::optional<std::uint32_t> callAt = std::nullopt;
    // Where the range's `=` and `+=` targets begin: a call in the value may change what one lies in, and it is written.
    std::vector<base::Position> assignedAt;
    // The places the line's `=` changes among several, by their `targetPlace`; and the flow events before the line.
    std::map<std::uint32_t, Operand> targetPlaces;
    std::size_t lineEvents = 0;
    std::uint32_t loopDepth = 0;
    // A function whose return type is left out: what its returns have shown so far.
    std::optional<program::Type> returnType;
    std::uint32_t returnTypeLine = 0;
    // The first `return` inside an `if` or a loop whose value has a type: a base case, which the recursion help asks to
    // move above the call of itself. A `return` at the body's own level isn't one: above the call, the call never runs.
    std::optional<std::uint32_t> baseCaseLine;
    std::vector<PendingReturn> pendingReturns;
    // A return whose value was already reported, its cause: the return type may be unknowable, and calls stay silent.
    std::optional<ErrorCause> brokenReturn = std::nullopt;
    // Parameters whose name was already taken, reported once, with the cause: their uses are accepted in silence.
    std::vector<std::pair<base::NameId, ErrorCause>> clashingParameters;
    // A struct's fields sharing a name with the script's, out of its defaults' reach (checkDefaults).
    std::vector<base::NameId> fieldsOutOfReach;
    // The parameter whose default is being checked.
    std::optional<std::size_t> defaultOf;
    // A filler's: the parameter of each queued default; each parameter's local once in reach; how many are bound; the
    // call made, and its type (none if a mistake left it unknown).
    bool filling = false;
    // A struct's checks' body (CopyInfo::checks): each queued range is a `check` line's condition.
    bool checking = false;
    std::vector<std::size_t> fillingParameters;
    std::vector<std::optional<std::uint32_t>> parameterLocals;
    std::size_t boundParameters = 0;
    bool filledCalled = false;
    std::optional<program::Type> filledReturn;
    // Why it stays unknown: a default that failed, or the call's own mistake.
    std::optional<ErrorCause> defaultFailed;
    std::optional<ErrorCause> filledUnknown;
    // The script's const being worked out, when this checker works them out.
    std::optional<std::uint32_t> scriptConst;
    // Inside a const's formula, or working out what a const needs of a struct's defaults.
    bool inConst = false;
    // This body is a filler's made for a const (CopyInfo::forConst).
    bool fillsConst = false;
};

} // namespace check
