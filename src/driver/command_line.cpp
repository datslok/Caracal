#include "driver/command_line.h"

#include <format>
#include <optional>

namespace driver {

namespace {

// A command's word as typed, for naming two commands given at once.
struct CommandWord {
    std::string_view word;
    Command command;
};

constexpr std::array<CommandWord, 6> commandWords = {CommandWord{.word = "--help", .command = Command::Help},
                                                     CommandWord{.word = "--version", .command = Command::Version},
                                                     CommandWord{.word = "settings", .command = Command::Settings},
                                                     CommandWord{.word = "run", .command = Command::Run},
                                                     CommandWord{.word = "build", .command = Command::Build},
                                                     CommandWord{.word = "learn", .command = Command::Learn}};

bool takesAFile(Command command) {
    return command == Command::Run || command == Command::Build;
}

std::optional<Command> commandNamed(std::string_view word) {
    for (const CommandWord& entry : commandWords) {
        if (entry.word == word) {
            return entry.command;
        }
    }
    return std::nullopt;
}

const Alias* aliasNamed(std::string_view word, std::span<const Alias> aliases) {
    for (const Alias& alias : aliases) {
        if (alias.flag == word) {
            return &alias;
        }
    }
    return nullptr;
}

// "name=value" split at its first =; a missing name or = is a problem.
void readAssignment(std::string_view text, CommandLine& line) {
    std::size_t equals = text.find('=');
    if (equals == std::string_view::npos || equals == 0) {
        line.problems.push_back(std::format("--set needs name=value, not '{}'", text));
        return;
    }
    line.assignments.push_back(
        {.name = std::string(text.substr(0, equals)), .value = std::string(text.substr(equals + 1))});
}

} // namespace

CommandLine parseCommandLine(std::span<const std::string_view> arguments, std::span<const Alias> aliases) {
    CommandLine line;
    std::optional<std::string_view> commandGiven;
    for (std::size_t index = 0; index < arguments.size(); ++index) {
        std::string_view word = arguments[index];
        if (word == "--set") {
            if (index + 1 == arguments.size()) {
                line.problems.push_back("--set needs name=value");
            } else {
                readAssignment(arguments[++index], line);
            }
        } else if (const Alias* alias = aliasNamed(word, aliases)) {
            if (!alias->value.empty()) {
                line.assignments.push_back({.name = std::string(alias->name), .value = std::string(alias->value)});
            } else if (index + 1 == arguments.size()) {
                line.problems.push_back(std::format("{} needs a value, as in {} game.exe", word, word));
            } else {
                line.assignments.push_back(
                    {.name = std::string(alias->name), .value = std::string(arguments[++index])});
            }
        } else if (std::optional<Command> command = commandNamed(word)) {
            if (commandGiven) {
                line.problems.push_back(std::format("one command at a time: {}, then {}", *commandGiven, word));
            } else {
                commandGiven = word;
                line.command = *command;
            }
        } else if (word.starts_with("-")) {
            line.problems.push_back(std::format("unknown option '{}': caracal --help lists them", word));
        } else if (takesAFile(line.command) && line.source.empty()) {
            line.source = word;
        } else if (takesAFile(line.command)) {
            line.problems.push_back(std::format("one file at a time: {}, then {}", line.source, word));
        } else if (line.command == Command::Learn && line.lesson.empty()) {
            line.lesson = word;
        } else if (line.command == Command::Learn) {
            line.problems.push_back(std::format("one lesson at a time: {}, then {}", line.lesson, word));
        } else {
            line.problems.push_back(std::format("unknown command '{}': caracal --help lists them", word));
        }
    }
    if (takesAFile(line.command) && line.source.empty() && commandGiven) {
        line.problems.push_back(
            std::format("{} needs a .car file, as in caracal {} fib.car", *commandGiven, *commandGiven));
    }
    return line;
}

namespace {

// One row of caracal --help: what to type and what it does.
struct HelpRow {
    std::string_view usage;
    std::string_view meaning;
};

constexpr std::array<HelpRow, 6> commandRows = {
    HelpRow{.usage = "caracal run fib.car", .meaning = "Builds the program, kept in the cache, and runs it"},
    HelpRow{.usage = "caracal build fib.car", .meaning = "Builds fib.exe into this folder"},
    HelpRow{.usage = "caracal learn", .meaning = "The lessons; caracal learn loops shows one"},
    HelpRow{.usage = "caracal --version", .meaning = "Caracal's version and LLVM's"},
    HelpRow{.usage = "caracal --help", .meaning = "This text"},
    HelpRow{.usage = "caracal settings", .meaning = "Every setting, its value and what it does"}};

std::string helpLine(std::string_view usage, std::string_view meaning) {
    return std::format("  {:<24}  {}\n", usage, meaning);
}

} // namespace

std::string helpText(std::span<const Alias> aliases) {
    std::string text = "Caracal: fast and easy.\n\n";
    for (const HelpRow& row : commandRows) {
        text += helpLine(row.usage, row.meaning);
    }
    text += "\n" + helpLine("--set name=value", "Sets one setting, for any command");
    for (const Alias& alias : aliases) {
        if (alias.value.empty()) {
            text += helpLine(std::format("{} <value>", alias.flag), std::format("Means --set {}=<value>", alias.name));
        } else {
            text += helpLine(alias.flag, std::format("Means --set {}={}", alias.name, alias.value));
        }
    }
    return text;
}

} // namespace driver
