#include "driver/color.h"

#include <windows.h>

#include <cstdlib>
#include <vector>

namespace driver {

namespace {

bool setAndNotEmpty(const std::optional<std::string>& variable) {
    return variable && !variable->empty();
}

std::optional<std::string> variable(const char* name) {
    const char* value = std::getenv(name);
    return value == nullptr ? std::nullopt : std::optional<std::string>(value);
}

// A pipe's name, as GetFileInformationByHandleEx gives it; empty when it has none.
std::wstring pipeName(HANDLE handle) {
    std::vector<unsigned char> buffer(sizeof(FILE_NAME_INFO) + MAX_PATH * sizeof(wchar_t));
    if (!GetFileInformationByHandleEx(handle, FileNameInfo, buffer.data(), static_cast<DWORD>(buffer.size()))) {
        return {};
    }
    const auto* info = reinterpret_cast<const FILE_NAME_INFO*>(buffer.data());
    return std::wstring(info->FileName, info->FileNameLength / sizeof(wchar_t));
}

// Microsoft's console takes colour codes once asked (virtual terminal sequences); an old Windows refuses.
bool turnOnConsoleColor(HANDLE handle) {
    DWORD mode = 0;
    if (!GetConsoleMode(handle, &mode)) {
        return false;
    }
    return SetConsoleMode(handle, mode | ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0;
}

} // namespace

ColorChoice colorChoice(diagnostics::Color setting, const ColorEnvironment& environment) {
    if (setting != diagnostics::Color::automatic) {
        return setting == diagnostics::Color::always ? ColorChoice::on : ColorChoice::off;
    }
    if (setAndNotEmpty(environment.noColor)) {
        return ColorChoice::off;
    }
    if (setAndNotEmpty(environment.forceColor)) {
        return ColorChoice::on;
    }
    if (environment.term == "dumb") {
        return ColorChoice::off;
    }
    return ColorChoice::ifTerminal;
}

bool isMsysTerminalPipe(std::wstring_view name) {
    const bool msys = name.starts_with(L"\\msys-") || name.starts_with(L"\\cygwin-");
    return msys && name.find(L"-pty") != std::wstring_view::npos;
}

TerminalKind terminalKind(void* handle) {
    switch (GetFileType(handle)) {
    case FILE_TYPE_CHAR: {
        DWORD mode = 0;
        return GetConsoleMode(handle, &mode) ? TerminalKind::console : TerminalKind::none;
    }
    case FILE_TYPE_PIPE:
        return isMsysTerminalPipe(pipeName(handle)) ? TerminalKind::msysTerminal : TerminalKind::none;
    default:
        return TerminalKind::none;
    }
}

bool standardErrorGetsColor(diagnostics::Color setting) {
    const ColorChoice choice = colorChoice(
        setting, {.noColor = variable("NO_COLOR"), .forceColor = variable("FORCE_COLOR"), .term = variable("TERM")});
    if (choice == ColorChoice::off) {
        return false;
    }
    const HANDLE standardError = GetStdHandle(STD_ERROR_HANDLE);
    const TerminalKind kind = terminalKind(standardError);
    if (kind == TerminalKind::console) {
        const bool turnedOn = turnOnConsoleColor(standardError);
        return choice == ColorChoice::on || turnedOn;
    }
    return choice == ColorChoice::on || kind == TerminalKind::msysTerminal;
}

} // namespace driver
