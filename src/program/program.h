#pragma once

#include "base/index.h"

#include <cstdint>
#include <vector>

namespace program {

/*
 * The checked program as plain data (docs/LAYOUT.md): what the checker found, which lowering turns into LLVM's code.
 * So far the first program's: whole-number constants and printing them, in the order the file's lines run.
 */
enum class Type : std::uint8_t {
    i64,
};

using ValueId = base::Index<struct ValueTag>;

struct Value {
    Type type;
    std::int64_t integer;
};

enum class StatementKind : std::uint8_t {
    print,
};

struct Statement {
    StatementKind kind;
    ValueId argument;
};

struct Program {
    base::IndexVector<ValueId, Value> values;
    // A script's lines, run top to bottom when the program starts.
    std::vector<Statement> topLevel;
};

} // namespace program
