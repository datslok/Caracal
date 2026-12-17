#pragma once

#include "lower/runtime.h"
#include "lower/types.h"
#include "program/types.h"

#include <llvm/IR/Function.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/Module.h>

#include <map>

namespace lower {

/*
 * Gives the memory of a list, or of the lists a tuple or struct holds, back (docs/design/memory.md): a list's block,
 * and first whatever lists its elements hold. A list of anything else is one call and no loop, so only those holding
 * lists pay for them. One function per type frees what lies inside it, made the first time it is asked for, calling
 * those of the types deeper still, so the code grows with the types and the time with the lists inside.
 */
class ListFreeing {
public:
    ListFreeing(const program::TypeTable& table, Types& types, Runtime& runtime, llvm::Module& module, bool frees)
        : table(table), types(types), runtime(runtime), module(module), frees(frees) {}

    // A value of `type` as it is kept while lowering, a large one its address; nothing for a type holding no list.
    void free(llvm::IRBuilder<>& builder, llvm::Value* value, program::Type type);
    // Only the lists inside a list's elements, as `clear` does, its own block kept.
    void freeInside(llvm::IRBuilder<>& builder, llvm::Value* list, program::Type type);
    // Only a list's own block, its elements moved out; nothing for one with no room, a window.
    void freeEmptied(llvm::IRBuilder<>& builder, llvm::Value* list, program::Type type);

private:
    void freeBlock(llvm::IRBuilder<>& builder, llvm::Value* list, program::Type type, bool withInside);
    llvm::Function* functionOf(program::Type type);
    llvm::Function* madeForElements(program::Type list);
    llvm::Function* madeForParts(program::Type type);
    // What lies at `address`, as a value of `type` is kept: a large one by that address.
    llvm::Value* lyingAt(llvm::IRBuilder<>& builder, llvm::Value* address, program::Type type);

    const program::TypeTable& table;
    Types& types;
    Runtime& runtime;
    llvm::Module& module;
    const bool frees;
    // Only looked up: the program's layout follows the order of first use (rule 9).
    std::map<program::Type, llvm::Function*> functions;
};

} // namespace lower
