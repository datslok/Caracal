#pragma once

#include <span>

namespace runtime {

// The runtime's C++ as LLVM bitcode, compiled by clang when Caracal is built (docs/architecture/runtime.md). Not part
// of the runtime itself: the compiler's side of it.
std::span<const unsigned char> bitcode();

} // namespace runtime
