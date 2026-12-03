#pragma once

#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/Object/ObjectFile.h>

#include <memory>

namespace codegen {

// Every function with a place in the debug data made external, after optimising and before codegen, so the table's
// own object can point at it; the linker joins them (docs/architecture/compiling.md).
void exposeFunctionsToTheStackTable(llvm::Module& module);

/*
 * The program's call-stack table (src/runtime/stack_table.h), read from the object's DWARF: each function's code
 * from its own entry, a row wherever the line table or an inlined call's range starts, and each row's chain of
 * inlined frames. Written as a module of its own, a constant in its own section, whose functions are image-relative
 * references to the object's symbols. It grows with the program's code; frames and texts are kept once each.
 */
std::unique_ptr<llvm::Module> stackTableModule(const llvm::object::ObjectFile& object, llvm::LLVMContext& context);

} // namespace codegen
