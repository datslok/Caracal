#include "step_record.h"

#include <windows.h>

#include <format>
#include <fstream>
#include <iterator>

namespace test {

// The local time of day, not the compiler's clock interface (rule 9): it is matched against files' times by hand.
void recordStep(std::string_view what) {
    SYSTEMTIME now = {};
    GetLocalTime(&now);
    std::ofstream(std::filesystem::temp_directory_path() / stepFileName, std::ios::binary) << std::format(
        "waiting since {:02}:{:02}:{:02}.{:03} for: {}", now.wHour, now.wMinute, now.wSecond, now.wMilliseconds, what);
}

std::string recordedStep(const std::filesystem::path& folder) {
    std::ifstream file(folder / stepFileName, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

} // namespace test
