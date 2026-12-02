#include "test.h"

#include "driver/color.h"

#include <windows.h>

#include <cstdio>
#include <filesystem>

namespace {

using diagnostics::Color;
using driver::ColorChoice;
using driver::colorChoice;
using driver::ColorEnvironment;

} // namespace

// The decided order, first match wins (docs/design/errors.md): the setting, NO_COLOR before FORCE_COLOR, TERM=dumb,
// then whether the messages go to a terminal.
TEST(theSettingWinsOverTheEnvironment) {
    const ColorEnvironment both = {.noColor = "1", .forceColor = "1"};
    CHECK(colorChoice(Color::always, both) == ColorChoice::on);
    CHECK(colorChoice(Color::never, both) == ColorChoice::off);
}

TEST(noColorWinsOverForceColor) {
    CHECK(colorChoice(Color::automatic, {.noColor = "1", .forceColor = "1"}) == ColorChoice::off);
    CHECK(colorChoice(Color::automatic, {.forceColor = "1"}) == ColorChoice::on);
}

// no-color.org: "present and not an empty string"; force-color.org the same.
TEST(anEmptyVariableCountsAsUnset) {
    CHECK(colorChoice(Color::automatic, {.noColor = "", .forceColor = "1"}) == ColorChoice::on);
    CHECK(colorChoice(Color::automatic, {.forceColor = ""}) == ColorChoice::ifTerminal);
}

TEST(aDumbTerminalGetsNoColour) {
    CHECK(colorChoice(Color::automatic, {.term = "dumb"}) == ColorChoice::off);
    CHECK(colorChoice(Color::automatic, {.term = "xterm-256color"}) == ColorChoice::ifTerminal);
    CHECK(colorChoice(Color::automatic, {.forceColor = "1", .term = "dumb"}) == ColorChoice::on);
}

TEST(withNothingSetTheTerminalDecides) {
    CHECK(colorChoice(Color::automatic, {}) == ColorChoice::ifTerminal);
}

// MSYS2's terminal is a pipe named like this; Rust, Git and Go count it as a terminal.
TEST(msysAndCygwinTerminalPipesAreKnownByName) {
    CHECK(driver::isMsysTerminalPipe(L"\\msys-1888ae32e00d56aa-pty0-to-master"));
    CHECK(driver::isMsysTerminalPipe(L"\\cygwin-e022582115c10879-pty1-from-master"));
    CHECK(!driver::isMsysTerminalPipe(L"\\msys-1888ae32e00d56aa-pipe-0x7"));
    CHECK(!driver::isMsysTerminalPipe(L"\\Device\\NamedPipe\\caracal"));
    CHECK(!driver::isMsysTerminalPipe(L"\\pty-msys-"));
}

// An agent reads messages through a pipe, a log through a file: neither is a terminal, so neither gets colour.
TEST(aPipeAndAFileAreNotTerminals) {
    HANDLE readEnd = nullptr;
    HANDLE writeEnd = nullptr;
    REQUIRE(CreatePipe(&readEnd, &writeEnd, nullptr, 0));
    CHECK(driver::terminalKind(writeEnd) == driver::TerminalKind::none);
    CloseHandle(readEnd);
    CloseHandle(writeEnd);
    const std::filesystem::path path = std::filesystem::temp_directory_path() / "caracal_color_test.txt";
    std::FILE* file = _wfopen(path.c_str(), L"w");
    REQUIRE(file != nullptr);
    CHECK(driver::terminalKind(reinterpret_cast<HANDLE>(_get_osfhandle(_fileno(file)))) == driver::TerminalKind::none);
    std::fclose(file);
    std::filesystem::remove(path);
}
