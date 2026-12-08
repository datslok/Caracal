#include "driver/write_text.h"

#include <windows.h>

#include <algorithm>
#include <string>

namespace driver {

namespace {

// Windows takes a limited amount at once; more goes in several writes.
constexpr std::size_t charactersAtOnce = 8192;
constexpr std::size_t bytesAtOnce = 1 << 20;

std::wstring wide(std::string_view text) {
    const int bytes = static_cast<int>(text.size());
    std::wstring result(static_cast<std::size_t>(MultiByteToWideChar(CP_UTF8, 0, text.data(), bytes, nullptr, 0)),
                        L' ');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), bytes, result.data(), static_cast<int>(result.size()));
    return result;
}

void writeToConsole(HANDLE console, std::wstring_view text) {
    while (!text.empty()) {
        std::size_t count = std::min(text.size(), charactersAtOnce);
        // Never between the two halves of one character.
        if (count < text.size() && IS_HIGH_SURROGATE(text[count - 1])) {
            --count;
        }
        DWORD written = 0;
        if (!WriteConsoleW(console, text.data(), static_cast<DWORD>(count), &written, nullptr) || written == 0) {
            return;
        }
        text.remove_prefix(written);
    }
}

} // namespace

// A write that fails is left: there is nowhere to say so.
void writeText(void* handle, std::string_view text) {
    DWORD mode = 0;
    if (GetConsoleMode(handle, &mode)) {
        writeToConsole(handle, wide(text));
        return;
    }
    while (!text.empty()) {
        DWORD written = 0;
        const auto count = static_cast<DWORD>(std::min(text.size(), bytesAtOnce));
        if (!WriteFile(handle, text.data(), count, &written, nullptr) || written == 0) {
            return;
        }
        text.remove_prefix(written);
    }
}

void writeOutput(std::string_view text) {
    writeText(GetStdHandle(STD_OUTPUT_HANDLE), text);
}

void writeErrors(std::string_view text) {
    writeText(GetStdHandle(STD_ERROR_HANDLE), text);
}

} // namespace driver
