#pragma once

#include "lower/lower.h"

#include <llvm/IR/Function.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/Module.h>

#include <cstdint>
#include <vector>

namespace lower {

// Where bytes go: the program's output, or standard error, where a run-time error goes (docs/design/errors.md).
enum class Stream { output, error };

/*
 * Every call into Windows, in this one file (the user's choice, docs/design/building.md): kernel32, ntdll for memory,
 * and user32 and gdi32 for a window, so a later move to ntdll touches only here. Each function is declared the first
 * time it is used and listed as an import.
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

    // Windows' calls for walking the stack, as the runtime's StackWalking (src/runtime/stack_table.h) in the frame:
    // RtlCaptureContext, RtlLookupFunctionEntry and RtlVirtualUnwind, which the runtime calls through it.
    llvm::Value* stackWalking(llvm::IRBuilder<>& builder);

    // Keeps this many bytes of the thread's stack back for its stack overflow handler: SetThreadStackGuarantee.
    void keepStackForOverflow(llvm::IRBuilder<>& builder, std::uint32_t bytes);
    // ntdll's calls for memory, as the runtime's WindowsMemoryCalls (src/runtime/allocator.h), stored into `place`:
    // NtAllocateVirtualMemory and NtFreeVirtualMemory, which the heap's page source calls through it.
    void storeMemoryCalls(llvm::IRBuilder<>& builder, llvm::Value* place);
    // The calls for a window on the screen, as the runtime's DesktopCalls (src/runtime/desktop_window.h, which names
    // them), stored into `place`: from user32, gdi32 and kernel32.
    void storeDesktopCalls(llvm::IRBuilder<>& builder, llvm::Value* place);
    // Calls the handler first for every exception on any thread: AddVectoredExceptionHandler.
    void addExceptionHandler(llvm::IRBuilder<>& builder, llvm::Function* handler);
    // The running thread's stack in bytes, its highest address less its lowest: GetCurrentThreadStackLimits.
    llvm::Value* stackBytes(llvm::IRBuilder<>& builder);

private:
    llvm::Function* declare(const char* name, llvm::FunctionType* type, const char* library = "kernel32.dll");

    llvm::Module& module;
    std::vector<Import>& imports;
};

} // namespace lower
