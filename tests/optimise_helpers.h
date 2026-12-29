#pragma once

#include <llvm/IR/Module.h>
#include <llvm/Passes/PassBuilder.h>

#include <functional>

// LLVM's optimiser at -O2, for tests that look at the code it leaves; `adding` puts in steps of its own first.
void optimiseModule(llvm::Module& module, const std::function<void(llvm::PassBuilder&)>& adding = {});
