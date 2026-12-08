#pragma once

#include "base/interner.h"
#include "lower/options.h"
#include "program/program.h"
#include "source/source_files.h"

#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>

#include <memory>
#include <string>
#include <vector>

namespace lower {

// What programs are built for, here and in codegen/: 64-bit Windows with Microsoft's conventions (__chkstk, CodeView,
// what lld-link and Windows' debuggers expect, docs/research/BACKEND_WINDOWS.md).
inline constexpr const char* windowsTriple = "x86_64-pc-windows-msvc";

// The function Windows starts the program at; there's no C runtime's mainCRTStartup in between.
inline constexpr const char* entryName = "caracalStart";

// A function the program calls in a system library, such as WriteFile in kernel32.dll.
struct Import {
    std::string library;
    std::string function;
};

struct LoweredProgram {
    std::unique_ptr<llvm::Module> module;
    // Only what the program calls, in the order first used (rule 9), so the linker gets only that.
    std::vector<Import> imports;
};

// The checked program into LLVM's code for 64-bit Windows, with no C library (docs/design/building.md). The files
// give run-time errors their places; with the names, they give LLVM's debug data each function and call.
LoweredProgram lowerProgram(const program::Program& program, const source::SourceFiles& files,
                            const base::Interner& names, const Options& options, llvm::LLVMContext& context);

} // namespace lower
