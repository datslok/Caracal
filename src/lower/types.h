#pragma once

#include "lower/options.h"
#include "program/types.h"

#include <llvm/IR/DataLayout.h>
#include <llvm/IR/Type.h>

#include <cstdint>
#include <vector>

namespace lower {

/*
 * Each Caracal type as LLVM's, worked out the first time it is asked for, so a large struct's fields are walked once
 * and not at every instruction. A large tuple or struct lives in memory and its value is an address
 * (docs/architecture/large-structs.md); everything else is an LLVM value.
 */
class Types {
public:
    Types(const program::TypeTable& table, llvm::LLVMContext& context, const llvm::DataLayout& layout,
          const Options& options);

    llvm::Type* of(program::Type type);
    bool isLarge(program::Type type);
    std::uint64_t bytes(program::Type type);

private:
    struct Known {
        llvm::Type* type = nullptr;
        // How many numbers and bools it holds, parts of parts too.
        std::uint64_t numbers = 1;
        bool isLarge = false;
    };
    const Known& known(program::Type type);
    llvm::Type* made(program::Type type);
    std::uint64_t numbersIn(program::Type type);

    const program::TypeTable& table;
    llvm::LLVMContext& context;
    const llvm::DataLayout& layout;
    const Options& options;
    // By the type's number.
    std::vector<Known> all;
};

} // namespace lower
