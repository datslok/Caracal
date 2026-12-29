#pragma once

#include "lower/options.h"
#include "program/program.h"
#include "program/types.h"

#include <llvm/IR/DataLayout.h>
#include <llvm/IR/DerivedTypes.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/Metadata.h>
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
    // As it lies in memory, also inside a tuple, a struct or a list: a bool is a byte, 0 or 1, so every bit of it is
    // written and copying memory copies nothing undefined (Clang's way, docs/research/BOOLEANS.md).
    llvm::Type* inMemory(program::Type type);
    // Which of LLVM's fields a part of a tuple or struct is: they may lie in another order than written
    // (docs/architecture/field-order.md), so a part's own number never goes to LLVM.
    unsigned field(program::Type whole, std::uint32_t part);
    // Where the part lies in the tuple or struct lying at `place`.
    llvm::Value* partAt(llvm::IRBuilder<>& builder, program::Type whole, llvm::Value* place, std::uint32_t part);
    bool isLarge(program::Type type);
    // Whether the function is given its parameter's address: `mut`, large, or one it may give back by its place.
    bool isByAddress(const program::Program& program, const program::Function& function, std::uint32_t parameter);
    // Whether the caller gives a place for the result first: a large one, or one given back by its place, which a new
    // one is written to.
    bool takesResultPlace(const program::Program& program, const program::Function& function);
    // What a function tells its caller of a window it gives back (Function::toldHolders): the number of the input it
    // lies in, then where each struct lies, null for none. Its place comes after the parameters.
    llvm::StructType* told(const program::Function& function);
    std::uint64_t bytes(program::Type type);
    // The promise to LLVM on each read and write of memory holding it: writing a number or bool never changes one of
    // another type, nor a list's address, length or room, nor the other way round
    // (docs/architecture/number-promise.md). None for a value holding both numbers and a list.
    llvm::AAMDNodes promise(program::Type type);

private:
    struct Known {
        llvm::Type* type = nullptr;
        // How many numbers and bools it holds, parts of parts too.
        std::uint64_t numbers = 1;
        llvm::MDNode* promise = nullptr;
        bool isLarge = false;
        // Of a tuple or struct: which field each part is.
        std::vector<unsigned> fields = {};
    };
    const Known& known(program::Type type);
    llvm::Type* made(program::Type type);
    llvm::Type* madeOfParts(program::Type type, Known& entry);
    std::uint64_t numbersIn(program::Type type);
    llvm::MDNode* promiseOf(program::Type type);

    const program::TypeTable& table;
    llvm::LLVMContext& context;
    const llvm::DataLayout& layout;
    const Options& options;
    // Kinds of memory: any number or bool, each type's own below it, and what a list lies as.
    llvm::MDNode* numbers;
    llvm::MDNode* onlyList;
    // By the type's number.
    std::vector<Known> all;
};

} // namespace lower
