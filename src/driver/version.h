#pragma once

#include <string>
#include <string_view>

namespace driver {

// "caracal 0.1.0 (LLVM 23.1.3)".
std::string versionLine(std::string_view caracalVersion, unsigned llvmMajor, unsigned llvmMinor, unsigned llvmPatch);

// caracal --version: Caracal's version from the build, and LLVM's as the linked LLVM reports it.
std::string versionText();

} // namespace driver
