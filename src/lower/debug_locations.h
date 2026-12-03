#pragma once

#include "base/position.h"
#include "program/program.h"
#include "source/source_files.h"

#include <llvm/IR/DIBuilder.h>
#include <llvm/IR/DebugInfoMetadata.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Module.h>

#include <string_view>
#include <vector>

namespace lower {

/*
 * Where each function and call is in the source, handed to LLVM as debug data: names, lines, columns and inlined
 * calls, no variables or types. LLVM writes them as DWARF into the object, the compiler reads
 * them back after codegen to build the table a run-time error's call stack is named from, and lld leaves them out of
 * the program (docs/research/CALL_STACK.md). Files are named as the compiler's messages name them.
 */
class DebugLocations {
public:
    DebugLocations(llvm::Module& module, const source::SourceFiles& files);

    // The function's own entry in the debug data, attached to its LLVM function. The script's name is empty: what the
    // call stack calls its lines is the stack-print step's question (ROADMAP.md).
    llvm::DISubprogram* describe(llvm::Function& target, const program::Function& function, std::string_view name);

    llvm::DILocation* at(base::Position position, llvm::DISubprogram* scope) const;

    // Ends the debug data; after it, nothing more may be described.
    void finish();

private:
    llvm::Module& module;
    const source::SourceFiles& files;
    llvm::DIBuilder builder;
    // One per source file, by its number.
    std::vector<llvm::DIFile*> fileEntries;
    llvm::DISubroutineType* functionType;
};

} // namespace lower
