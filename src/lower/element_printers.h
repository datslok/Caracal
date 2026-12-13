#pragma once

#include "base/interner.h"
#include "lower/runtime.h"
#include "lower/types.h"
#include "program/types.h"

#include <llvm/IR/Function.h>
#include <llvm/IR/Module.h>

#include <map>
#include <string>
#include <utility>

namespace lower {

// What stands before a tuple's or struct's part as it prints: `Vec2(x = ` before the first, `, y = ` before the next.
std::string textBeforePart(const program::BuiltType& shape, const base::Interner& names, std::size_t part);

/*
 * For each type printed in a list of structs, tuples or lists, a function gathering one value's text
 * (src/runtime/print_rows.h), made the first time it is asked for. A part or element that is a tuple, struct or list is
 * gathered by its own type's function, so the code grows with the types printed, not with how often one lies inside
 * others.
 */
class ElementPrinters {
public:
    ElementPrinters(const program::TypeTable& table, const base::Interner& names, Types& types, Runtime& runtime,
                    llvm::Module& module)
        : table(table), names(names), types(types), runtime(runtime), module(module) {}

    // caracal.gather(element, decimals, text); a type printed both with `decimals` and without has two, so a program
    // carries only the formatting it uses.
    llvm::Function* of(program::Type type, bool hasDecimals);

private:
    llvm::Function* made(program::Type type, bool hasDecimals);
    // The value of `type` lying at `address`.
    void gather(llvm::IRBuilder<>& builder, llvm::Value* address, program::Type type, llvm::Value* gathered,
                llvm::Value* decimals, bool hasDecimals);
    void gatherList(llvm::IRBuilder<>& builder, llvm::Value* address, program::Type type, llvm::Value* gathered,
                    llvm::Value* decimals, bool hasDecimals);

    const program::TypeTable& table;
    const base::Interner& names;
    Types& types;
    Runtime& runtime;
    llvm::Module& module;
    // Only looked up: the program's layout follows the order of first use (rule 9).
    std::map<std::pair<program::Type, bool>, llvm::Function*> functions;
};

} // namespace lower
