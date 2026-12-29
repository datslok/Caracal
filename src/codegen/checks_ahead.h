#pragma once

#include "codegen/options.h"

#include <llvm/Passes/PassBuilder.h>

namespace codegen {

/*
 * Before each innermost loop with checks that may stop the program, asks whether they will all pass, and runs a copy
 * of the loop without them if so, else the loop as it is (docs/architecture/checks-ahead.md). Once LLVM has inlined
 * and simplified, before its vectoriser. Its cost grows with those loops, not with the program.
 */
void askChecksAhead(llvm::PassBuilder& builder, const Options& options);

} // namespace codegen
