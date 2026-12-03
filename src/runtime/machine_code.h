#pragma once

#include <span>

namespace runtime {

// The runtime's large, rarely run pieces as machine code: a static library clang and llvm-lib made when Caracal was
// built (docs/architecture/runtime.md), written once into the cache and handed to lld. The compiler's side of it.
std::span<const unsigned char> machineCodeLibrary();

} // namespace runtime
