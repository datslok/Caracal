#pragma once

#include "base/interner.h"
#include "base/position.h"
#include "diagnostics/collector.h"
#include "source/source_files.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

namespace check {

enum class BindingKind : std::uint8_t {
    none,
    // `id` is the LocalId.
    local,
    // `id` is the FunctionId.
    function,
    print,
    wrap,
    // `id` is the program::MathsFunction.
    maths,
    // One of the functions window.car and animate.car call: `id` is its place in program::windowFunctions.
    windowFunction,
    // `inf` (also the infinity sign), `nan`, and `pi` (also the Greek letter): decimals, taking the type they meet as a
    // written decimal does.
    infinity,
    notANumber,
    pi,
    // `id` is the program::Type.
    type,
    // A struct with blanks, `Pair`, a type once they are written: `id` indexes Context::functions.
    structWithBlanks,
    // `Interval` or `Range`, a type once labelled: `id` is the program::BuiltKind.
    box,
    // `id` indexes Context::interfaces.
    interface,
    // `id` indexes Context::constants.
    constant,
    // Defined in only some branches of an `if`, or with different types: `id` indexes Scopes::partials.
    partial,
    // Its definition's line couldn't be read and was reported: every use is accepted in silence.
    broken,
};

class BodyChecker;
class BrokenTypes;

// In a body nothing called, what an untyped parameter or a blank's type holds, and what is built on them: not known,
// with no mistake made, so silent with no message (docs/research/ERROR_RECEIPTS.md). Only a body checker makes one,
// and only for such a body; an unknown type gives back the one it was made from.
class Unknown {
    friend class BodyChecker;
    friend class BrokenTypes;
    Unknown() = default;
};

// Why a value or a name is silent: the receipt of the message told, or unknown.
using ErrorCause = std::variant<diagnostics::Reported, Unknown>;

struct Binding {
    BindingKind kind = BindingKind::none;
    std::uint32_t id = 0;
    // Where it is defined, for "defined on line 1"; built-in names have none.
    bool builtIn = false;
    base::Position definedAt;
    // One of animate.car's: whatever the program itself calls so hides it (docs/design/modules.md).
    bool yields = false;
    // A broken one's cause: the receipt of the message that left it unread, or unknown.
    std::optional<ErrorCause> cause = std::nullopt;

    // The one way to make a broken one; the docs check refuses any other.
    static Binding broken(ErrorCause cause, base::Position definedAt) {
        return {.kind = BindingKind::broken, .definedAt = definedAt, .cause = cause};
    }
};

// Why a name defined in an `if`'s branches doesn't live on after it.
struct Partial {
    // The `if`'s first token.
    base::Position ifAt;
    // Defined in every branch, but with these two types; else defined only in some.
    bool typesDiffer = false;
    // Defined in every branch, its lists sharing one type only once the name is used (BodyChecker::joinBranches): each
    // branch's own. Empty for a name that doesn't live on.
    std::vector<Binding> joinedWhenUsed = {};
};

/*
 * Which name means what, at the place being checked. A name can't be defined again while it lives
 * (docs/design/syntax.md), so each has at most one binding in a file: a table indexed by the name's number, with a list
 * of what each open block defined to undo when it ends. A file sees its own names and those every file sees
 * (docs/design/modules.md). Looking a name up costs one index, and one step for each other file defining it.
 */
class Scopes {
public:
    explicit Scopes(std::size_t nameCount) : bindings(nameCount), latestGlobals(nameCount) {}

    // From the file being checked: a block's name, else the file's own, else one every file sees.
    const Binding& find(base::NameId name) const {
        const Binding& inBlock = bindings[name.value];
        return inBlock.kind != BindingKind::none ? inBlock : findGlobal(name, file);
    }

    const Binding& findGlobal(base::NameId name, source::FileId from) const;

    // What keeps the name from being defined here: as `find`, but none for one that yields.
    const Binding& findTaken(base::NameId name) const;

    // The names looked up from here on are this file's.
    void enterFile(source::FileId entered) {
        file = entered;
    }

    // A name for the whole of the file being checked: a function, a struct or a const.
    void defineGlobal(base::NameId name, Binding binding);
    // One every file sees, unless it has its own: a built-in name.
    void defineEverywhere(base::NameId name, Binding binding);

    void open();
    // Ends the innermost block; returns what it defined, in order.
    std::vector<std::pair<base::NameId, Binding>> close();

    // In the innermost block. A partial binding is replaced; the caller checks for any other first.
    void define(base::NameId name, Binding binding);

    // A partial name now means this, in the block that has it, however deep the one it is used in.
    void replacePartial(base::NameId name, Binding binding) {
        bindings[name.value] = binding;
    }

    // Every name in reach, globals first, then in the order defined, for suggestions (rule 9).
    std::vector<base::NameId> namesInReach() const;

    // A paused body's open blocks: their names and bindings, out of reach until shown again.
    struct Hidden {
        std::vector<std::pair<base::NameId, Binding>> bindings = {};
        std::vector<std::size_t> blockStarts = {};
        source::FileId file = {};
    };
    // Takes every open block's names out of reach; only the globals stay. The blocks are shown again, as they were,
    // once the body checked meanwhile, perhaps in another file, has closed its own.
    Hidden hide();
    void show(Hidden hidden);

    std::uint32_t addPartial(Partial partial) {
        partials.push_back(std::move(partial));
        return static_cast<std::uint32_t>(partials.size() - 1);
    }

    const Partial& partial(std::uint32_t id) const {
        return partials[id];
    }

private:
    struct Global {
        base::NameId name;
        // The file it is seen from; none for one every file sees.
        std::optional<source::FileId> file;
        Binding binding;
        // The one of this name defined before it, in `globals`.
        std::optional<std::uint32_t> before;
    };

    void addGlobal(base::NameId name, std::optional<source::FileId> seenFrom, Binding binding);

    source::FileId file = {};
    // What the open blocks defined.
    std::vector<Binding> bindings;
    std::vector<Global> globals;
    // By name, its latest in `globals`.
    std::vector<std::optional<std::uint32_t>> latestGlobals;
    // What each open block defined, in order, and where each block's names start in it.
    std::vector<base::NameId> defined;
    std::vector<std::size_t> blockStarts;
    std::vector<Partial> partials;
};

} // namespace check
