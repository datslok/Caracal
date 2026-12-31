#pragma once

#include "base/interner.h"

#include <cstdint>
#include <format>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace program {

// The types of the checked program's values: the named ones, and those built from them as a program asks for them.
enum class Type : std::uint16_t {
    // What a call that gives no value gives, such as print(1).
    nothing,
    // A type that couldn't be worked out, holding why: after a message, or waiting for a call. Made only by the
    // checker's BrokenTypes, from the cause (docs/research/ERROR_RECEIPTS.md); never reaches lowering.
    error,
    unknown,
    i8,
    i16,
    i32,
    i64,
    u8,
    u16,
    u32,
    u64,
    f32,
    f64,
    // `bool`, true or false: what comparisons give and conditions take (docs/design/names.md).
    boolean,
    // The first type built from others, such as an interval of u8; each is a row of the program's TypeTable
    // (below), from here up.
    firstBuilt,
};

constexpr bool isBuilt(Type type) {
    return type >= Type::firstBuilt;
}

constexpr bool isSigned(Type type) {
    return type >= Type::i8 && type <= Type::i64;
}

constexpr bool isUnsigned(Type type) {
    return type >= Type::u8 && type <= Type::u64;
}

constexpr bool isWhole(Type type) {
    return isSigned(type) || isUnsigned(type);
}

constexpr bool isDecimal(Type type) {
    return type == Type::f32 || type == Type::f64;
}

constexpr bool isNumber(Type type) {
    return isWhole(type) || isDecimal(type);
}

// A number type's size in bits; 1 for a bool.
constexpr unsigned bitsOf(Type type) {
    switch (type) {
    case Type::i8:
    case Type::u8:
        return 8;
    case Type::i16:
    case Type::u16:
        return 16;
    case Type::i32:
    case Type::u32:
    case Type::f32:
        return 32;
    case Type::boolean:
        return 1;
    case Type::nothing:
        return 0;
    default:
        return 64;
    }
}

// A built type's name with its article, for messages: "an Interval[f64]", "an Account", "a List[f64]".
inline std::string withArticle(const std::string& name) {
    return (std::string_view("AEIOaeio").contains(name.front()) ? "an " : "a ") + name;
}

// Its name as Caracal writes it: `u8`, `f32`, `bool`. Nothing has no spelling yet.
constexpr std::string_view nameOf(Type type) {
    constexpr std::string_view numberNames[] = {"i8", "i16", "i32", "i64", "u8", "u16", "u32", "u64", "f32", "f64"};
    if (type == Type::boolean) {
        return "bool";
    }
    if (!isNumber(type)) {
        return "";
    }
    return numberNames[static_cast<int>(type) - static_cast<int>(Type::i8)];
}

// The smallest and largest whole numbers a whole type holds; u64's largest doesn't fit an int64, so the largest is
// unsigned.
constexpr std::int64_t smallestOf(Type type) {
    return isUnsigned(type) ? 0 : -(std::int64_t{1} << (bitsOf(type) - 1));
}

constexpr std::uint64_t largestOf(Type type) {
    const unsigned valueBits = isUnsigned(type) ? bitsOf(type) : bitsOf(type) - 1;
    return valueBits == 64 ? ~std::uint64_t{0} : (std::uint64_t{1} << valueBits) - 1;
}

// What a type built from others is: an interval `a .. b` or a range `a .. b by c` (docs/design/intervals.md), or a
// tuple `(a, b)` (docs/design/tuples.md), or a struct (docs/design/structs.md).
enum class BuiltKind : std::uint8_t {
    interval,
    range,
    tuple,
    structure,
    // A function as a value (docs/design/function-values.md): its type says which one it is, `definition`, so calling
    // it is a direct call; its parts are the variables an unnamed one kept. `element` is the signature a parameter
    // took it as, if any.
    function,
    // A function's written type, `(f64, f64) -> f64`: its inputs are the parts, what it gives the element. No value
    // has it.
    signature,
    // Nothing held as a value, with no parts and no size: what a `T` is when the function given for `f: () -> T` gives
    // nothing (the user's choice M, docs/design/function-values.md), and what `f: f64 -> nothing` gives.
    nothing,
    // A list of `element`s, `List[f64]` (docs/design/lists.md): where its elements are, how many, and room for how
    // many; the elements live in a block of the program's heap.
    list,
};

// What a function's written type says of what it gives: the caller's own, or a part of an input, only to look at or to
// change, a slice of it never in size (docs/design/given-back-to-change.md).
enum class GivenBack : std::uint8_t {
    own,
    look,
    toChange,
    sliceToChange,
};

// Before the type, as Caracal writes it.
constexpr std::string_view wordsOf(GivenBack given) {
    return given == GivenBack::look            ? "look "
           : given == GivenBack::toChange      ? "mut "
           : given == GivenBack::sliceToChange ? "mut slice "
                                               : "";
}

constexpr bool isToChange(GivenBack given) {
    return given == GivenBack::toChange || given == GivenBack::sliceToChange;
}

struct BuiltType {
    BuiltKind kind;
    // An interval's ends and a range's points: a number type. Unused by a tuple and a struct.
    Type element = Type::nothing;
    // A tuple's parts, two or more, in order; and their names, as many, or none if its parts have none. A name is
    // part of the type (the user's rule), so `(x: f64, y: f64)` and `(y: f64, x: f64)` are two types.
    std::vector<Type> parts = {};
    std::vector<base::NameId> names = {};
    // A struct's name and its definition's number, which makes it a type of its own whatever its fields; those are its
    // `parts` and `names`, given once every struct has its type (TypeTable::setFields).
    base::NameId structName = {};
    std::uint32_t definition = 0;
    // What a struct's blanks are, `f64` in `Pair[f64]`: with the definition, what makes it one type.
    std::vector<Type> blankTypes = {};
    bool fieldsGiven = false;
    // A function's written type giving a part of an input, `List[f64] -> look List[f64]`.
    GivenBack givenBack = GivenBack::own;
    // A function's written type saying `-> nothing`, its element nothing: a call gives no value, where one giving a
    // `T` that is nothing gives nothing held (docs/design/function-values.md).
    bool givesNoValue = false;
    // A function's written type saying `-> Picture*`, its element the list: one thing given counts as a list of it
    // (docs/design/one-or-many.md).
    bool givesSeveral = false;
    // Which of a written function type's inputs say `keep`, `keep List[f64] -> i64`: what is given is handed over
    // (docs/design/parameters.md). Empty when none does.
    std::vector<bool> keeps = {};
    // Which say `mut`, `mut List[f64] -> nothing`: the function given may change it (docs/design/function-values.md).
    // Empty when none does.
    std::vector<bool> muts = {};
    // Which of those say `mut slice`, `mut slice List[f64] -> nothing`: the function given may be given a slice, so it
    // keeps the size (docs/design/slices-as-inputs.md). Empty when none does.
    std::vector<bool> slices = {};

    bool keepsInput(std::size_t input) const {
        return input < keeps.size() && keeps[input];
    }

    bool mutsInput(std::size_t input) const {
        return input < muts.size() && muts[input];
    }

    bool slicesInput(std::size_t input) const {
        return input < slices.size() && slices[input];
    }
};

/*
 * The types built from others, each made once: asking again for one shape gives the same Type, so comparing two types
 * stays comparing two numbers. Types are numbered in the order first asked for, which the source decides (rule 9).
 * The cost grows with the shapes a program uses, never with how often it uses them.
 */
class TypeTable {
public:
    Type intern(BuiltType shape) {
        const auto [found, isNew] = byShape.try_emplace(keyOf(shape), typeAt(shapes.size()));
        if (isNew) {
            shapes.push_back(std::move(shape));
        }
        return found->second;
    }

    const BuiltType& shape(Type type) const {
        return shapes[static_cast<std::size_t>(type) - static_cast<std::size_t>(Type::firstBuilt)];
    }

    bool isTuple(Type type) const {
        return isBuilt(type) && shape(type).kind == BuiltKind::tuple;
    }

    bool isStruct(Type type) const {
        return isBuilt(type) && shape(type).kind == BuiltKind::structure;
    }

    bool isFunction(Type type) const {
        return isBuilt(type) && shape(type).kind == BuiltKind::function;
    }

    // Whether it is made of parts read one by one: a tuple, a struct, a function's kept variables, or nothing's none.
    bool hasParts(Type type) const {
        return isTuple(type) || isStruct(type) || isFunction(type) || isNothing(type);
    }

    bool isList(Type type) const {
        return isBuilt(type) && shape(type).kind == BuiltKind::list;
    }

    // Whether a value of it is a list or holds one in any part: what is moved, and copied only by `.copy()`
    // (docs/design/memory.md).
    bool holdsList(Type type) const {
        return foundHoldsList(type).value_or(false);
    }

    // A list of lists of single values, rows whose numbers can line up in columns.
    bool isGrid(Type type) const {
        if (!isList(type) || !isList(shape(type).element)) {
            return false;
        }
        const Type number = shape(shape(type).element).element;
        return !hasParts(number) && !isList(number);
    }

    bool isSignature(Type type) const {
        return isBuilt(type) && shape(type).kind == BuiltKind::signature;
    }

    // Nothing held as a value, as a `T` may be.
    bool isNothing(Type type) const {
        return isBuilt(type) && shape(type).kind == BuiltKind::nothing;
    }

    Type nothingValue() {
        return intern({.kind = BuiltKind::nothing});
    }

    // A struct's fields, which are no part of what makes it one type, so it stays the same Type.
    void setFields(Type type, std::vector<Type> fields, std::vector<base::NameId> names) {
        BuiltType& built = shapes[static_cast<std::size_t>(type) - static_cast<std::size_t>(Type::firstBuilt)];
        built.parts = std::move(fields);
        built.names = std::move(names);
        built.fieldsGiven = true;
        knownHoldsList.erase(type);
    }

    std::size_t size() const {
        return shapes.size();
    }

    // As Caracal writes it: a box's label in `[ ]`, as `List[Particle]` (docs/design/syntax.md); a tuple's parts in
    // brackets, each name before its type as a parameter's, `(low: f64, high: f64)`; a struct by its name, and what
    // its blanks are, `Pair[f64]`. With `tupleDepth`, tuples and such structs nested deeper than that are `…`, so a
    // huge type is written in bounded time (docs/design/functions.md).
    std::string name(Type type, const base::Interner& partNames,
                     std::optional<std::size_t> tupleDepth = std::nullopt) const {
        if (!isBuilt(type)) {
            return std::string(nameOf(type));
        }
        const BuiltType& built = shape(type);
        const std::optional<std::size_t> inside =
            tupleDepth && *tupleDepth > 0 ? std::optional(*tupleDepth - 1) : tupleDepth;
        if (built.kind == BuiltKind::structure) {
            std::string text(partNames.text(built.structName));
            if (built.blankTypes.empty()) {
                return text;
            }
            if (tupleDepth == 0) {
                return "\U00002026";
            }
            for (std::size_t blank = 0; blank < built.blankTypes.size(); ++blank) {
                text += (blank == 0 ? "[" : ", ") + name(built.blankTypes[blank], partNames, inside);
            }
            return text + "]";
        }
        if (built.kind == BuiltKind::function) {
            return built.element == Type::nothing ? "function" : name(built.element, partNames, tupleDepth);
        }
        if (built.kind == BuiltKind::nothing) {
            return "nothing";
        }
        if (built.kind == BuiltKind::signature) {
            // One input goes without brackets, unless it is a tuple: its own would look like several inputs.
            const bool bare = built.parts.size() == 1 && !isTuple(built.parts.front());
            std::string text = bare ? "" : "(";
            for (std::size_t part = 0; part < built.parts.size(); ++part) {
                text += part == 0 ? "" : ", ";
                text += (built.keepsInput(part)    ? "keep "
                         : built.slicesInput(part) ? "mut slice "
                         : built.mutsInput(part)   ? "mut "
                                                   : "") +
                        name(built.parts[part], partNames, tupleDepth);
            }
            text += bare ? " -> " : ") -> ";
            if (built.givesSeveral) {
                return text + name(shape(built.element).element, partNames, tupleDepth) + "*";
            }
            return text + std::string(wordsOf(built.givenBack)) + name(built.element, partNames, tupleDepth);
        }
        if (built.kind != BuiltKind::tuple) {
            const char* label = built.kind == BuiltKind::interval ? "Interval"
                                : built.kind == BuiltKind::range  ? "Range"
                                                                  : "List";
            return std::format("{}[{}]", label, name(built.element, partNames, tupleDepth));
        }
        if (tupleDepth == 0) {
            return "\U00002026";
        }
        std::string text = "(";
        for (std::size_t part = 0; part < built.parts.size(); ++part) {
            text += part == 0 ? "" : ", ";
            if (!built.names.empty()) {
                text += std::format("{}: ", partNames.text(built.names[part]));
            }
            text += name(built.parts[part], partNames, inside);
        }
        return text + ")";
    }

private:
    // Asked once a type, as a type may hold another many times over; none, and not kept, while a struct in it has no
    // fields yet.
    std::optional<bool> foundHoldsList(Type type) const {
        if (isList(type)) {
            return true;
        }
        if (!hasParts(type)) {
            return false;
        }
        if (const auto known = knownHoldsList.find(type); known != knownHoldsList.end()) {
            return known->second;
        }
        bool holds = false;
        bool unknown = isStruct(type) && !shape(type).fieldsGiven;
        for (const Type part : shape(type).parts) {
            const std::optional<bool> found = foundHoldsList(part);
            unknown = unknown || !found;
            holds = holds || found.value_or(false);
        }
        // One part surely holding a list decides, whatever the others turn out to be: `Box[T]` with a `List[T]`.
        if (unknown && !holds) {
            return std::nullopt;
        }
        knownHoldsList.emplace(type, holds);
        return holds;
    }

    static Type typeAt(std::size_t row) {
        return static_cast<Type>(static_cast<std::size_t>(Type::firstBuilt) + row);
    }

    // The whole shape as numbers: its kind, definition, element, parts and names, the part count first so no two shapes
    // meet; a struct's definition and what its blanks are.
    static std::vector<std::uint32_t> keyOf(const BuiltType& shape) {
        if (shape.kind == BuiltKind::structure) {
            std::vector<std::uint32_t> key = {static_cast<std::uint32_t>(shape.kind), shape.definition};
            for (const Type blankType : shape.blankTypes) {
                key.push_back(static_cast<std::uint32_t>(blankType));
            }
            return key;
        }
        std::vector<std::uint32_t> key = {static_cast<std::uint32_t>(shape.kind), shape.definition,
                                          static_cast<std::uint32_t>(shape.element),
                                          static_cast<std::uint32_t>(shape.parts.size())};
        for (const Type part : shape.parts) {
            key.push_back(static_cast<std::uint32_t>(part));
        }
        for (const base::NameId name : shape.names) {
            key.push_back(name.value);
        }
        key.push_back(static_cast<std::uint32_t>(shape.givenBack));
        key.push_back(shape.givesNoValue ? 1 : 0);
        key.push_back(shape.givesSeveral ? 1 : 0);
        // Its length first, so the `mut`s after it are never read as `keep`s.
        key.push_back(static_cast<std::uint32_t>(shape.keeps.size()));
        for (const bool keeps : shape.keeps) {
            key.push_back(keeps ? 1 : 0);
        }
        for (const bool muts : shape.muts) {
            key.push_back(muts ? 1 : 0);
        }
        for (const bool slices : shape.slices) {
            key.push_back(slices ? 1 : 0);
        }
        return key;
    }

    std::vector<BuiltType> shapes;
    // Ordered by the numbers, never by address (rule 9).
    std::map<std::vector<std::uint32_t>, Type> byShape;
    mutable std::map<Type, bool> knownHoldsList;
};

} // namespace program
