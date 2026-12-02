#pragma once

#include "program/program.h"

#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>

#include <memory>
#include <string>
#include <vector>

namespace lower {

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

// Whether lowering can run the program yet: so far only `print` of whole numbers written in the script; the
// `lower-slice` step widens it (ROADMAP.md) and this goes.
bool canLower(const program::Program& program);

// The checked program into LLVM's code for 64-bit Windows, with no C library (docs/design/building.md).
LoweredProgram lowerProgram(const program::Program& program, llvm::LLVMContext& context);

} // namespace lower
