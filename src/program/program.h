#pragma once

#include "base/index.h"
#include "base/interner.h"
#include "base/position.h"

#include <cstdint>
#include <string_view>
#include <vector>

namespace program {

/*
 * The checked program as plain data (docs/LAYOUT.md): what the checker found, which lowering turns into LLVM's code
 * (docs/architecture/checker.md). Each function's body is a flat run of instructions, its blocks marked by start and
 * end instructions as WebAssembly's are, so lowering reads it front to back with a stack and never recurses. An
 * instruction that gives a value is named by its index; its operands are earlier instructions.
 */
enum class Type : std::uint8_t {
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
};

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

using InstructionId = base::Index<struct InstructionTag>;
using LocalId = base::Index<struct LocalTag>;
using FunctionId = base::Index<struct FunctionTag>;
using IntegerId = base::Index<struct IntegerTag>;
using DecimalId = base::Index<struct DecimalTag>;

enum class Op : std::uint8_t {
    // Values. `first` is the IntegerId or DecimalId; a whole number's bits are cut to the instruction's type, so a u64
    // above the largest int64 is kept as its bits.
    integer,
    decimal,
    // `first` is the local.
    readLocal,
    // `first` is the local, `second` the value; gives nothing.
    writeLocal,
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
    // `first` to the power `second` (docs/design/powers.md), whole numbers only for now: `first` of the
    // instruction's type, `second` of any whole type. A negative power or a result that doesn't fit stops the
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
    // `first` is the FunctionId, `second` where its arguments start in Program::arguments; as many as it has
    // parameters.
    call,
    // `first` is the value; gives nothing.
    print,
    // Blocks. `if`: ifStart (`first` the condition), the instructions, optionally elseStart and more, then ifEnd.
    ifStart,
    elseStart,
    ifEnd,
    // `while`: loopStart, the condition's instructions, exitUnless (`first` the condition), the body, loopEnd.
    loopStart,
    exitUnless,
    loopEnd,
    // `for i in a .. b`: forStart (`first` the local, `second` the start value, `third` the end value), the body,
    // loopEnd. `inclusive` says `..` rather than `..<`.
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
    // `..` rather than `..<`, on forStart only.
    bool inclusive = false;
    std::uint32_t first = 0;
    std::uint32_t second = 0;
    std::uint32_t third = 0;
    // Where a run-time error points, on arithmetic that can fail: its operator. On a call, the called name, where a
    // run-time error's call stack points (docs/design/errors.md).
    base::Position at = {};
};

struct Local {
    base::NameId name;
    Type type;
    // The local whose storage it shares: itself, unless it was defined in every branch of an `if` and so lives on
    // after it as one variable (docs/design/syntax.md), when every branch's local shares the first branch's storage.
    LocalId storage;
};

struct Function {
    base::NameId name;
    // Where it is defined: its name; for the script, its file's first byte.
    base::Position at = {};
    Type returnType = Type::nothing;
    // Its parameters are its first locals, in order.
    std::uint32_t parameterCount = 0;
    // Its locals, and its instructions, as half-open ranges of the program's.
    std::uint32_t firstLocal = 0;
    std::uint32_t localCount = 0;
    std::uint32_t firstInstruction = 0;
    std::uint32_t instructionCount = 0;
};

struct Program {
    base::IndexVector<FunctionId, Function> functions;
    base::IndexVector<InstructionId, Instruction> instructions;
    base::IndexVector<LocalId, Local> locals;
    base::IndexVector<IntegerId, std::int64_t> integers;
    base::IndexVector<DecimalId, double> decimals;
    // Every call's arguments, each an instruction's value, in order.
    std::vector<InstructionId> arguments;
    // The script's own lines, run top to bottom when the program starts: a function with no parameters.
    FunctionId script;
};

} // namespace program
