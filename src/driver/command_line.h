#pragma once

#include "base/settings.h"

#include <array>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace driver {

// What a run of caracal was asked to do. check and test join as they are built.
enum class Command { Help, Version, Settings, Run, Build, Learn };

// A short flag standing for one --set (the user's choice, docs/design/building.md, "The command line"). An empty
// value takes the next word as the value: -o game.exe means --set output=game.exe.
struct Alias {
    std::string_view flag;
    std::string_view name;
    std::string_view value;
};

// caracal's aliases: data, one row each.
inline constexpr std::array<Alias, 1> aliases = {Alias{.flag = "-o", .name = "output", .value = ""}};

// The command asked for, the settings to set, and a message for each word that could not be read.
struct CommandLine {
    Command command = Command::Help;
    // The .car file run or built, as typed.
    std::string source = "";
    // The lesson to show; empty lists them.
    std::string lesson = "";
    std::vector<base::SettingAssignment> assignments;
    std::vector<std::string> problems;
};

// Reads the words after the program's name. Nothing is a request for help. Every problem is collected, not only the
// first, so one run shows them all.
CommandLine parseCommandLine(std::span<const std::string_view> arguments, std::span<const Alias> aliases);

// caracal --help: the commands, --set and each alias with the --set it stands for.
std::string helpText(std::span<const Alias> aliases);

} // namespace driver
