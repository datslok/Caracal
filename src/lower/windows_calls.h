#pragma once

#include "lower/lower.h"

#include <llvm/IR/Function.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/Module.h>

#include <vector>

namespace lower {

// Where bytes go: the program's output, or standard error, where a run-time error goes (docs/design/errors.md).
enum class Stream { output, error };

/*
 * Every call into Windows, in this one file (the user's choice, docs/design/building.md): kernel32 for now, so a later
 * move to ntdll touches only here. Each function is declared the first time it is used and listed as an import.
 */
class WindowsCalls {
public:
    WindowsCalls(llvm::Module& module, std::vector<Import>& imports) : module(module), imports(imports) {}

    // The number naming a stream, for a function that writes to either.
    llvm::Value* streamNumber(llvm::IRBuilder<>& builder, Stream stream) const;

    // Writes the bytes to the stream a streamNumber names, as plain bytes; WriteConsoleW for a console comes with text.
    void write(llvm::IRBuilder<>& builder, llvm::Value* stream, llvm::Value* bytes, llvm::Value* length);

    // Ends the process with the exit code, every thread with it.
    void exitProcess(llvm::IRBuilder<>& builder, llvm::Value* code);

private:
    llvm::Function* declare(const char* name, llvm::FunctionType* type);

    llvm::Module& module;
    std::vector<Import>& imports;
};

} // namespace lower
