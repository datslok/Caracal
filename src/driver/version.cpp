#include "driver/version.h"

#include <llvm-c/Core.h>

#include <format>

namespace driver {

std::string versionLine(std::string_view caracalVersion, unsigned llvmMajor, unsigned llvmMinor, unsigned llvmPatch) {
    return std::format("caracal {} (LLVM {}.{}.{})", caracalVersion, llvmMajor, llvmMinor, llvmPatch);
}

// LLVM's version is asked of the library itself, not its headers, so the line names the LLVM actually running.
std::string versionText() {
    unsigned major = 0;
    unsigned minor = 0;
    unsigned patch = 0;
    LLVMGetVersion(&major, &minor, &patch);
    return versionLine(CARACAL_VERSION, major, minor, patch);
}

} // namespace driver
