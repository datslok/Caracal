#pragma once

#include "base/big_integer.h"
#include "base/interner.h"
#include "diagnostics/kind.h"
#include "program/program.h"

#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <vector>

// The program's instructions worked out while compiling, on values known then: a const's formula, and the checks of the
// structs built in it (docs/architecture/consts.md).

namespace check {

// A whole number or a bool; a decimal; a tuple or struct; an interval or a range.
enum class KnownKind : std::uint8_t { whole, decimal, parts, interval };

struct KnownValue {
    KnownKind kind = KnownKind::whole;
    program::Type type = program::Type::nothing;
    // A whole number, or a bool as 1 or 0; also a range's step.
    base::BigInteger whole = 0;
    // A decimal; an f32 is exact as an f64.
    double decimal = 0;
    // A tuple's or struct's parts, or an interval's or a range's two ends.
    std::vector<KnownValue> parts = {};
    // An interval's or a range's ends left out.
    bool openStart = false;
    bool openEnd = false;
};

// A struct's checks called on fields known: worked out later, once their body is checked.
struct KnownChecks {
    program::FunctionId function;
    std::vector<KnownValue> fields;
    // Where the struct is built.
    base::Position at;
};

// Why instructions couldn't be worked out to their end.
struct KnownStop {
    // What a program would stop with, as an error of this kind; none where only the program running can tell.
    std::optional<diagnostics::Kind> kind = std::nullopt;
    std::string said = {};
    program::Instruction instruction = {.op = program::Op::call};
    // The field whose left-out default it stopped in, the innermost.
    std::optional<base::NameId> defaultOf = std::nullopt;
};

class KnownRun {
public:
    // `checkName` is the name every struct's checks have as a function: a keyword, so no other function's. With no
    // `arguments`, a const's formula, whose function's locals only the program running knows. `depth` counts the
    // fillers this one runs inside.
    KnownRun(const program::Program& program, const program::Function& function, base::NameId checkName,
             std::optional<std::vector<KnownValue>> arguments = std::nullopt, std::uint32_t depth = 0);

    // Works out the function's instructions from `begin` up to `end`, passing over what a program would; why it
    // stopped, if it did. Grows with the instructions passed.
    std::optional<KnownStop> run(std::uint32_t begin, std::uint32_t end);
    // An instruction's value; none if it wasn't worked out.
    const KnownValue* valueOf(std::uint32_t instruction) const;

    // The structs with checks built on the way, in order.
    std::vector<KnownChecks> checks = {};

private:
    using Result = std::expected<KnownValue, KnownStop>;

    const program::Instruction& instructionAt(std::uint32_t at) const;
    std::uint32_t endOf(std::uint32_t start, program::Op wanted) const;
    std::uint32_t next(std::uint32_t at);
    Result workOut(const program::Instruction& instruction);
    Result local(const program::Instruction& instruction) const;
    Result parts(const program::Instruction& instruction) const;
    Result writeLocal(const program::Instruction& instruction);
    Result call(const program::Instruction& instruction);
    Result fillDefaults(const program::Instruction& instruction, std::vector<KnownValue> given);
    std::optional<base::NameId> defaultAt(std::uint32_t at) const;
    Result arithmetic(const program::Instruction& instruction, const KnownValue& left, const KnownValue& right) const;
    Result power(const program::Instruction& instruction, const KnownValue& number, const KnownValue& exponent) const;
    Result convert(const program::Instruction& instruction, const KnownValue& value) const;
    Result maths(const program::Instruction& instruction, const KnownValue& number) const;
    Result clamp(const program::Instruction& instruction, const KnownValue& number, const KnownValue& interval) const;

    const program::Program& program;
    const program::Function& function;
    base::NameId checkName;
    // The function's locals, its arguments first; none for a const's formula.
    std::vector<std::optional<KnownValue>> locals;
    std::uint32_t depth = 0;
    std::optional<KnownValue> returned;
    std::uint32_t firstAt = 0;
    // By instruction, from firstAt on.
    std::vector<std::optional<KnownValue>> values;
    // Which side each open `if c then a else b` takes, the innermost last.
    std::vector<bool> takesFirst;
};

} // namespace check
