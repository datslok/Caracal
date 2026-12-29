#pragma once

#include <llvm/IR/DataLayout.h>
#include <llvm/IR/Type.h>

#include <vector>

namespace lower {

/*
 * The parts of a tuple or struct in the order they lie in memory, as numbers into `parts`: the one place deciding it
 * (docs/architecture/field-order.md). A struct laid out for the GPU or for C will get its order here too.
 */
std::vector<unsigned> orderInMemory(const std::vector<llvm::Type*>& parts, const llvm::DataLayout& layout);

} // namespace lower
