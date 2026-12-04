#pragma once

#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace program {

// The types of the checked program's values: the named ones, and those built from them as a program asks for them.
enum class Type : std::uint16_t {
    // What a call that gives no value gives, such as print(1).
    nothing,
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
    // True or false: what comparisons give and conditions take. Its spelling waits for the booleans' decision.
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

// A number type's size in bits; 1 for true or false.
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

// Its name as Caracal writes it: `u8`, `f32`. Nothing and true or false have no spelling yet.
constexpr std::string_view nameOf(Type type) {
    constexpr std::string_view numberNames[] = {"i8", "i16", "i32", "i64", "u8", "u16", "u32", "u64", "f32", "f64"};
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

// What a type built from another is: an interval `a .. b` or a range `a .. b by c` (docs/design/intervals.md).
enum class BuiltKind : std::uint8_t {
    interval,
    range,
};

struct BuiltType {
    BuiltKind kind;
    // What its ends and points are: a number type.
    Type element;
};

/*
 * The types built from others, each made once: asking again for one shape gives the same Type, so comparing two types
 * stays comparing two numbers. Types are numbered in the order first asked for, which the source decides (rule 9).
 */
class TypeTable {
public:
    Type intern(BuiltType shape) {
        const auto [found, isNew] = byShape.try_emplace(keyOf(shape), typeAt(shapes.size()));
        if (isNew) {
            shapes.push_back(shape);
        }
        return found->second;
    }

    const BuiltType& shape(Type type) const {
        return shapes[static_cast<std::size_t>(type) - static_cast<std::size_t>(Type::firstBuilt)];
    }

    std::size_t size() const {
        return shapes.size();
    }

    // As Caracal writes it: a box's label in `[ ]`, as `List[Particle]` (docs/design/syntax.md).
    std::string name(Type type) const {
        if (!isBuilt(type)) {
            return std::string(nameOf(type));
        }
        const BuiltType& built = shape(type);
        return std::format("{}[{}]", built.kind == BuiltKind::interval ? "Interval" : "Range", name(built.element));
    }

private:
    static Type typeAt(std::size_t row) {
        return static_cast<Type>(static_cast<std::size_t>(Type::firstBuilt) + row);
    }

    static std::uint32_t keyOf(BuiltType shape) {
        return static_cast<std::uint32_t>(shape.kind) << 16 | static_cast<std::uint32_t>(shape.element);
    }

    std::vector<BuiltType> shapes;
    std::unordered_map<std::uint32_t, Type> byShape;
};

} // namespace program
