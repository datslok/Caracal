#pragma once

#include <llvm/IR/IRBuilder.h>

namespace lower {

// Memory in the function's first block, so it is a fixed slot of the frame: anywhere else it is variable-sized to
// LLVM, and on Windows that calls __chkstk.
inline llvm::Value* frameSlot(llvm::IRBuilder<>& builder, llvm::Type* type) {
    llvm::BasicBlock& entry = builder.GetInsertBlock()->getParent()->getEntryBlock();
    llvm::IRBuilder<> entryBuilder(&entry, entry.begin());
    return entryBuilder.CreateAlloca(type);
}

} // namespace lower
