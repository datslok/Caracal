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
 * Gives a list's memory back (docs/design/memory.md): its block, and for a list of lists every list inside it first. A
 * list of anything else is one call and no loop, so only lists of lists pay for their rows. For each type of list of
 * lists one function frees the lists inside, made the first time it is asked for, calling the next type's for lists
 * deeper still.
 */
class ListFreeing {
public:
    ListFreeing(const program::TypeTable& table, Types& types, Runtime& runtime, llvm::Module& module, bool frees)
        : table(table), types(types), runtime(runtime), module(module), frees(frees) {}

    // `list` holds the three numbers of a list of the type `type`.
    void freeList(llvm::IRBuilder<>& builder, llvm::Value* list, program::Type type);
    // Only the lists inside it, as `clear` does, its own block kept; nothing for a list of anything else.
    void freeInside(llvm::IRBuilder<>& builder, llvm::Value* list, program::Type type);

private:
    llvm::Function* made(program::Type type);

    const program::TypeTable& table;
    Types& types;
    Runtime& runtime;
    llvm::Module& module;
    const bool frees;
    // Only looked up: the program's layout follows the order of first use (rule 9).
    std::map<program::Type, llvm::Function*> functions;
};

} // namespace lower
