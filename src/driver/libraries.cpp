#include "driver/libraries.h"

#include "driver/version.h"
#include "runtime/machine_code.h"

#include <windows.h>

#include <format>

namespace driver {

namespace {

std::string compilerStamp() {
    std::wstring path(MAX_PATH, L'\0');
    while (true) {
        const DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (length < path.size()) {
            path.resize(length);
            break;
        }
        path.resize(path.size() * 2);
    }
    WIN32_FILE_ATTRIBUTE_DATA data = {};
    GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data);
    return std::format("{} {} {} {}", data.nFileSizeHigh, data.nFileSizeLow, data.ftLastWriteTime.dwHighDateTime,
                       data.ftLastWriteTime.dwLowDateTime);
}

} // namespace

std::string compilerShaping() {
    return versionText() + "\ncompiler " + compilerStamp() + "\n";
}

// The runtime's C++ is compiled for x86-64-v2 whatever the settings, so the compiler alone shapes it.
std::vector<std::filesystem::path> compiledLibraries(ProgramCache& cache) {
    return {cache.library(compilerShaping(), "runtime.lib", runtime::machineCodeLibrary())};
}

} // namespace driver
