#pragma once

#include "lower/lower.h"

#include <llvm/IR/Function.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/Module.h>

#include <vector>

namespace lower {

/*
 * Every call into Windows, in this one file (the user's choice, docs/design/building.md): kernel32 for now, so a later
 * move to ntdll touches only here. Each function is declared the first time it is used and listed as an import.
 */
class WindowsCalls {
public:
    WindowsCalls(llvm::Module& module, std::vector<Import>& imports) : module(module), imports(imports) {}

    // Writes the bytes to standard output, as plain bytes; WriteConsoleW for a console comes with text.
    void writeOutput(llvm::IRBuilder<>& builder, llvm::Value* bytes, llvm::Value* length);

    // Ends the process with the exit code, every thread with it.
    void exitProcess(llvm::IRBuilder<>& builder, llvm::Value* code);

private:
    llvm::Function* declare(const char* name, llvm::FunctionType* type);

    llvm::Module& module;
    std::vector<Import>& imports;
};

} // namespace lower
